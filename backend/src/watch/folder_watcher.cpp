#include "search/watch/folder_watcher.hpp"

#include <poll.h>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <sys/statfs.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
#include <stop_token>
#include <thread>
#include <vector>

#include "search/watch/folder_scan.hpp"

namespace fs = std::filesystem;

namespace search::watch {

// ── Choosing a method ───────────────────────────────────────────────────────

std::optional<WatchMode> parse_watch_mode(std::string_view text) {
    if (text == "auto") return WatchMode::automatic;
    if (text == "inotify") return WatchMode::inotify;
    if (text == "poll") return WatchMode::poll;
    return std::nullopt;
}

const char* to_string(WatchMode mode) {
    switch (mode) {
        case WatchMode::automatic: return "auto";
        case WatchMode::inotify: return "inotify";
        case WatchMode::poll: return "poll";
    }
    return "auto";
}

const char* to_string(Method method) { return method == Method::inotify ? "inotify" : "poll"; }

bool inotify_unreliable(std::string_view path, std::uint64_t filesystem_type) {
    if (path == "/mnt" || path.starts_with("/mnt/")) return true;
    // statfs "magic numbers" (see `man 2 statfs`, linux/magic.h).
    constexpr std::array<std::uint64_t, 6> kRemote = {
        0x01021997,  // 9p: WSL2's Windows drives
        0x6969,      // NFS
        0x517B,      // SMB
        0xFF534D42,  // CIFS
        0xFE534D42,  // SMB2
        0x65735546,  // FUSE
    };
    return std::ranges::find(kRemote, filesystem_type) != kRemote.end();
}

bool inotify_unreliable(const fs::path& path) {
    struct statfs info {};
    const std::uint64_t type = ::statfs(path.c_str(), &info) == 0 ? static_cast<std::uint64_t>(info.f_type) : 0;
    return inotify_unreliable(path.string(), type);
}

// ── The watcher ─────────────────────────────────────────────────────────────

namespace {

using Clock = std::chrono::steady_clock;

/// What inotify should tell us about each watched folder.
constexpr std::uint32_t kEvents = IN_CREATE | IN_DELETE | IN_MODIFY | IN_CLOSE_WRITE | IN_MOVED_FROM | IN_MOVED_TO |
                                  IN_ATTRIB | IN_DELETE_SELF | IN_MOVE_SELF | IN_ONLYDIR;

}  // namespace

struct FolderWatcher::Impl {
    struct Folder {
        fs::path root;
        Method method = Method::poll;
        Clock::time_point next_check;                  ///< next poll / safety look
        std::optional<Clock::time_point> first_event;  ///< inotify: first unanswered notification
        std::optional<Clock::time_point> last_event;   ///< inotify: latest one
        std::set<int> watches;                         ///< inotify watch ids of its folders
    };

    WatcherOptions options;
    OnChange on_change;

    std::mutex mutex;  // guards everything below except the two file descriptors
    std::map<std::string, Folder> folders;
    /// inotify gives one watch id per folder on disk. Two sources may share a
    /// folder (a vault and a subfolder of it), so an id can belong to several.
    std::map<int, std::set<std::string>> owners;
    std::map<int, fs::path> folder_of_watch;

    int inotify_fd = -1;  // the kernel's notification queue
    int wake_fd = -1;     // an eventfd: writing to it wakes the thread early

    std::jthread thread;  // last: starts after everything above exists

    Impl(WatcherOptions opts, OnChange callback) : options(opts), on_change(std::move(callback)) {
        inotify_fd = ::inotify_init1(IN_NONBLOCK | IN_CLOEXEC);  // -1 = no inotify: everything polls
        wake_fd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
        if (wake_fd < 0) {
            if (inotify_fd >= 0) ::close(inotify_fd);
            throw std::runtime_error(std::string("eventfd: ") + std::strerror(errno));
        }
        thread = std::jthread([this](std::stop_token stop) { run(stop); });
    }

    ~Impl() {
        thread.request_stop();  // the stop_callback in run() wakes the thread
        if (thread.joinable()) thread.join();
        if (inotify_fd >= 0) ::close(inotify_fd);
        ::close(wake_fd);
    }

