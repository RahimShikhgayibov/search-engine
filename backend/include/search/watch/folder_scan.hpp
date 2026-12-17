#pragma once

// Looking at a folder: which files are there, and what changed since the
// last look.
//
// This is the part that decides WHAT changed. The watcher (folder_watcher)
// only says WHEN to look again. Keeping the two apart makes the result
// reliable: even if a change notification is lost, the next look compares
// the whole folder and still finds the change.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace search::watch {

/// What a file looked like at one look: when it was last written and its
/// size. Two stamps differ = the file was changed (or replaced).
struct FileStamp {
    std::int64_t modified = 0;  ///< last write time (an opaque number, only compared)
    std::uint64_t size = 0;     ///< bytes

    bool operator==(const FileStamp&) const = default;
};

/// Every file of a folder that matters, by its path inside the folder,
/// always with '/' ("SQL/Joins.md"). Sorted by path (std::map).
using Snapshot = std::map<std::string, FileStamp>;

/// Which files a folder source reads.
enum class FileFilter {
    notes,      ///< Obsidian vault: Markdown notes (.md)
    documents,  ///< any folder: PDF, TXT and Markdown
};

/// Lists the files of `root` and all its subfolders that `filter` wants.
///
/// Skipped: hidden files and folders (name starts with '.': ".obsidian",
/// ".trash", ".git"), and folders reached through a symlink (a link back to
/// a parent folder would make the walk endless). Files that disappear while
/// we look are simply left out.
/// Throws std::runtime_error when `root` is not a folder we can read.
[[nodiscard]] Snapshot scan_folder(const std::filesystem::path& root, FileFilter filter);

/// `root` and every subfolder scan_folder would enter (same skipping rules),
/// for the watcher to watch each one.
[[nodiscard]] std::vector<std::filesystem::path> list_folders(const std::filesystem::path& root);

/// The difference between two looks at the same folder.
struct Changes {
    std::vector<std::string> added;     ///< new files
    std::vector<std::string> modified;  ///< same path, different stamp
    std::vector<std::string> removed;   ///< gone (deleted, renamed or moved away)

    [[nodiscard]] bool empty() const { return added.empty() && modified.empty() && removed.empty(); }
};

/// What changed from `before` to `after`. Both maps are sorted, so one walk
/// through both side by side is enough (like merging two sorted lists).
[[nodiscard]] Changes diff(const Snapshot& before, const Snapshot& after);

/// Turns what a user pastes into a Linux path:
///   "C:\Users\Rahim\Notes"      -> "/mnt/c/Users/Rahim/Notes"  (Windows path, seen from WSL)
///   "\"/home/rahim/Notes\""     -> "/home/rahim/Notes"         (Explorer's "Copy as path" adds quotes)
///   "/home/rahim/Notes/"        -> "/home/rahim/Notes"
/// Anything else is returned trimmed.
[[nodiscard]] std::string normalize_folder_input(std::string_view input);

}  // namespace search::watch
