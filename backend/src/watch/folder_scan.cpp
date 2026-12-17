#include "search/watch/folder_scan.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <system_error>

namespace fs = std::filesystem;

namespace search::watch {

namespace {

bool is_hidden(const fs::path& path) {
    const std::string name = path.filename().string();
    return !name.empty() && name.front() == '.';
}

std::string lowercase_extension(const fs::path& path) {
    std::string ext = path.extension().string();
    std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
}

bool wanted(const fs::path& path, FileFilter filter) {
    const std::string ext = lowercase_extension(path);
    if (filter == FileFilter::notes) return ext == ".md";
    return ext == ".md" || ext == ".pdf" || ext == ".txt";
}

/// Walks `root`, calling on_folder for each folder entered and on_file for
/// each regular file, with the skipping rules of scan_folder.
template <typename OnFolder, typename OnFile>
void walk(const fs::path& root, OnFolder on_folder, OnFile on_file) {
    std::error_code error;
    if (!fs::is_directory(root, error)) {
        throw std::runtime_error("Folder not found: " + root.string());
    }
    on_folder(root);

    // skip_permission_denied: one unreadable subfolder must not stop the whole scan.
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, error);
    if (error) throw std::runtime_error("Cannot read folder " + root.string() + ": " + error.message());

    for (const fs::recursive_directory_iterator end; it != end; it.increment(error)) {
        if (error) {
            // An entry vanished or became unreadable while we walked: skip it.
            error.clear();
            continue;
        }
        const fs::directory_entry& entry = *it;
        if (is_hidden(entry.path())) {
            if (entry.is_directory(error)) it.disable_recursion_pending();
            continue;
        }
        if (entry.is_symlink(error)) {
            // Links to files are fine; links to folders are not entered.
            if (entry.is_directory(error)) it.disable_recursion_pending();
            else if (entry.is_regular_file(error)) on_file(entry);
            continue;
        }
        if (entry.is_directory(error)) {
            on_folder(entry.path());
        } else if (entry.is_regular_file(error)) {
            on_file(entry);
        }
    }
}

}  // namespace

Snapshot scan_folder(const fs::path& root, FileFilter filter) {
    Snapshot snapshot;
    walk(root, [](const fs::path&) {}, [&](const fs::directory_entry& entry) {
        if (!wanted(entry.path(), filter)) return;
        std::error_code error;
        const auto modified = fs::last_write_time(entry.path(), error);
        const auto size = fs::file_size(entry.path(), error);
        if (error) return;  // deleted between listing and looking
        const std::string relative = entry.path().lexically_relative(root).generic_string();
        snapshot[relative] = FileStamp{
            .modified = static_cast<std::int64_t>(modified.time_since_epoch().count()),
            .size = static_cast<std::uint64_t>(size),
        };
    });
    return snapshot;
}

std::vector<fs::path> list_folders(const fs::path& root) {
    std::vector<fs::path> folders;
    walk(root, [&](const fs::path& folder) { folders.push_back(folder); }, [](const fs::directory_entry&) {});
    return folders;
}

Changes diff(const Snapshot& before, const Snapshot& after) {
    Changes changes;
    auto old_it = before.begin();
    auto new_it = after.begin();
    // Both are sorted by path: walk them side by side.
    while (old_it != before.end() || new_it != after.end()) {
        if (new_it == after.end() || (old_it != before.end() && old_it->first < new_it->first)) {
            changes.removed.push_back(old_it->first);  // only in "before"
            ++old_it;
        } else if (old_it == before.end() || new_it->first < old_it->first) {
            changes.added.push_back(new_it->first);  // only in "after"
            ++new_it;
        } else {
            if (old_it->second != new_it->second) changes.modified.push_back(new_it->first);
            ++old_it;
            ++new_it;
        }
    }
    return changes;
}

std::string normalize_folder_input(std::string_view input) {
    auto trim = [](std::string_view s) {
        const auto first = s.find_first_not_of(" \t\r\n");
        if (first == std::string_view::npos) return std::string_view{};
        return s.substr(first, s.find_last_not_of(" \t\r\n") - first + 1);
    };
    std::string_view text = trim(input);
    if (text.size() >= 2 && text.front() == '"' && text.back() == '"') text = trim(text.substr(1, text.size() - 2));

    std::string path(text);
    // "C:\..." or "C:/..." or just "C:": a Windows drive, seen from WSL at /mnt/<letter>.
    const bool windows = path.size() >= 2 && std::isalpha(static_cast<unsigned char>(path[0])) && path[1] == ':' &&
                         (path.size() == 2 || path[2] == '\\' || path[2] == '/');
    if (windows) {
        std::string rest = path.substr(2);
        std::ranges::replace(rest, '\\', '/');
        const char drive = static_cast<char>(std::tolower(static_cast<unsigned char>(path[0])));
        path = std::string("/mnt/") + drive + rest;
    }
    while (path.size() > 1 && path.back() == '/') path.pop_back();
    return path;
}

}  // namespace search::watch
