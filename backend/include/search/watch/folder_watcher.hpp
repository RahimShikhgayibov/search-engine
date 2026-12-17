#pragma once

// Watching folders: says WHEN a folder may have changed, so the engine can
// look at it again (folder_scan says WHAT changed).
//
// Two ways to notice changes:
//
//   inotify  The Linux kernel tells us right away when something in a
//            folder changes. Fast and free, but it only sees changes made
//            through the same Linux kernel. Under WSL2, a vault on the
//            Windows disk (/mnt/c/...) is edited by Windows programs
//            (Obsidian for Windows), so inotify never hears about it. Same
//            for network disks.
//
//   poll     Look again every few seconds (poll_interval). Always works,
//            costs a little: one look = reading the folder listing and each
//            file's time and size (not the files themselves).
//
// WatchMode::automatic picks poll where inotify can't see changes and
// inotify elsewhere. Folders watched with inotify are still looked at every
// `safety_interval`, in case a notification was lost.

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace search::watch {

/// What the server was asked to use (--watch-mode).
enum class WatchMode { automatic, inotify, poll };

/// What a folder actually ends up watched with.
enum class Method { inotify, poll };

[[nodiscard]] std::optional<WatchMode> parse_watch_mode(std::string_view text);  // "auto" | "inotify" | "poll"
[[nodiscard]] const char* to_string(WatchMode mode);
[[nodiscard]] const char* to_string(Method method);

/// Can inotify NOT be trusted for a folder at `path` on a filesystem of type
/// `filesystem_type` (statfs f_type)? True for:
///   - paths under /mnt/  (WSL: Windows drives, mounted as /mnt/c, /mnt/d, ...)
///   - 9p (how WSL2 mounts Windows drives), NFS, SMB/CIFS, FUSE (network or
///     user-space disks: changes made elsewhere never reach our kernel).
[[nodiscard]] bool inotify_unreliable(std::string_view path, std::uint64_t filesystem_type);

/// Same, asking the system for the folder's filesystem type.
[[nodiscard]] bool inotify_unreliable(const std::filesystem::path& path);

struct WatcherOptions {
    WatchMode mode = WatchMode::automatic;
    /// How often a polled folder is looked at.
    std::chrono::milliseconds poll_interval{3000};
    /// After a notification, wait until things have been quiet this long:
    /// saving one note makes several notifications, and copying 100 files
    /// makes hundreds; they become one look.
    std::chrono::milliseconds debounce{300};
    /// ...but never wait longer than this while changes keep coming.
    std::chrono::milliseconds max_delay{2000};
    /// Folders watched with inotify are also looked at this often.
    std::chrono::milliseconds safety_interval{60000};
};

/// Watches folders on one background thread and calls `on_change(id)` when
/// a folder may have changed. `on_change` runs on that thread, so it should
/// be quick (the engine only queues a job).
///
/// Thread safety: watch/unwatch may be called from any thread.
class FolderWatcher {
public:
    using OnChange = std::function<void(const std::string& id)>;

    FolderWatcher(WatcherOptions options, OnChange on_change);
    /// Stops the thread and waits for it. No on_change call after this.
    ~FolderWatcher();

    FolderWatcher(const FolderWatcher&) = delete;
    FolderWatcher& operator=(const FolderWatcher&) = delete;

    /// Starts watching `root` (and its subfolders) under `id`, replacing an
    /// earlier watch with the same id. Returns the method used: inotify can
    /// fall back to poll (folder on a Windows/network disk, folder missing
    /// right now, or the system's inotify limit reached). If the root folder
    /// is later deleted or moved away, it is polled from then on, so its
    /// return is noticed.
    Method watch(const std::string& id, const std::filesystem::path& root);

    /// Stops watching `id` (nothing happens if it was not watched).
    void unwatch(const std::string& id);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace search::watch