    void wake() const {
        const std::uint64_t one = 1;
        [[maybe_unused]] const auto written = ::write(wake_fd, &one, sizeof one);
    }

    // ── inotify bookkeeping (caller holds `mutex`) ──────────────────────────

    /// Adds watches on `dir` and its subfolders for `id`. False if inotify
    /// refused (no inotify, folder gone, or the system's watch limit).
    bool add_watches(const std::string& id, const fs::path& dir) {
        if (inotify_fd < 0) return false;
        std::vector<fs::path> dirs;
        try {
            dirs = list_folders(dir);
        } catch (const std::exception&) {
            return false;
        }
        Folder& folder = folders.at(id);
        for (const fs::path& d : dirs) {
            const int wd = ::inotify_add_watch(inotify_fd, d.c_str(), kEvents);
            if (wd < 0) {
                if (errno == ENOENT || errno == ENOTDIR) continue;  // vanished meanwhile
                return false;
            }
            owners[wd].insert(id);
            folder_of_watch[wd] = d;
            folder.watches.insert(wd);
        }
        return true;
    }

    void remove_watches(const std::string& id) {
        auto it = folders.find(id);
        if (it == folders.end()) return;
        for (const int wd : it->second.watches) {
            auto owner = owners.find(wd);
            if (owner == owners.end()) continue;
            owner->second.erase(id);
            if (owner->second.empty()) {
                ::inotify_rm_watch(inotify_fd, wd);
                owners.erase(owner);
                folder_of_watch.erase(wd);
            }
        }
        it->second.watches.clear();
    }

    // ── The thread ──────────────────────────────────────────────────────────

    void run(std::stop_token stop) {
        std::stop_callback on_stop(stop, [this] { wake(); });
        while (!stop.stop_requested()) {
            std::array<pollfd, 2> fds{{{inotify_fd, POLLIN, 0}, {wake_fd, POLLIN, 0}}};
            ::poll(fds.data(), fds.size(), timeout_ms());
            if (stop.stop_requested()) return;
            if (fds[1].revents & POLLIN) {
                std::uint64_t ignored = 0;
                [[maybe_unused]] const auto n = ::read(wake_fd, &ignored, sizeof ignored);
            }
            if (inotify_fd >= 0 && (fds[0].revents & POLLIN)) read_events();
            // Call back without holding our lock: on_change takes the
            // engine's lock, and the engine calls watch()/unwatch() with
            // its lock held. Holding both here could deadlock.
            for (const std::string& id : due()) on_change(id);
        }
    }

    /// How long poll() may sleep: until the next thing that is due, at most 1 s.
    int timeout_ms() {
        std::lock_guard lock(mutex);
        const auto now = Clock::now();
        auto next = now + std::chrono::seconds(1);
        for (const auto& [id, folder] : folders) {
            next = std::min(next, folder.next_check);
            if (folder.last_event) {
                next = std::min({next, *folder.last_event + options.debounce, *folder.first_event + options.max_delay});
            }
        }
        const auto wait = std::chrono::ceil<std::chrono::milliseconds>(next - now).count();
        return static_cast<int>(std::clamp<std::int64_t>(wait, 0, 1000));
    }

    void read_events() {
        // inotify_event records, packed one after the other. The buffer must
        // be aligned like the struct.
        alignas(inotify_event) std::array<char, 64 * 1024> buffer{};
        std::lock_guard lock(mutex);
        const auto now = Clock::now();
        while (true) {
            const auto length = ::read(inotify_fd, buffer.data(), buffer.size());
            if (length <= 0) break;  // EAGAIN: nothing more for now
            for (std::size_t offset = 0; offset < static_cast<std::size_t>(length);) {
                const auto* event = reinterpret_cast<const inotify_event*>(buffer.data() + offset);
                offset += sizeof(inotify_event) + event->len;
                handle(*event, now);
            }
        }
    }

