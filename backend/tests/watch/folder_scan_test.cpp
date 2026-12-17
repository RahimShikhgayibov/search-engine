#include "search/watch/folder_scan.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

#include "../support/folders.hpp"

namespace fs = std::filesystem;
using namespace search::watch;
using search::testing::TempFolder;
using search::testing::write_text;

namespace {

std::vector<std::string> paths(const Snapshot& snapshot) {
    std::vector<std::string> out;
    for (const auto& [path, stamp] : snapshot) out.push_back(path);
    return out;
}

using Paths = std::vector<std::string>;

}  // namespace

// ── scan_folder ─────────────────────────────────────────────────────────────

TEST(ScanFolder, ListsWantedFilesRecursivelyWithSlashPaths) {
    TempFolder vault;
    write_text(vault.path() / "Index.md", "# Index");
    write_text(vault.path() / "SQL" / "Joins.md", "joins");
    write_text(vault.path() / "SQL" / "Deep" / "Lateral.md", "lateral");
    write_text(vault.path() / "image.png", "png");
    write_text(vault.path() / "lecture.pdf", "%PDF");

    EXPECT_EQ(paths(scan_folder(vault.path(), FileFilter::notes)),
              (Paths{"Index.md", "SQL/Deep/Lateral.md", "SQL/Joins.md"}));
    EXPECT_EQ(paths(scan_folder(vault.path(), FileFilter::documents)),
              (Paths{"Index.md", "SQL/Deep/Lateral.md", "SQL/Joins.md", "lecture.pdf"}));
}

TEST(ScanFolder, SkipsHiddenFilesAndFolders) {
    TempFolder vault;
    write_text(vault.path() / "Note.md", "note");
    write_text(vault.path() / ".obsidian" / "workspace.md", "obsidian's own");
    write_text(vault.path() / ".trash" / "Old.md", "deleted note");
    write_text(vault.path() / ".hidden.md", "hidden");

    EXPECT_EQ(paths(scan_folder(vault.path(), FileFilter::notes)), (Paths{"Note.md"}));
}

TEST(ScanFolder, ExtensionsAreCaseInsensitive) {
    TempFolder folder;
    write_text(folder.path() / "A.MD", "a");
    write_text(folder.path() / "B.Pdf", "b");

    EXPECT_EQ(paths(scan_folder(folder.path(), FileFilter::documents)), (Paths{"A.MD", "B.Pdf"}));
}

TEST(ScanFolder, KeepsNonAsciiNames) {
    TempFolder vault;
    write_text(vault.path() / "Şəhər" / "Bakı.md", "Bakı");

    EXPECT_EQ(paths(scan_folder(vault.path(), FileFilter::notes)), (Paths{"Şəhər/Bakı.md"}));
}

TEST(ScanFolder, StampsHoldSize) {
    TempFolder vault;
    write_text(vault.path() / "a.md", "12345");

    EXPECT_EQ(scan_folder(vault.path(), FileFilter::notes).at("a.md").size, 5u);
}

TEST(ScanFolder, DoesNotFollowLinkedFolders) {
    TempFolder vault;
    write_text(vault.path() / "A" / "note.md", "x");
    fs::create_directory_symlink(vault.path(), vault.path() / "A" / "loop");  // A/loop -> vault

    EXPECT_EQ(paths(scan_folder(vault.path(), FileFilter::notes)), (Paths{"A/note.md"}));
}

TEST(ScanFolder, AMissingFolderIsAnError) {
    TempFolder parent;
    EXPECT_THROW((void)scan_folder(parent.path() / "nope", FileFilter::notes), std::runtime_error);
    write_text(parent.path() / "file.md", "x");
    EXPECT_THROW((void)scan_folder(parent.path() / "file.md", FileFilter::notes), std::runtime_error);
}

TEST(ListFolders, ListsTheRootAndVisibleSubfolders) {
    TempFolder vault;
    fs::create_directories(vault.path() / "SQL" / "Deep");
    fs::create_directories(vault.path() / ".obsidian" / "plugins");

    const auto folders = list_folders(vault.path());

    ASSERT_EQ(folders.size(), 3u);
    EXPECT_EQ(folders[0], vault.path());
}

