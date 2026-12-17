// Live folders: sources read straight from a folder and kept up to date
// while it changes (Engine::add_folder).

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <memory>
#include <string>

#include "../support/folders.hpp"
#include "../support/pdf_fixture.hpp"
#include "search/engine/engine.hpp"

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using namespace search::engine;
using search::testing::eventually;
using search::testing::TempFolder;
using search::testing::write_text;
using search::watch::WatchMode;

namespace {

SearchRequest query(std::string q) {
    SearchRequest request;
    request.q = std::move(q);
    return request;
}

class LiveFolderTest : public ::testing::Test {
protected:
    TempFolder data{"search-live-data-"};
    TempFolder place{"search-live-folder-"};
    fs::path vault = place.path() / "Study";
    std::unique_ptr<Engine> engine;

    void SetUp() override {
        write_text(vault / "SQL" / "Joins.md", "# Joins\n\nA lateral join runs per row.");
        write_text(vault / "Index.md", "Start here: binary search notes.");
        write_text(vault / ".obsidian" / "workspace.md", "obsidian internals");
        write_text(vault / "picture.png", "not a note");
        engine = make_engine();
    }

    /// Fast settings for tests: notice changes within ~50 ms.
    static FolderOptions fast(WatchMode mode) {
        FolderOptions folders;
        folders.watcher.mode = mode;
        folders.watcher.poll_interval = 50ms;
        folders.watcher.debounce = 30ms;
        folders.watcher.max_delay = 300ms;
        folders.watcher.safety_interval = 1h;  // only real notifications in inotify tests
        return folders;
    }

    std::unique_ptr<Engine> make_engine(FolderOptions folders = fast(WatchMode::inotify)) {
        EngineOptions options;
        options.data_dir = data.path();
        options.folders = std::move(folders);
        return std::make_unique<Engine>(options);
    }

    Source add_vault() {
        Source source = engine->add_folder("", SourceKind::obsidian, vault.string());
        engine->wait_idle();
        return source;
    }

    std::size_t hits(const std::string& q) { return engine->search(query(q)).total; }

    Source source(const std::string& id) {
        for (const Source& s : engine->list_sources()) {
            if (s.id == id) return s;
        }
        return {};
    }
};

int status_of(const std::function<void()>& call) {
    try {
        call();
    } catch (const EngineError& e) {
        return e.status();
    }
    return 0;
}

}  // namespace

// ── Adding ──────────────────────────────────────────────────────────────────

TEST_F(LiveFolderTest, ReadsTheNotesInPlace) {
    const Source added = engine->add_folder("", SourceKind::obsidian, vault.string());
    EXPECT_EQ(added.status, SourceStatus::indexing);
    EXPECT_EQ(added.name, "Study");        // the folder's name
    EXPECT_EQ(added.vault_name, "Study");  // for obsidian:// links
    EXPECT_EQ(added.folder, fs::canonical(vault).string());
    EXPECT_EQ(added.watching, "inotify");
    engine->wait_idle();

    const Source ready = source(added.id);
    EXPECT_EQ(ready.status, SourceStatus::ready);
    EXPECT_EQ(ready.document_count, 2u);  // no .obsidian, no picture
    EXPECT_FALSE(ready.synced_at.empty());
    const auto response = engine->search(query("lateral"));
    ASSERT_EQ(response.total, 1u);
    EXPECT_EQ(response.results[0].location.path, "SQL/Joins.md");  // inside the vault
    EXPECT_EQ(hits("obsidian internals"), 0u);

    // Nothing was copied into the data folder.
    EXPECT_TRUE(fs::is_empty(data.path() / "files"));
}

TEST_F(LiveFolderTest, FilesFoldersReadPdfsToo) {
    write_text(vault / "lecture.pdf", search::testing::make_pdf({"Merge sort splits the array in halves"}));
    const Source added = engine->add_folder("Course", SourceKind::files, vault.string());
    engine->wait_idle();

    EXPECT_EQ(source(added.id).document_count, 3u);
    const auto response = engine->search(query("merge sort"));
    ASSERT_EQ(response.total, 1u);

    // The PDF is opened from its folder.
    const DocumentView view = engine->document(response.results[0].id, "");
    EXPECT_TRUE(view.has_file);
    EXPECT_EQ(fs::path(engine->document_file(view.id).path), fs::canonical(vault) / "lecture.pdf");
}

// ── Keeping up with changes ─────────────────────────────────────────────────

