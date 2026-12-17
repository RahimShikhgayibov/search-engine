#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "search/engine/types.hpp"
#include "search/ranking/bm25.hpp"
#include "search/watch/folder_watcher.hpp"

namespace search::engine {

/// One page a crawler found.
struct CrawledPage {
    std::string url;
    std::string title;
    std::string text;
};

/// What to crawl.
struct CrawlRequest {
    std::string start_url;
    int max_pages = 100;
};

/// The crawler, plugged in from outside (step 9). It calls `on_page` for
/// every page it reads and stops early when `on_page` returns false or
/// `stop` is requested. It throws when the site can't be crawled at all.
/// Tests plug in a fake one: no network needed.
using CrawlFunction = std::function<void(const CrawlRequest&, std::stop_token stop,
                                         const std::function<bool(CrawledPage)>& on_page)>;

/// Live folders: sources read straight from a folder on the server's
/// computer and kept up to date (add_folder).
struct FolderOptions {
    /// Off = add_folder answers 403. The server turns this off when it can
    /// be reached from other computers: anyone who can call the API could
    /// otherwise make it read any folder of the machine.
    bool enabled = true;
    /// If not empty, only folders inside one of these may be added.
    std::vector<std::filesystem::path> allowed_roots;
    /// inotify / polling, intervals (see folder_watcher.hpp).
    watch::WatcherOptions watcher;
};

struct EngineOptions {
    /// Where sources, documents and original files are kept between runs.
    std::filesystem::path data_dir;
    /// Leave empty to disable websites (adding one then fails with 501).
    CrawlFunction crawl;
    ranking::Bm25Params bm25;
    FolderOptions folders;
};

/// The whole search engine behind the API: sources, documents, the index,
/// ranking, storage on disk and background indexing.
///
/// Thread safety: every public method can be called from many threads at
/// once (the HTTP server answers requests in parallel). Searches share a
/// read lock; changes take a write lock. Slow work (reading files,
/// crawling) runs on one background thread, outside the lock.
class Engine {
public:
    /// Loads everything saved in `options.data_dir` (creating it if needed)
    /// and rebuilds the index from it.
    explicit Engine(EngineOptions options);

    /// Stops background work (a running crawl is asked to stop) and waits.
    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    // ── Sources ──────────────────────────────────────────────────────────────

    /// Newest first.
    [[nodiscard]] std::vector<Source> list_sources() const;

    /// Adds uploaded files (kind = files) or a vault (kind = obsidian).
    /// Returns at once with status "indexing"; files are read in the
    /// background. Throws EngineError 400 (nothing usable) or 413 (too big).
    Source add_upload(const std::string& name, SourceKind kind, const std::string& vault_name,
                      std::vector<UploadedFile> files);

    /// Adds a website to crawl in the background. Throws EngineError 400 for
    /// a bad URL or page limit, 501 when no crawler is plugged in.
    Source add_website(const std::string& name, const std::string& url, int max_pages);

    /// Adds a live folder: `path` is a folder on this computer, read in place
    /// (nothing is copied) and watched, so added, edited, renamed and deleted
    /// files show up in search within seconds. kind = obsidian (Markdown
    /// notes) or files (PDF, TXT, MD). A Windows path ("C:\\Users\\...") is
    /// turned into its WSL form ("/mnt/c/Users/...").
    /// Returns at once with status "indexing". Throws EngineError 400 (no
    /// such folder, not a full path), 403 (live folders off, or outside the
    /// allowed folders), 409 (this folder is already a source).
    Source add_folder(const std::string& name, SourceKind kind, const std::string& path);

    /// The live-folder settings this engine runs with (for /api/config).
    [[nodiscard]] const FolderOptions& folder_options() const;

    /// Reads the files / crawls the site again. Throws EngineError 404.
    Source reindex(const std::string& source_id);

    /// Removes a source, its documents and its files. Throws EngineError 404.
    void remove(const std::string& source_id);

    // ── Reading ──────────────────────────────────────────────────────────────

    /// Ranked results. Words that appear nowhere are matched to known words
    /// within a few typos ("fuzy" -> "fuzzy"), and `did_you_mean` then
    /// carries the corrected query.
    [[nodiscard]] SearchResponse search(const SearchRequest& request) const;

    /// Autocomplete: completions of the last word of `prefix`, most common
    /// words first, each returned as the whole query ("binary se" ->
    /// "binary search"). At most `limit` (1..10).
    [[nodiscard]] std::vector<std::string> suggest(std::string_view prefix, std::size_t limit) const;

    /// One document in full, with the matches of `q` marked. Throws 404.
    [[nodiscard]] DocumentView document(const std::string& id, std::string_view q) const;

    /// The original uploaded file of a document (PDFs). Throws 404.
    [[nodiscard]] StoredFile document_file(const std::string& id) const;

    /// Blocks until no background work is left (used by tests and shutdown).
    void wait_idle();

private:
    struct State;  // all data, defined in engine.cpp ("pimpl")
    std::unique_ptr<State> state_;
};

}  // namespace search::engine