    void handle(const inotify_event& event, Clock::time_point now) {
        auto mark = [&](const std::string& id) {
            auto it = folders.find(id);
            if (it == folders.end()) return;
            if (!it->second.first_event) it->second.first_event = now;
            it->second.last_event = now;
        };

        if (event.mask & IN_Q_OVERFLOW) {
            // The kernel's queue was full and notifications were dropped:
            // we don't know what changed, so look at every folder.
            for (const auto& [id, folder] : folders) {
                if (folder.method == Method::inotify) mark(id);
            }
            return;
        }
        const auto owner = owners.find(event.wd);
        if (owner == owners.end()) return;
        const std::set<std::string> ids = owner->second;  // copy: the maps may change below
        for (const std::string& id : ids) mark(id);

        if (event.mask & (IN_DELETE_SELF | IN_MOVE_SELF | IN_IGNORED)) {
            // The watched ROOT folder itself was deleted or moved away (a
            // disk unplugged, a vault renamed). Its watches are useless now,
            // and inotify can't watch a folder that doesn't exist: poll, so
            // we notice when it comes back.
            const fs::path dir = folder_of_watch.at(event.wd);
            for (const std::string& id : ids) {
                auto it = folders.find(id);
                if (it == folders.end() || it->second.root != dir) continue;
                remove_watches(id);
                it->second.method = Method::poll;
                it->second.next_check = now + options.poll_interval;
            }
            if (!owners.contains(event.wd)) return;  // removed just above
        }

        if (event.mask & IN_IGNORED) {
            // The folder was deleted or moved away: its watch is gone.
            for (const std::string& id : ids) {
                if (auto it = folders.find(id); it != folders.end()) it->second.watches.erase(event.wd);
            }
            owners.erase(event.wd);
            folder_of_watch.erase(event.wd);
            return;
        }
        // A new subfolder (created or moved in): watch it too, or changes
        // inside it would go unnoticed.
        if ((event.mask & IN_ISDIR) && (event.mask & (IN_CREATE | IN_MOVED_TO)) && event.len > 0 &&
            event.name[0] != '.') {
            const fs::path dir = folder_of_watch.at(event.wd) / event.name;
            for (const std::string& id : ids) {
                if (!add_watches(id, dir)) {
                    // Out of watches: from now on this folder is polled.
                    folders.at(id).method = Method::poll;
                }
            }
        }
    }

    /// The folders to look at now.
    std::vector<std::string> due() {
        std::lock_guard lock(mutex);
        const auto now = Clock::now();
        std::vector<std::string> ids;
        for (auto& [id, folder] : folders) {
            bool look = false;
            if (folder.last_event &&
                (now - *folder.last_event >= options.debounce || now - *folder.first_event >= options.max_delay)) {
                look = true;  // notifications, and quiet since (or waited long enough)
            }
            if (now >= folder.next_check) {
                look = true;  // time for a poll (or a safety look)
            }
            if (look) {
                folder.first_event.reset();
                folder.last_event.reset();
                const auto interval = folder.method == Method::poll ? options.poll_interval : options.safety_interval;
                folder.next_check = now + interval;
                ids.push_back(id);
            }
        }
        return ids;
    }
};

FolderWatcher::FolderWatcher(WatcherOptions options, OnChange on_change)
    : impl_(std::make_unique<Impl>(options, std::move(on_change))) {}

FolderWatcher::~FolderWatcher() = default;

Method FolderWatcher::watch(const std::string& id, const fs::path& root) {
    Method method = Method::poll;
    {
        std::lock_guard lock(impl_->mutex);
        impl_->remove_watches(id);
        Impl::Folder& folder = impl_->folders[id];
        folder = Impl::Folder{};
        folder.root = root;

        const bool want_inotify = impl_->options.mode == WatchMode::inotify ||
                                  (impl_->options.mode == WatchMode::automatic && !inotify_unreliable(root));
        if (want_inotify && impl_->add_watches(id, root)) {
            method = Method::inotify;
        } else {
            impl_->remove_watches(id);  // a partial set of watches is no use
        }
        folder.method = method;
        const auto interval =
            method == Method::poll ? impl_->options.poll_interval : impl_->options.safety_interval;
        folder.next_check = Clock::now() + interval;
    }
    impl_->wake();  // recompute the sleep time with the new folder
    return method;
}

void FolderWatcher::unwatch(const std::string& id) {
    std::lock_guard lock(impl_->mutex);
    impl_->remove_watches(id);
    impl_->folders.erase(id);
}

}  // namespace search::watch