// ── diff ────────────────────────────────────────────────────────────────────

TEST(Diff, FindsAddedModifiedAndRemovedFiles) {
    const Snapshot before{{"a.md", {.modified = 10, .size = 300}},
                          {"b.md", {.modified = 9, .size = 120}},
                          {"same.md", {.modified = 5, .size = 50}}};
    const Snapshot after{{"a.md", {.modified = 15, .size = 340}},
                         {"c.md", {.modified = 16, .size = 80}},
                         {"same.md", {.modified = 5, .size = 50}}};

    const Changes changes = diff(before, after);

    EXPECT_EQ(changes.added, (Paths{"c.md"}));
    EXPECT_EQ(changes.modified, (Paths{"a.md"}));
    EXPECT_EQ(changes.removed, (Paths{"b.md"}));
    EXPECT_FALSE(changes.empty());
}

TEST(Diff, ATimeOrASizeChangeIsEnough) {
    const Snapshot before{{"a.md", {.modified = 1, .size = 10}}, {"b.md", {.modified = 1, .size = 10}}};
    const Snapshot after{{"a.md", {.modified = 2, .size = 10}}, {"b.md", {.modified = 1, .size = 11}}};

    EXPECT_EQ(diff(before, after).modified, (Paths{"a.md", "b.md"}));
}

TEST(Diff, EmptySnapshots) {
    const Snapshot some{{"a.md", {}}, {"b.md", {}}};

    EXPECT_TRUE(diff({}, {}).empty());
    EXPECT_TRUE(diff(some, some).empty());
    EXPECT_EQ(diff({}, some).added, (Paths{"a.md", "b.md"}));
    EXPECT_EQ(diff(some, {}).removed, (Paths{"a.md", "b.md"}));
}

TEST(Diff, ARenameIsARemoveAndAnAdd) {
    TempFolder vault;
    write_text(vault.path() / "Old name.md", "text");
    const Snapshot before = scan_folder(vault.path(), FileFilter::notes);
    fs::rename(vault.path() / "Old name.md", vault.path() / "New name.md");

    const Changes changes = diff(before, scan_folder(vault.path(), FileFilter::notes));

    EXPECT_EQ(changes.added, (Paths{"New name.md"}));
    EXPECT_EQ(changes.removed, (Paths{"Old name.md"}));
}

TEST(Diff, SeesARealEdit) {
    TempFolder vault;
    write_text(vault.path() / "a.md", "first");
    const Snapshot before = scan_folder(vault.path(), FileFilter::notes);
    write_text(vault.path() / "a.md", "second version");

    EXPECT_EQ(diff(before, scan_folder(vault.path(), FileFilter::notes)).modified, (Paths{"a.md"}));
}

// ── normalize_folder_input ──────────────────────────────────────────────────

TEST(NormalizeFolderInput, WindowsPathsBecomeWslPaths) {
    EXPECT_EQ(normalize_folder_input("C:\\Users\\Rahim\\Obsidian\\Study"), "/mnt/c/Users/Rahim/Obsidian/Study");
    EXPECT_EQ(normalize_folder_input("d:/Notes"), "/mnt/d/Notes");
    EXPECT_EQ(normalize_folder_input("C:\\"), "/mnt/c");
    EXPECT_EQ(normalize_folder_input("E:"), "/mnt/e");
}

TEST(NormalizeFolderInput, QuotesSpacesAndTrailingSlashesGo) {
    EXPECT_EQ(normalize_folder_input("  \"C:\\My Notes\\\"  "), "/mnt/c/My Notes");
    EXPECT_EQ(normalize_folder_input("/home/rahim/Notes/"), "/home/rahim/Notes");
    EXPECT_EQ(normalize_folder_input("/"), "/");
    EXPECT_EQ(normalize_folder_input("   "), "");
}

TEST(NormalizeFolderInput, LinuxPathsStayAsTheyAre) {
    EXPECT_EQ(normalize_folder_input("/home/rahim/Şəhər"), "/home/rahim/Şəhər");
    EXPECT_EQ(normalize_folder_input("relative/path"), "relative/path");
}