TEST_F(LiveFolderTest, AnEditShowsUpInSearchAndKeepsTheDocumentId) {
    add_vault();
    const std::string id = engine->search(query("lateral")).results.at(0).id;

    write_text(vault / "SQL" / "Joins.md", "# Joins\n\nA hash join builds a table first. Much longer text now.");

    ASSERT_TRUE(eventually([&] { return hits("hash") == 1; }));
    EXPECT_EQ(hits("lateral"), 0u);  // the old text is gone
    EXPECT_EQ(engine->search(query("hash")).results.at(0).id, id);  // open links keep working
}

TEST_F(LiveFolderTest, NewAndDeletedNotes) {
    const Source added = add_vault();

    write_text(vault / "Graphs" / "BFS.md", "Breadth first search uses a queue.");  // new folder too
    ASSERT_TRUE(eventually([&] { return hits("queue") == 1; }));
    EXPECT_EQ(source(added.id).document_count, 3u);

    fs::remove(vault / "Index.md");
    ASSERT_TRUE(eventually([&] { return hits("binary") == 0; }));
    EXPECT_EQ(source(added.id).document_count, 2u);
}

TEST_F(LiveFolderTest, ARenamedNoteIsFoundUnderItsNewPath) {
    add_vault();

    fs::rename(vault / "SQL" / "Joins.md", vault / "SQL" / "Lateral joins.md");

    ASSERT_TRUE(eventually([&] {
        const auto response = engine->search(query("lateral"));
        return response.total == 1 && response.results[0].location.path == "SQL/Lateral joins.md";
    }));
}

TEST_F(LiveFolderTest, PollingWorksWhereNotificationsDont) {
    engine = make_engine(fast(WatchMode::poll));  // what /mnt/c gets under WSL2
    const Source added = add_vault();
    EXPECT_EQ(added.watching, "poll");

    write_text(vault / "Polled.md", "Found by looking again every few seconds.");

    EXPECT_TRUE(eventually([&] { return hits("seconds") == 1; }));
}

TEST_F(LiveFolderTest, ChangesWhileTheServerWasOffArePickedUpOnStart) {
    const Source added = add_vault();
    engine.reset();  // server stopped

    write_text(vault / "Index.md", "Rewritten while the server was off: tries.");
    write_text(vault / "Offline.md", "Written offline about heaps.");
    fs::remove(vault / "SQL" / "Joins.md");

    engine = make_engine();  // server started again
    engine->wait_idle();

    EXPECT_EQ(hits("tries"), 1u);
    EXPECT_EQ(hits("heaps"), 1u);
    EXPECT_EQ(hits("lateral"), 0u);
    EXPECT_EQ(hits("binary"), 0u);
    EXPECT_EQ(source(added.id).watching, "inotify");  // and watched again
    write_text(vault / "After.md", "Edited after the restart: graphs.");
    EXPECT_TRUE(eventually([&] { return hits("graphs") == 1; }));
}

TEST_F(LiveFolderTest, AMissingFolderFailsAndComesBack) {
    const Source added = add_vault();

    fs::rename(vault, place.path() / "Moved away");
    ASSERT_TRUE(eventually([&] { return source(added.id).status == SourceStatus::failed; }));
    EXPECT_TRUE(source(added.id).error.starts_with("Folder not found")) << source(added.id).error;
    EXPECT_EQ(hits("lateral"), 0u);  // failed sources are not searched...

    fs::rename(place.path() / "Moved away", vault);
    ASSERT_TRUE(eventually([&] { return source(added.id).status == SourceStatus::ready; }));
    EXPECT_EQ(hits("lateral"), 1u);  // ...and are back with the folder
}

TEST_F(LiveFolderTest, AnEmptyVaultWaitsForNotes) {
    const fs::path empty = place.path() / "Empty";
    fs::create_directory(empty);
    const Source added = engine->add_folder("", SourceKind::obsidian, empty.string());
    engine->wait_idle();
    EXPECT_EQ(source(added.id).status, SourceStatus::failed);
    EXPECT_TRUE(source(added.id).error.starts_with("No Markdown notes in this folder yet")) << source(added.id).error;

    write_text(empty / "First.md", "The first note.");

    EXPECT_TRUE(eventually([&] { return source(added.id).status == SourceStatus::ready; }));
}

