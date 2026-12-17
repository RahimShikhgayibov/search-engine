#include "search/watch/folder_watcher.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <thread>

#include "../support/folders.hpp"

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using namespace search::watch;
using search::testing::eventually;
using search::testing::TempFolder;
using search::testing::write_text;

namespace {

/// Counts on_change calls per id (they come from the watcher's thread).
class Calls {
public:
    FolderWatcher::OnChange callback() {
        return [this](const std::string& id) {
            std::lock_guard lock(mutex_);
            ++counts_[id];
        };
    }
    int count(const std::string& id) {
        std::lock_guard lock(mutex_);
        return counts_[id];
    }

private:
    std::mutex mutex_;
    std::map<std::string, int> counts_;
};

WatcherOptions options(WatchMode mode) {
    WatcherOptions o;
    o.mode = mode;
    o.poll_interval = 1h;
    o.debounce = 50ms;
    o.max_delay = 500ms;
    o.safety_interval = 1h;
    return o;
}

/// inotify only: no polls, no safety looks during a test.
WatcherOptions inotify_only() { return options(WatchMode::inotify); }

/// Polls every `interval`.
WatcherOptions polling(std::chrono::milliseconds interval) {
    WatcherOptions o = options(WatchMode::poll);
    o.poll_interval = interval;
    return o;
}

}  // namespace

// ── Choosing a method ───────────────────────────────────────────────────────

TEST(WatchMode, ParsesAndPrints) {
    EXPECT_EQ(parse_watch_mode("auto"), WatchMode::automatic);
    EXPECT_EQ(parse_watch_mode("inotify"), WatchMode::inotify);
    EXPECT_EQ(parse_watch_mode("poll"), WatchMode::poll);
    EXPECT_FALSE(parse_watch_mode("fast").has_value());
    EXPECT_STREQ(to_string(WatchMode::automatic), "auto");
    EXPECT_STREQ(to_string(Method::poll), "poll");
}

TEST(WatchMode, InotifyIsNotTrustedOnWindowsDrivesAndNetworkDisks) {
    constexpr std::uint64_t ext4 = 0xEF53;
    // WSL: Windows drives live under /mnt/.
    EXPECT_TRUE(inotify_unreliable("/mnt/c/Users/Rahim/Obsidian", ext4));
    EXPECT_TRUE(inotify_unreliable("/mnt", ext4));
    // ...and are mounted as 9p, whatever the path.
    EXPECT_TRUE(inotify_unreliable("/home/rahim/win", 0x01021997));
    EXPECT_TRUE(inotify_unreliable("/data", 0x6969));      // NFS
    EXPECT_TRUE(inotify_unreliable("/data", 0xFF534D42));  // CIFS
    // A normal Linux disk.
    EXPECT_FALSE(inotify_unreliable("/home/rahim/Obsidian", ext4));
    EXPECT_FALSE(inotify_unreliable("/mntx/notes", ext4));
}

// ── inotify ─────────────────────────────────────────────────────────────────

TEST(FolderWatcher, InotifyNoticesAWriteQuickly) {
    TempFolder vault;
    Calls calls;
    FolderWatcher watcher(inotify_only(), calls.callback());

    ASSERT_EQ(watcher.watch("s1", vault.path()), Method::inotify);
    std::this_thread::sleep_for(200ms);
    EXPECT_EQ(calls.count("s1"), 0);  // nothing changed, nothing said

    write_text(vault.path() / "Note.md", "new note");

    EXPECT_TRUE(eventually([&] { return calls.count("s1") >= 1; }, 3s));
}

TEST(FolderWatcher, ABurstOfChangesBecomesOneCall) {
    TempFolder vault;
    Calls calls;
    FolderWatcher watcher(inotify_only(), calls.callback());
    ASSERT_EQ(watcher.watch("s1", vault.path()), Method::inotify);

    for (int i = 0; i < 30; ++i) write_text(vault.path() / ("n" + std::to_string(i) + ".md"), "text");

    ASSERT_TRUE(eventually([&] { return calls.count("s1") >= 1; }, 3s));
    std::this_thread::sleep_for(300ms);
    // Not 30 (or ~90: each write makes several notifications). Usually 1;
    // a slow machine may pause between writes, so allow a few.
    EXPECT_LE(calls.count("s1"), 5);
}

TEST(FolderWatcher, NewSubfoldersAreWatchedToo) {
    TempFolder vault;
    Calls calls;
    FolderWatcher watcher(inotify_only(), calls.callback());
    ASSERT_EQ(watcher.watch("s1", vault.path()), Method::inotify);

    fs::create_directory(vault.path() / "New topic");
    ASSERT_TRUE(eventually([&] { return calls.count("s1") >= 1; }, 3s));
    std::this_thread::sleep_for(150ms);
    const int before = calls.count("s1");

    write_text(vault.path() / "New topic" / "Note.md", "inside the new folder");

    EXPECT_TRUE(eventually([&] { return calls.count("s1") > before; }, 3s));
}

TEST(FolderWatcher, AutomaticUsesInotifyOnALocalDisk) {
    TempFolder vault;
    Calls calls;
    FolderWatcher watcher(options(WatchMode::automatic), calls.callback());

    // The test's temp folder is on a normal Linux disk (not /mnt, not 9p).
    EXPECT_EQ(watcher.watch("s1", vault.path()), Method::inotify);
}