TEST_F(LiveFolderTest, BrokenAndScannedFilesAreReportedAndFixedFilesRecover) {
    write_text(vault / "broken.pdf", "not really a PDF");
    write_text(vault / "scan.pdf", search::testing::make_pdf({""}));
    const Source added = engine->add_folder("Course", SourceKind::files, vault.string());
    engine->wait_idle();
    const std::string warning = source(added.id).warning;
    EXPECT_NE(warning.find("1 PDF has (almost) no text to search"), std::string::npos) << warning;
    EXPECT_NE(warning.find("1 file could not be read: broken.pdf"), std::string::npos) << warning;

    write_text(vault / "broken.pdf", search::testing::make_pdf({"Now a real lecture about dynamic programming"}));

    ASSERT_TRUE(eventually([&] { return hits("dynamic programming") == 1; }));
    EXPECT_EQ(source(added.id).warning.find("could not be read"), std::string::npos);
}

TEST_F(LiveFolderTest, ReindexReadsEverythingAgain) {
    const Source added = add_vault();

    const Source again = engine->reindex(added.id);
    EXPECT_EQ(again.status, SourceStatus::indexing);
    engine->wait_idle();

    EXPECT_EQ(source(added.id).status, SourceStatus::ready);
    EXPECT_EQ(source(added.id).document_count, 2u);
    EXPECT_EQ(hits("lateral"), 1u);
}

TEST_F(LiveFolderTest, RemovingStopsWatching) {
    const Source added = add_vault();

    engine->remove(added.id);
    write_text(vault / "Later.md", "Written after the source was removed: stacks.");
    std::this_thread::sleep_for(300ms);
    engine->wait_idle();

    EXPECT_TRUE(engine->list_sources().empty());
    EXPECT_EQ(hits("stacks"), 0u);
    EXPECT_TRUE(fs::exists(vault / "Index.md"));  // the user's files are never touched
}

TEST_F(LiveFolderTest, UploadsStillWorkNextToLiveFolders) {
    add_vault();
    engine->add_upload("Uploaded", SourceKind::files, "", {{.path = "copy.txt", .bytes = "An uploaded copy about graphs."}});
    engine->wait_idle();

    EXPECT_EQ(hits("graphs"), 1u);
    EXPECT_EQ(hits("lateral"), 1u);
}

// ── What may be added ───────────────────────────────────────────────────────

TEST_F(LiveFolderTest, WindowsPathsAndBadPathsGiveClearErrors) {
    EXPECT_EQ(status_of([&] { (void)engine->add_folder("", SourceKind::obsidian, ""); }), 400);
    EXPECT_EQ(status_of([&] { (void)engine->add_folder("", SourceKind::obsidian, "relative/Notes"); }), 400);
    EXPECT_EQ(status_of([&] { (void)engine->add_folder("", SourceKind::obsidian, (vault / "nope").string()); }), 400);
    EXPECT_EQ(status_of([&] { (void)engine->add_folder("", SourceKind::website, vault.string()); }), 400);
    try {
        (void)engine->add_folder("", SourceKind::obsidian, "C:\\Users\\Rahim\\Obsidian\\Study");
        FAIL();
    } catch (const EngineError& e) {
        // Understood as the WSL path (which does not exist in this test).
        EXPECT_NE(std::string(e.what()).find("/mnt/c/Users/Rahim/Obsidian/Study"), std::string::npos) << e.what();
    }
}

TEST_F(LiveFolderTest, TheSameFolderCanBeAddedOnlyOnce) {
    add_vault();
    // Same folder, written differently: still the same folder.
    EXPECT_EQ(status_of([&] { (void)engine->add_folder("", SourceKind::files, (vault / "SQL" / "..").string() + "/"); }),
              409);
}

TEST_F(LiveFolderTest, OffWhenTheServerIsReachableFromOtherComputers) {
    FolderOptions off = fast(WatchMode::inotify);
    off.enabled = false;
    engine = make_engine(off);

    EXPECT_EQ(status_of([&] { (void)engine->add_folder("", SourceKind::obsidian, vault.string()); }), 403);
}

TEST_F(LiveFolderTest, OnlyAllowedFoldersWhenAListIsGiven) {
    FolderOptions limited = fast(WatchMode::inotify);
    limited.allowed_roots = {vault / "SQL"};
    engine = make_engine(limited);

    EXPECT_EQ(status_of([&] { (void)engine->add_folder("", SourceKind::obsidian, vault.string()); }), 403);
    EXPECT_EQ(status_of([&] { (void)engine->add_folder("", SourceKind::obsidian, (vault / "SQL").string()); }), 0);
    // "../" can't be used to step outside.
    EXPECT_EQ(status_of([&] { (void)engine->add_folder("", SourceKind::files, (vault / "SQL" / "..").string()); }),
              403);
    engine->wait_idle();
}