// ── polling ─────────────────────────────────────────────────────────────────

TEST(FolderWatcher, PollModeLooksOnASchedule) {
    TempFolder vault;
    Calls calls;
    FolderWatcher watcher(polling(50ms), calls.callback());

    EXPECT_EQ(watcher.watch("s1", vault.path()), Method::poll);

    // No notifications needed: it simply asks again and again.
    EXPECT_TRUE(eventually([&] { return calls.count("s1") >= 3; }, 3s));
}

TEST(FolderWatcher, AMissingFolderIsPolledUntilItComesBack) {
    TempFolder parent;
    Calls calls;
    WatcherOptions o = inotify_only();
    o.poll_interval = 50ms;  // used for the fallback
    FolderWatcher watcher(o, calls.callback());

    // inotify can't watch what doesn't exist; polling notices when it appears.
    EXPECT_EQ(watcher.watch("s1", parent.path() / "unplugged-disk"), Method::poll);
    EXPECT_TRUE(eventually([&] { return calls.count("s1") >= 2; }, 3s));
}

TEST(FolderWatcher, InotifyFoldersGetASafetyLookNowAndThen) {
    TempFolder vault;
    Calls calls;
    WatcherOptions o = inotify_only();
    o.safety_interval = 50ms;
    FolderWatcher watcher(o, calls.callback());
    ASSERT_EQ(watcher.watch("s1", vault.path()), Method::inotify);

    // No change at all, still looked at: covers lost notifications.
    EXPECT_TRUE(eventually([&] { return calls.count("s1") >= 2; }, 3s));
}

TEST(FolderWatcher, ARemovedRootIsPolledSoItsReturnIsNoticed) {
    TempFolder parent;
    const fs::path vault = parent.path() / "Vault";
    fs::create_directory(vault);
    Calls calls;
    WatcherOptions o = inotify_only();
    o.poll_interval = 50ms;
    FolderWatcher watcher(o, calls.callback());
    ASSERT_EQ(watcher.watch("s1", vault), Method::inotify);

    fs::rename(vault, parent.path() / "Elsewhere");  // the vault goes away
    ASSERT_TRUE(eventually([&] { return calls.count("s1") >= 1; }, 3s));

    // From now on it is polled: calls keep coming without any notification.
    const int before = calls.count("s1");
    EXPECT_TRUE(eventually([&] { return calls.count("s1") >= before + 3; }, 3s));
}

// ── watch / unwatch ─────────────────────────────────────────────────────────

TEST(FolderWatcher, UnwatchStopsTheCalls) {
    TempFolder vault;
    Calls calls;
    FolderWatcher watcher(polling(20ms), calls.callback());
    watcher.watch("s1", vault.path());
    ASSERT_TRUE(eventually([&] { return calls.count("s1") >= 1; }, 3s));

    watcher.unwatch("s1");
    std::this_thread::sleep_for(50ms);  // a call already on its way may still land
    const int after = calls.count("s1");
    std::this_thread::sleep_for(200ms);

    EXPECT_EQ(calls.count("s1"), after);
    watcher.unwatch("never-watched");  // harmless
}

TEST(FolderWatcher, TwoSourcesMayShareAFolder) {
    TempFolder vault;
    fs::create_directory(vault.path() / "SQL");
    Calls calls;
    FolderWatcher watcher(inotify_only(), calls.callback());
    ASSERT_EQ(watcher.watch("vault", vault.path()), Method::inotify);
    ASSERT_EQ(watcher.watch("sql", vault.path() / "SQL"), Method::inotify);

    write_text(vault.path() / "SQL" / "Joins.md", "joins");
    EXPECT_TRUE(eventually([&] { return calls.count("vault") >= 1 && calls.count("sql") >= 1; }, 3s));

    // Unwatching one keeps the other's watch on the shared folder.
    watcher.unwatch("vault");
    std::this_thread::sleep_for(100ms);
    const int before = calls.count("sql");
    write_text(vault.path() / "SQL" / "Lateral.md", "lateral");
    EXPECT_TRUE(eventually([&] { return calls.count("sql") > before; }, 3s));
}

TEST(FolderWatcher, WatchingAgainReplacesTheOldWatch) {
    TempFolder a;
    TempFolder b;
    Calls calls;
    FolderWatcher watcher(inotify_only(), calls.callback());
    watcher.watch("s1", a.path());
    watcher.watch("s1", b.path());
    std::this_thread::sleep_for(100ms);
    const int before = calls.count("s1");

    write_text(a.path() / "old.md", "x");  // not watched any more
    std::this_thread::sleep_for(300ms);
    EXPECT_EQ(calls.count("s1"), before);

    write_text(b.path() / "new.md", "x");
    EXPECT_TRUE(eventually([&] { return calls.count("s1") > before; }, 3s));
}

TEST(FolderWatcher, StopsCleanlyWhileBusy) {
    TempFolder vault;
    std::atomic<int> calls{0};
    {
        FolderWatcher watcher(polling(1ms), [&](const std::string&) { calls.fetch_add(1); });
        for (int i = 0; i < 5; ++i) watcher.watch("s" + std::to_string(i), vault.path());
        std::this_thread::sleep_for(50ms);
    }  // destructor: stop the thread and wait for it
    const int after = calls.load();
    std::this_thread::sleep_for(50ms);
    EXPECT_EQ(calls.load(), after);  // no call after destruction
}
