#include "search/engine/engine.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <limits>
#include <fstream>
#include <map>
#include <mutex>
#include <shared_mutex>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

#include <nlohmann/json.hpp>

#include "search/engine/highlighting.hpp"
#include "search/engine/query.hpp"
#include "search/fuzzy/levenshtein.hpp"
#include "search/fuzzy/vocabulary.hpp"
#include "search/index/inverted_index.hpp"
#include "search/ingest/document.hpp"
#include "search/text/stemming.hpp"
#include "search/text/tokenizer.hpp"
#include "search/text/unicode.hpp"
#include "search/watch/folder_scan.hpp"
#include "search/watch/folder_watcher.hpp"
#include "worker.hpp"

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace search::engine {

// ── Small enum helpers ──────────────────────────────────────────────────────

const char* to_string(SourceKind kind) {
    switch (kind) {
        case SourceKind::files: return "files";
        case SourceKind::obsidian: return "obsidian";
        case SourceKind::website: return "website";
    }
    return "files";
}

const char* to_string(SourceStatus status) {
    switch (status) {
        case SourceStatus::indexing: return "indexing";
        case SourceStatus::ready: return "ready";
        case SourceStatus::failed: return "failed";
    }
    return "failed";
}

std::optional<SourceKind> parse_source_kind(std::string_view text) {
    if (text == "files") return SourceKind::files;
    if (text == "obsidian") return SourceKind::obsidian;
    if (text == "website") return SourceKind::website;
    return std::nullopt;
}

namespace {

/// Big enough for textbooks full of pictures. Each file is read into memory
/// whole, so there must be some limit.
constexpr std::size_t kMaxFileBytes = std::size_t{100} * 1024 * 1024;
constexpr int kMaxPagesLimit = 500;

std::optional<SourceStatus> parse_status(std::string_view text) {
    if (text == "indexing") return SourceStatus::indexing;
    if (text == "ready") return SourceStatus::ready;
    if (text == "failed") return SourceStatus::failed;
    return std::nullopt;
}

std::optional<ingest::DocumentType> parse_document_type(std::string_view text) {
    if (text == "pdf") return ingest::DocumentType::pdf;
    if (text == "text") return ingest::DocumentType::text;
    if (text == "markdown") return ingest::DocumentType::markdown;
    if (text == "web") return ingest::DocumentType::web;
    return std::nullopt;
}

std::string now_iso() {
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    return std::format("{:%FT%TZ}", now);
}

std::string trim(std::string_view s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) return "";
    const auto last = s.find_last_not_of(" \t\r\n");
    return std::string(s.substr(first, last - first + 1));
}

/// Writes a file so it is never half-written: write a temporary file next
/// to it, then rename. A rename on the same disk is atomic, so a crash
/// leaves either the old file or the new one, never a broken mix.
void write_atomic(const fs::path& path, std::string_view data) {
    const fs::path tmp = path.string() + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) throw std::runtime_error("cannot write " + tmp.string());
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!out) throw std::runtime_error("cannot write " + tmp.string());
    }
    fs::rename(tmp, path);
}

std::string read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot read " + path.string());
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

std::string lowercase_extension(std::string_view path) {
    const auto dot = path.find_last_of('.');
    if (dot == std::string_view::npos) return "";
    std::string ext(path.substr(dot));
    std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
}

/// "Study/SQL/Joins.md" -> "Study" (empty when there is no folder).
std::string root_folder(std::string_view path) {
    const auto slash = path.find('/');
    return slash == std::string_view::npos ? "" : std::string(path.substr(0, slash));
}

bool has_hidden_obsidian_folder(std::string_view path) {
    std::size_t start = 0;
    while (start <= path.size()) {
        auto end = path.find('/', start);
        if (end == std::string_view::npos) end = path.size();
        const auto part = path.substr(start, end - start);
        if (part == ".obsidian" || part == ".trash") return true;
        start = end + 1;
    }
    return false;
}

bool looks_like_http_url(std::string_view url) {
    for (std::string_view scheme : {"http://", "https://"}) {
        if (url.starts_with(scheme)) {
            const auto host = url.substr(scheme.size());
            return !host.empty() && host.front() != '/' && host.find_first_of(" \t") == std::string_view::npos;
        }
    }
    return false;
}

/// "a.pdf" / "a.pdf, b.pdf" / "a.pdf, b.pdf, c.pdf and 4 more": a list
/// short enough for one line in the UI.
std::string list_names(const std::vector<std::string>& names) {
    constexpr std::size_t kShown = 3;
    std::string out;
    for (std::size_t i = 0; i < names.size() && i < kShown; ++i) {
        if (i > 0) out += ", ";
        out += names[i];
    }
    if (names.size() > kShown) out += std::format(" and {} more", names.size() - kShown);
    return out;
}

/// "1 file" / "2 files".
std::string count_files(std::size_t n) { return std::format("{} file{}", n, n == 1 ? "" : "s"); }

/// A PDF "has (almost) no text" when there is close to nothing to search in
/// it: fewer than 3 words per page on average. A scanned PDF is pictures of
/// pages; at most a page number or a scanner app's name comes out as text.
/// This is a guess, not a proof: a PDF of pictures with one-word captions is
/// flagged too, which is still true to say (there is little to search).
/// (Other files are never flagged: an empty note is simply empty, which is
/// normal in an Obsidian vault.)
bool looks_scanned(const ingest::ExtractedDocument& doc, std::size_t body_words) {
    if (doc.type != ingest::DocumentType::pdf) return false;
    const std::size_t pages = std::max<std::size_t>(1, doc.page_starts.size());
    return body_words < 3 * pages;
}

/// The warning of a source: PDFs with (almost) no text, and files that could
/// not be read. Empty when there is nothing to say.
std::string describe_problems(const std::vector<std::string>& scanned, const std::vector<std::string>& unreadable,
                              const std::string& first_error) {
    std::string warning;
    if (!scanned.empty()) {
        const bool one = scanned.size() == 1;
        warning = std::format("{} PDF{} {} (almost) no text to search (scanned pages? Text recognition is "
                              "not supported yet): {}.",
                              scanned.size(), one ? "" : "s", one ? "has" : "have", list_names(scanned));
    }
    if (!unreadable.empty()) {
        if (!warning.empty()) warning += ' ';
        warning += std::format("{} could not be read: {} ({}).", count_files(unreadable.size()),
                               list_names(unreadable), first_error);
    }
    return warning;
}

/// Number of words in a text, counted the way the index counts them.
std::size_t word_count(std::string_view text) { return text::tokenize(text).size(); }

/// One document as the engine keeps it.
struct StoredDocument {
    std::string id;         ///< "d17": the id the API and the frontend use
    std::string source_id;
    ingest::ExtractedDocument data;
    std::string path;       ///< files and notes
    std::string url;        ///< web pages
    std::string original;   ///< original file's name in files/ ("" for web pages and live folders)
    watch::FileStamp stamp; ///< live folders: the file's time and size when it was read
    index::DocId doc = 0;   ///< internal id in the index; rebuilt on every start
    std::size_t body_words = 0;  ///< only while indexing: words outside the title
};

/// One file waiting to be (re)read by the background thread.
struct PendingFile {
    std::string document_id;
    std::string path;
    std::string original;
};

}  // namespace

// ── All engine data ─────────────────────────────────────────────────────────

struct Engine::State {
    EngineOptions options;
    fs::path files_dir;
    fs::path sources_dir;

    /// Many readers (searches) at once, or one writer.
    mutable std::shared_mutex mutex;

    index::InvertedIndex index;
    std::vector<Source> sources;  // newest first
    std::unordered_map<std::string, StoredDocument> documents;      // by document id
    std::unordered_map<index::DocId, std::string> document_by_doc;  // index id -> document id
    /// Bumped on every reindex/remove, so an outdated background job knows
    /// its result is no longer wanted.
    std::unordered_map<std::string, std::uint64_t> generations;
    std::uint64_t next_source = 1;
    std::uint64_t next_document = 1;

    /// Changes whenever the index changes, so the vocabulary knows when it
    /// is out of date.
    std::uint64_t index_version = 0;

    /// The vocabulary trie (fuzzy search, suggestions), rebuilt from the
    /// index only when a search needs it and the index has changed since.
    /// Many searches may hold the old one while a new one is built, hence
    /// shared_ptr; its own small mutex because searches only hold a read lock.
    mutable std::mutex vocabulary_mutex;
    mutable std::shared_ptr<const fuzzy::Vocabulary> vocabulary;
    mutable std::uint64_t vocabulary_version = std::numeric_limits<std::uint64_t>::max();

    /// Caller holds at least a read lock on `mutex`.
    std::shared_ptr<const fuzzy::Vocabulary> current_vocabulary() const {
        std::lock_guard guard(vocabulary_mutex);
        if (!vocabulary || vocabulary_version != index_version) {
            auto fresh = std::make_shared<fuzzy::Vocabulary>();
            index.for_each_term([&](std::string_view term, std::size_t df) { fresh->add(term, df); });
            vocabulary = std::move(fresh);
            vocabulary_version = index_version;
        }
        return vocabulary;
    }

    /// What the engine knows about each live folder (guarded by `mutex`).
    struct LiveFolder {
        watch::Snapshot known;                          ///< the folder at the last look
        std::map<std::string, std::string> ids;         ///< file path -> document id (kept across edits)
        std::map<std::string, std::string> unreadable;  ///< file path -> why it could not be read
        bool queued = false;                            ///< a sync job is already waiting
    };
    std::unordered_map<std::string, LiveFolder> live;  // by source id

    /// Background jobs (run on the worker thread, defined below).
    void index_files(const std::string& source_id, std::uint64_t generation, const std::vector<PendingFile>& files);
    void crawl_site(const std::string& source_id, std::uint64_t generation, std::stop_token stop);
    void sync_folder(const std::string& source_id, std::uint64_t generation, bool full);

    /// Called by the watcher (its own thread) when a folder may have changed.
    void queue_sync(const std::string& source_id) {
        std::unique_lock lock(mutex);
        const Source* source = find_source(source_id);
        if (!source || source->folder.empty()) return;
        LiveFolder& folder = live[source_id];
        if (folder.queued) return;  // one waiting sync is enough: it will see every change
        folder.queued = true;
        worker.push([this, source_id, generation = generations[source_id]](std::stop_token) {
            sync_folder(source_id, generation, false);
        });
    }

    /// Runs the jobs above, one at a time. Destroyed before everything
    /// declared above it, which its jobs use.
    Worker worker;

    /// Declared after the worker, so destroyed BEFORE it: the watcher's
    /// callback queues jobs on the worker. (Jobs never use the watcher.)
    std::unique_ptr<watch::FolderWatcher> watcher;

    // Every method below expects the caller to hold the right lock.

    Source* find_source(const std::string& id) {
        auto it = std::ranges::find(sources, id, &Source::id);
        return it == sources.end() ? nullptr : &*it;
    }
    const Source* find_source(const std::string& id) const {
        auto it = std::ranges::find(sources, id, &Source::id);
        return it == sources.end() ? nullptr : &*it;
    }

    std::string new_document_id() { return "d" + std::to_string(next_document++); }

    /// Puts a document into the index and the maps.
    void add_document(StoredDocument doc) {
        ++index_version;
        doc.doc = index.add_document(doc.data.title, doc.data.plain);
        document_by_doc[doc.doc] = doc.id;
        std::string id = doc.id;
        documents[id] = std::move(doc);
    }

    /// Takes one document out of the index and the maps.
    void remove_document(const std::string& document_id) {
        auto it = documents.find(document_id);
        if (it == documents.end()) return;
        ++index_version;
        index.remove_document(it->second.doc);
        document_by_doc.erase(it->second.doc);
        documents.erase(it);
    }

    /// Words a document has outside its title (the index counted them).
    std::size_t body_words(const StoredDocument& doc) const {
        return index.document_length(doc.doc) - index.title_length(doc.doc);
    }

    /// Count, status and warning of a live folder, from its documents.
    void update_folder_status(Source& source) {
        const LiveFolder& folder = live[source.id];
        std::vector<std::string> scanned;
        for (const auto& [path, id] : folder.ids) {
            const StoredDocument& doc = documents.at(id);
            if (looks_scanned(doc.data, body_words(doc))) scanned.push_back(path);
        }
        std::vector<std::string> unreadable;
        for (const auto& [path, reason] : folder.unreadable) unreadable.push_back(path);
        const std::string first_error = folder.unreadable.empty() ? "" : folder.unreadable.begin()->second;
        const std::string warning = describe_problems(scanned, unreadable, first_error);

        source.document_count = folder.ids.size();
        if (folder.ids.empty()) {
            source.status = SourceStatus::failed;
            source.error = source.kind == SourceKind::obsidian
                               ? "No Markdown notes in this folder yet. It is watched: notes you add will show up."
                               : "No PDF, TXT or Markdown files in this folder yet. It is watched: files you add "
                                 "will show up.";
            if (!warning.empty()) source.error += ' ' + warning;
            source.warning.clear();
        } else if (scanned.size() == folder.ids.size()) {
            source.status = SourceStatus::failed;
            source.error = "No text found to search. " + warning;
            source.warning.clear();
        } else {
            source.status = SourceStatus::ready;
            source.error.clear();
            source.warning = warning;
        }
    }

    /// Takes every document of a source out of the index and the maps.
    void remove_documents_of(const std::string& source_id) {
        ++index_version;
        for (auto it = documents.begin(); it != documents.end();) {
            if (it->second.source_id == source_id) {
                index.remove_document(it->second.doc);
                document_by_doc.erase(it->second.doc);
                it = documents.erase(it);
            } else {
                ++it;
            }
        }
    }

    std::vector<const StoredDocument*> documents_of(const std::string& source_id) const {
        std::vector<const StoredDocument*> out;
        for (const auto& [id, doc] : documents) {
            if (doc.source_id == source_id) out.push_back(&doc);
        }
        return out;
    }

    // ── Saving to disk ───────────────────────────────────────────────────────
    //
    // data_dir/state.json            id counters + every source
    // data_dir/sources/<id>.json     the documents of one source
    // data_dir/files/<doc id>.<ext>  original uploaded files

    void save_state() const {
        json j;
        j["nextSource"] = next_source;
        j["nextDocument"] = next_document;
        j["sources"] = json::array();
        for (const Source& s : sources) {
            j["sources"].push_back({
                {"id", s.id}, {"name", s.name}, {"kind", to_string(s.kind)}, {"status", to_string(s.status)},
                {"documentCount", s.document_count}, {"createdAt", s.created_at}, {"error", s.error},
                {"warning", s.warning},
                {"url", s.url}, {"maxPages", s.max_pages}, {"vaultName", s.vault_name},
                {"folder", s.folder}, {"syncedAt", s.synced_at},
            });
        }
        write_atomic(options.data_dir / "state.json", j.dump(2));
    }

    void save_documents(const std::string& source_id) const {
        json list = json::array();
        for (const StoredDocument* doc : documents_of(source_id)) {
            list.push_back({
                {"id", doc->id}, {"title", doc->data.title}, {"content", doc->data.content},
                {"plain", doc->data.plain}, {"type", ingest::to_string(doc->data.type)},
                {"pageStarts", doc->data.page_starts}, {"path", doc->path}, {"url", doc->url},
                {"original", doc->original}, {"modified", doc->stamp.modified}, {"size", doc->stamp.size},
            });
        }
        write_atomic(sources_dir / (source_id + ".json"), json{{"documents", list}}.dump());
    }

    void load() {
        const fs::path state_file = options.data_dir / "state.json";
        if (!fs::exists(state_file)) return;

        const json j = json::parse(read_file(state_file));
        next_source = j.value("nextSource", std::uint64_t{1});
        next_document = j.value("nextDocument", std::uint64_t{1});

        bool changed = false;
        for (const json& js : j.at("sources")) {
            Source s;
            s.id = js.at("id");
            s.name = js.value("name", "");
            s.kind = parse_source_kind(js.value("kind", "files")).value_or(SourceKind::files);
            s.status = parse_status(js.value("status", "failed")).value_or(SourceStatus::failed);
            s.document_count = js.value("documentCount", std::size_t{0});
            s.created_at = js.value("createdAt", "");
            s.error = js.value("error", "");
            s.warning = js.value("warning", "");
            s.url = js.value("url", "");
            s.max_pages = js.value("maxPages", 0);
            s.vault_name = js.value("vaultName", "");
            s.folder = js.value("folder", "");
            s.synced_at = js.value("syncedAt", "");

            const fs::path docs_file = sources_dir / (s.id + ".json");
            if (fs::exists(docs_file)) {
                // Keep the parsed JSON in a variable. Writing
                //   for (x : json::parse(...).at("documents"))
                // would loop over a part of a temporary that is already
                // destroyed when the loop starts (a use-after-free that
                // AddressSanitizer caught here).
                const json saved = json::parse(read_file(docs_file));
                for (const json& jd : saved.at("documents")) {
                    StoredDocument doc;
                    doc.id = jd.at("id");
                    doc.source_id = s.id;
                    doc.data.title = jd.value("title", "");
                    doc.data.content = jd.value("content", "");
                    doc.data.plain = jd.value("plain", "");
                    doc.data.type = parse_document_type(jd.value("type", "text")).value_or(ingest::DocumentType::text);
                    doc.data.page_starts = jd.value("pageStarts", std::vector<std::size_t>{});
                    doc.path = jd.value("path", "");
                    doc.url = jd.value("url", "");
                    doc.original = jd.value("original", "");
                    doc.stamp.modified = jd.value("modified", std::int64_t{0});
                    doc.stamp.size = jd.value("size", std::uint64_t{0});
                    if (!s.folder.empty()) {
                        // What the folder looked like when we last read it: the
                        // first sync after the start compares against this and
                        // finds what changed while the server was off.
                        LiveFolder& folder = live[s.id];
                        folder.known[doc.path] = doc.stamp;
                        folder.ids[doc.path] = doc.id;
                    }
                    add_document(std::move(doc));
                }
            }
            if (s.status == SourceStatus::indexing && s.folder.empty()) {
                // The server stopped in the middle of indexing this source.
                // (A live folder simply gets read again: see the constructor.)
                s.status = SourceStatus::failed;
                s.error = "Indexing was interrupted when the server stopped. Use Re-index.";
                changed = true;
            }
            s.document_count = documents_of(s.id).size();
            sources.push_back(std::move(s));
        }
        if (changed) save_state();
    }
};

// ── Background jobs ─────────────────────────────────────────────────────────

/// Background job: read files (outside the lock), then swap them into the
/// index (inside the lock), unless the source changed in the meantime.
void Engine::State::index_files(const std::string& source_id, std::uint64_t generation,
                                const std::vector<PendingFile>& files) {
    State& state = *this;
    std::vector<StoredDocument> ready;
    std::vector<std::string> unreadable;  // file names
    std::string first_error;

    for (const PendingFile& file : files) {
        try {
            const std::string bytes = read_file(state.files_dir / file.original);
            StoredDocument doc;
            doc.id = file.document_id;
            doc.source_id = source_id;
            doc.data = ingest::extract(file.path, bytes);
            doc.body_words = word_count(doc.data.plain);  // here, outside the lock
            doc.path = file.path;
            doc.original = file.original;
            ready.push_back(std::move(doc));
        } catch (const std::exception& e) {
            unreadable.push_back(file.path);
            if (first_error.empty()) first_error = e.what();
        }
    }

    std::unique_lock lock(state.mutex);
    Source* source = state.find_source(source_id);
    if (!source || state.generations[source_id] != generation) {
        return;  // deleted or re-indexed meanwhile: this result is outdated
    }
    state.remove_documents_of(source_id);
    std::size_t searchable = 0;
    std::vector<std::string> scanned;  // file names
    for (StoredDocument& doc : ready) {
        if (looks_scanned(doc.data, doc.body_words)) {
            scanned.push_back(doc.path);
        } else {
            ++searchable;
        }
        state.add_document(std::move(doc));
    }
    source->document_count = ready.size();

    // Say clearly what went wrong instead of a silent "Ready".
    const std::string warning = describe_problems(scanned, unreadable, first_error);

    if (searchable == 0) {
        source->status = SourceStatus::failed;
        source->error = ready.empty() ? "None of the files could be read. " + first_error
                                      : "No text found to search. " + warning;
        source->warning.clear();
    } else {
        source->status = SourceStatus::ready;
        source->error.clear();
        source->warning = warning;
    }
    state.save_documents(source_id);
    state.save_state();
}

/// Background job: crawl a site and add its pages as they arrive.
void Engine::State::crawl_site(const std::string& source_id, std::uint64_t generation, std::stop_token stop) {
    State& state = *this;
    CrawlRequest request;
    {
        std::unique_lock lock(state.mutex);
        Source* source = state.find_source(source_id);
        if (!source || state.generations[source_id] != generation) return;
        state.remove_documents_of(source_id);  // a re-crawl replaces the old pages
        source->document_count = 0;
        request = CrawlRequest{.start_url = source->url, .max_pages = source->max_pages};
    }

    std::string error;
    try {
        state.options.crawl(request, stop, [&](CrawledPage page) {
            std::unique_lock lock(state.mutex);
            Source* source = state.find_source(source_id);
            if (!source || state.generations[source_id] != generation) {
                return false;  // removed or restarted: stop crawling
            }
            StoredDocument doc;
            doc.id = state.new_document_id();
            doc.source_id = source_id;
            doc.data.title = page.title.empty() ? page.url : page.title;
            doc.data.content = text::sanitize_utf8(page.text);
            doc.data.plain = doc.data.content;
            doc.data.type = ingest::DocumentType::web;
            doc.url = page.url;
            state.add_document(std::move(doc));
            ++source->document_count;  // the Sources page sees the count grow
            return true;
        });
    } catch (const std::exception& e) {
        error = e.what();
    }

    std::unique_lock lock(state.mutex);
    Source* source = state.find_source(source_id);
    if (!source || state.generations[source_id] != generation) return;
    if (!error.empty()) {
        source->status = SourceStatus::failed;
        source->error = error;
    } else if (source->document_count == 0) {
        source->status = SourceStatus::failed;
        source->error = "No pages could be crawled from this address.";
    } else {
        source->status = SourceStatus::ready;
        source->error.clear();
    }
    source->warning.clear();  // websites have no warnings (yet)
    state.save_documents(source_id);
    state.save_state();
}

/// Background job: bring a live folder's documents up to date.
///
///   1. look at the folder: file times and sizes only     outside the lock
///   2. compare with the last look: added / modified / removed
///   3. read only the added and modified files             outside the lock
///   4. swap them into the index                           inside the lock
///
/// Editing one note in a vault of 2000 reads one file, not 2000.
/// `full` (first read, Re-index): read every file again.
void Engine::State::sync_folder(const std::string& source_id, std::uint64_t generation, bool full) {
    State& state = *this;
    fs::path root;
    watch::FileFilter filter = watch::FileFilter::notes;
    watch::Snapshot known;
    {
        std::unique_lock lock(state.mutex);
        if (auto it = state.live.find(source_id); it != state.live.end()) {
            it->second.queued = false;  // a change noticed from now on queues the next sync
        }
        Source* source = state.find_source(source_id);
        if (!source || state.generations[source_id] != generation) return;
        root = source->folder;
        filter = source->kind == SourceKind::obsidian ? watch::FileFilter::notes : watch::FileFilter::documents;
        if (!full) known = state.live[source_id].known;
    }

    // 1. Look.
    watch::Snapshot now;
    try {
        now = watch::scan_folder(root, filter);
    } catch (const std::exception&) {
        // Gone (renamed, deleted, a disk unplugged). Keep its documents: they
        // are back in search as soon as the folder is (still being watched).
        std::unique_lock lock(state.mutex);
        Source* source = state.find_source(source_id);
        if (!source || state.generations[source_id] != generation) return;
        const std::string error = "Folder not found: " + root.string() +
                                  ". It is checked every few seconds and comes back when the folder does.";
        if (source->status != SourceStatus::failed || source->error != error) {
            source->status = SourceStatus::failed;
            source->error = error;
            source->warning.clear();
            state.save_state();
        }
        return;
    }

    // 2. Compare. Nothing changed and all is well: done (the common case
    //    when polling every few seconds), without taking the write lock.
    const watch::Changes changes = watch::diff(known, now);
    if (changes.empty() && !full) {
        std::shared_lock lock(state.mutex);
        const Source* source = state.find_source(source_id);
        if (!source || source->status == SourceStatus::ready) return;
        // Otherwise (e.g. the folder was missing and is back) the status is
        // worked out again below.
    }

    // 3. Read what is new or changed.
    struct Read {
        std::string path;
        std::optional<StoredDocument> doc;  // empty = could not be read
        std::string error;
    };
    std::vector<Read> reads;
    for (const auto* list : {&changes.added, &changes.modified}) {
        for (const std::string& path : *list) {
            Read read{.path = path, .doc = std::nullopt, .error = {}};
            try {
                if (now.at(path).size > kMaxFileBytes) throw std::runtime_error("too large, max 100 MB");
                StoredDocument doc;
                doc.source_id = source_id;
                doc.data = ingest::extract(path, read_file(root / path));
                doc.path = path;
                doc.stamp = now.at(path);
                read.doc = std::move(doc);
            } catch (const std::exception& e) {
                read.error = e.what();
            }
            reads.push_back(std::move(read));
        }
    }

    // 4. Swap into the index.
    std::unique_lock lock(state.mutex);
    Source* source = state.find_source(source_id);
    if (!source || state.generations[source_id] != generation) return;
    LiveFolder& folder = state.live[source_id];

    auto forget = [&](const std::string& path) {
        if (auto it = folder.ids.find(path); it != folder.ids.end()) {
            state.remove_document(it->second);
            folder.ids.erase(it);
        }
        folder.unreadable.erase(path);
    };
    for (const std::string& path : changes.removed) forget(path);
    for (Read& read : reads) {
        if (!read.doc) {
            forget(read.path);
            folder.unreadable[read.path] = read.error;
            continue;
        }
        // An edited file keeps its document id, so open links keep working.
        const auto known_id = folder.ids.find(read.path);
        const std::string id = known_id != folder.ids.end() ? known_id->second : state.new_document_id();
        state.remove_document(id);
        read.doc->id = id;
        folder.ids[read.path] = id;
        folder.unreadable.erase(read.path);
        state.add_document(std::move(*read.doc));
    }
    // After a full read "removed" is empty (we compared with nothing): drop
    // what we have but the folder no longer has.
    for (auto it = folder.ids.begin(); it != folder.ids.end();) {
        if (now.contains(it->first)) {
            ++it;
        } else {
            state.remove_document(it->second);
            it = folder.ids.erase(it);
        }
    }
    std::erase_if(folder.unreadable, [&](const auto& entry) { return !now.contains(entry.first); });
    folder.known = std::move(now);

    const Source before = *source;
    state.update_folder_status(*source);
    const bool changed = full || !changes.empty();
    if (changed) {
        source->synced_at = now_iso();
        state.save_documents(source_id);
    }
    if (changed || source->status != before.status || source->error != before.error ||
        source->warning != before.warning) {
        state.save_state();
    }
}

// ── Construction ────────────────────────────────────────────────────────────

Engine::Engine(EngineOptions options) : state_(std::make_unique<State>()) {
    state_->options = std::move(options);
    state_->files_dir = state_->options.data_dir / "files";
    state_->sources_dir = state_->options.data_dir / "sources";
    fs::create_directories(state_->files_dir);
    fs::create_directories(state_->sources_dir);
    state_->load();

    // Live folders: watch them again, and look at each once now, to pick up
    // what changed while the server was off.
    State& state = *state_;
    state_->watcher = std::make_unique<watch::FolderWatcher>(
        state_->options.folders.watcher, [&state](const std::string& source_id) { state.queue_sync(source_id); });
    std::unique_lock lock(state_->mutex);
    for (Source& source : state_->sources) {
        if (source.folder.empty()) continue;
        source.watching = watch::to_string(state_->watcher->watch(source.id, source.folder));
        const bool full = source.status == SourceStatus::indexing;  // its first read was interrupted
        state_->worker.push([&state, id = source.id, generation = state_->generations[source.id], full](
                                std::stop_token) { state.sync_folder(id, generation, full); });
    }
}

Engine::~Engine() = default;  // State's destructor stops the worker first

void Engine::wait_idle() { state_->worker.wait_idle(); }

// ── Sources ─────────────────────────────────────────────────────────────────

std::vector<Source> Engine::list_sources() const {
    std::shared_lock lock(state_->mutex);
    return state_->sources;
}

Source Engine::add_upload(const std::string& name, SourceKind kind, const std::string& vault_name,
                          std::vector<UploadedFile> files) {
    if (kind == SourceKind::website) {
        throw EngineError(400, "Use the website form to add a website.");
    }
    for (const UploadedFile& file : files) {
        if (file.bytes.size() > kMaxFileBytes) {
            throw EngineError(413, "File too large (max 100 MB): " + file.path);
        }
    }

    // Keep only what this kind of source can read.
    const std::string folder = files.empty() ? "" : root_folder(files.front().path);
    std::vector<UploadedFile> accepted;
    for (UploadedFile& file : files) {
        std::ranges::replace(file.path, '\\', '/');
        const auto type = ingest::type_from_path(file.path);
        if (kind == SourceKind::obsidian) {
            if (type != ingest::DocumentType::markdown || has_hidden_obsidian_folder(file.path)) continue;
            // Paths inside the vault, without the vault's own folder.
            if (!folder.empty() && file.path.starts_with(folder + "/")) {
                file.path = file.path.substr(folder.size() + 1);
            }
        } else if (!type) {
            continue;
        }
        accepted.push_back(std::move(file));
    }
    if (accepted.empty()) {
        throw EngineError(400, kind == SourceKind::obsidian ? "No Markdown notes found in that folder."
                                                            : "No supported files (PDF, TXT, MD).");
    }

    Source source;
    std::vector<PendingFile> pending;
    std::uint64_t generation = 0;
    {
        std::unique_lock lock(state_->mutex);
        source.id = "s" + std::to_string(state_->next_source++);
        source.name = trim(name);
        if (source.name.empty()) source.name = folder.empty() ? "Uploaded files" : folder;
        source.kind = kind;
        source.status = SourceStatus::indexing;
        source.created_at = now_iso();
        if (kind == SourceKind::obsidian) {
            source.vault_name = trim(vault_name);
            if (source.vault_name.empty()) source.vault_name = folder.empty() ? source.name : folder;
        }
        for (const UploadedFile& file : accepted) {
            const std::string id = state_->new_document_id();
            pending.push_back({.document_id = id, .path = file.path, .original = id + lowercase_extension(file.path)});
        }
        state_->sources.insert(state_->sources.begin(), source);
        generation = state_->generations[source.id];
        state_->save_state();
    }

    // Keep the originals: needed to re-index, and to open PDFs later.
    for (std::size_t i = 0; i < accepted.size(); ++i) {
        write_atomic(state_->files_dir / pending[i].original, accepted[i].bytes);
    }

    State& state = *state_;
    state_->worker.push([&state, id = source.id, generation, pending](std::stop_token) {
        state.index_files(id, generation, pending);
    });
    return source;
}

namespace {

/// Is `path` `root` itself or inside it? (Compares whole folder names:
/// /home/rahim is not inside /home/ra.)
bool inside(const fs::path& root, const fs::path& path) {
    const auto [root_end, path_end] = std::mismatch(root.begin(), root.end(), path.begin(), path.end());
    return root_end == root.end();
}

}  // namespace

Source Engine::add_folder(const std::string& name, SourceKind kind, const std::string& path) {
    const FolderOptions& options = state_->options.folders;
    if (kind == SourceKind::website) {
        throw EngineError(400, "Use the website form to add a website.");
    }
    if (!options.enabled) {
        throw EngineError(403,
                          "Live folders are turned off on this server: it can be reached from other computers, and "
                          "it must not read just any folder of its machine. Start it with --allow-folder PATH to "
                          "allow a folder, or upload the files instead.");
    }
    const std::string typed = watch::normalize_folder_input(path);
    if (typed.empty()) throw EngineError(400, "Enter the folder's path.");
    if (!fs::path(typed).is_absolute()) {
        throw EngineError(400, "Use the folder's full path, e.g. /home/you/Notes or C:\\Users\\you\\Notes.");
    }
    std::error_code error;
    const fs::path folder = fs::canonical(typed, error);  // resolves "..", symlinks
    if (error || !fs::is_directory(folder, error)) {
        throw EngineError(400, "Folder not found on the server's computer: " + typed);
    }
    if (!options.allowed_roots.empty() && std::ranges::none_of(options.allowed_roots, [&](const fs::path& root) {
            std::error_code ignored;
            return inside(fs::weakly_canonical(root, ignored), folder);
        })) {
        throw EngineError(403, "This server may only read folders inside: " + [&] {
            std::string list;
            for (const fs::path& root : options.allowed_roots) list += (list.empty() ? "" : ", ") + root.string();
            return list;
        }());
    }

    Source source;
    std::uint64_t generation = 0;
    {
        std::unique_lock lock(state_->mutex);
        for (const Source& existing : state_->sources) {
            if (existing.folder == folder.string()) {
                throw EngineError(409, "This folder is already a source: " + existing.name + ".");
            }
        }
        const std::string folder_name = folder.filename().string();
        source.id = "s" + std::to_string(state_->next_source++);
        source.name = trim(name);
        if (source.name.empty()) source.name = folder_name.empty() ? folder.string() : folder_name;
        source.kind = kind;
        source.status = SourceStatus::indexing;
        source.created_at = now_iso();
        source.folder = folder.string();
        if (kind == SourceKind::obsidian) source.vault_name = folder_name.empty() ? source.name : folder_name;
        source.watching = watch::to_string(state_->watcher->watch(source.id, folder));
        state_->live[source.id] = State::LiveFolder{};
        state_->sources.insert(state_->sources.begin(), source);
        generation = state_->generations[source.id];
        state_->save_state();
    }

    State& state = *state_;
    state_->worker.push([&state, id = source.id, generation](std::stop_token) {
        state.sync_folder(id, generation, true);
    });
    return source;
}

const FolderOptions& Engine::folder_options() const { return state_->options.folders; }

Source Engine::add_website(const std::string& name, const std::string& url, int max_pages) {
    if (!state_->options.crawl) {
        throw EngineError(501, "Website crawling is not available on this server.");
    }
    const std::string clean_url = trim(url);
    if (!looks_like_http_url(clean_url)) {
        throw EngineError(400, "Only http:// and https:// addresses can be crawled.");
    }
    if (max_pages < 1 || max_pages > kMaxPagesLimit) {
        throw EngineError(400, std::format("Max pages must be between 1 and {}.", kMaxPagesLimit));
    }

    Source source;
    std::uint64_t generation = 0;
    {
        std::unique_lock lock(state_->mutex);
        source.id = "s" + std::to_string(state_->next_source++);
        source.name = trim(name);
        if (source.name.empty()) {
            const auto host_start = clean_url.find("//") + 2;
            source.name = clean_url.substr(host_start, clean_url.find('/', host_start) - host_start);
        }
        source.kind = SourceKind::website;
        source.status = SourceStatus::indexing;
        source.created_at = now_iso();
        source.url = clean_url;
        source.max_pages = max_pages;
        state_->sources.insert(state_->sources.begin(), source);
        generation = state_->generations[source.id];
        state_->save_state();
    }

    State& state = *state_;
    state_->worker.push([&state, id = source.id, generation](std::stop_token stop) {
        state.crawl_site(id, generation, stop);
    });
    return source;
}

Source Engine::reindex(const std::string& source_id) {
    std::unique_lock lock(state_->mutex);
    Source* source = state_->find_source(source_id);
    if (!source) throw EngineError(404, "Source not found");
    if (source->kind == SourceKind::website && !state_->options.crawl) {
        throw EngineError(501, "Website crawling is not available on this server.");
    }

    const std::uint64_t generation = ++state_->generations[source_id];
    source->status = SourceStatus::indexing;
    source->error.clear();
    state_->save_state();

    State& state = *state_;
    if (!source->folder.empty()) {
        // Watch it afresh too: a folder that was missing (and so polled) may
        // be watchable with inotify again.
        source->watching = watch::to_string(state_->watcher->watch(source_id, source->folder));
        state_->worker.push([&state, id = source_id, generation](std::stop_token) {
            state.sync_folder(id, generation, true);
        });
    } else if (source->kind == SourceKind::website) {
        state_->worker.push([&state, id = source_id, generation](std::stop_token stop) {
            state.crawl_site(id, generation, stop);
        });
    } else {
        std::vector<PendingFile> pending;
        for (const StoredDocument* doc : state_->documents_of(source_id)) {
            pending.push_back({.document_id = doc->id, .path = doc->path, .original = doc->original});
        }
        // Originals of files that failed last time are still on disk under
        // their document ids, but we no longer know their paths; they stay
        // failed. Every readable file keeps its id, so links keep working.
        state_->worker.push([&state, id = source_id, generation, pending](std::stop_token) {
            state.index_files(id, generation, pending);
        });
    }
    return *source;
}

void Engine::remove(const std::string& source_id) {
    std::vector<fs::path> originals;
    {
        std::unique_lock lock(state_->mutex);
        if (!state_->find_source(source_id)) throw EngineError(404, "Source not found");
        for (const StoredDocument* doc : state_->documents_of(source_id)) {
            if (!doc->original.empty()) originals.push_back(state_->files_dir / doc->original);
        }
        state_->remove_documents_of(source_id);
        state_->watcher->unwatch(source_id);  // nothing to stop for uploads and websites
        state_->live.erase(source_id);
        std::erase_if(state_->sources, [&](const Source& s) { return s.id == source_id; });
        ++state_->generations[source_id];  // a running job for it will discard its result
        state_->save_state();
    }
    std::error_code ignored;
    fs::remove(state_->sources_dir / (source_id + ".json"), ignored);
    for (const fs::path& path : originals) fs::remove(path, ignored);
}

// ── Reading ─────────────────────────────────────────────────────────────────

namespace {

/// A query turned into what the ranker and the highlighter need.
struct ExpandedQuery {
    std::vector<ranking::QueryTerm> terms;          ///< what to score
    Marks highlight;                                ///< what to mark in results
    std::vector<std::vector<std::string>> phrases;  ///< folded words of each "quoted phrase"
    std::optional<std::string> did_you_mean;
};

/// Same documents and same number of occurrences in each?
bool same_occurrences(const std::vector<index::Posting>& a, const std::vector<index::Posting>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i].doc != b[i].doc || a[i].positions.size() != b[i].positions.size()) return false;
    }
    return true;
}

/// Reads a query: quoted phrases (see split_query), other forms of a word
/// (stems) and typo tolerance.
///
/// Every word, quoted or not, is scored with BM25. On top of that:
///   - a word outside quotes is also looked up by its stem, so other forms
///     are found ("indexing" finds "indexes"), with a lower weight
///     (kStemWeight), so the exact form still ranks first;
///   - a word outside quotes that is in no form in the index is replaced by the
///     closest known words within a few edits (see max_typos_for_length),
///     with a lower weight: 1 edit = 0.5, 2 = 0.33, so exact matches win;
///     nothing close: the word is left out;
///   - a phrase is "exactly this": its words are not guessed, and a result
///     must contain them next to each other (checked by the caller).
/// If any word has a close known word instead, "Did you mean" is the query
/// with each such word replaced by its best candidate, spelled as in the
/// documents, phrases kept in quotes.
ExpandedQuery expand_query(std::string_view q, const index::InvertedIndex& index,
                           const fuzzy::Vocabulary* vocabulary) {
    constexpr std::size_t kCandidatesPerWord = 3;
    // Other forms count, but less than the form that was typed.
    constexpr double kStemWeight = 0.7;

    ExpandedQuery out;
    std::vector<std::string> corrected_parts;
    bool changed = false;
    std::unordered_set<std::string> scored;        // a repeated word is scored once
    std::unordered_set<std::string> scored_stems;  // ...and so is a stem

    auto closest = [&](std::string_view term) {
        const std::size_t letters = text::to_code_points(term).size();
        return vocabulary ? vocabulary->within(term, fuzzy::max_typos_for_length(letters), kCandidatesPerWord)
                          : std::vector<fuzzy::Vocabulary::Entry>{};
    };
    auto shown = [&](const std::string& term) {
        const std::string_view form = index.display_form(term);
        return form.empty() ? term : std::string(form);
    };

    for (const QueryPart& part : split_query(q)) {
        std::vector<std::string> corrected;
        std::vector<std::string> phrase;

        for (const text::Token& token : text::tokenize(part.text)) {
            const std::string_view surface = std::string_view(part.text).substr(token.start, token.length);
            const std::string typed = text::lowercase(surface);
            const bool known = !index.postings(token.term).empty();
            if (part.phrase) phrase.push_back(token.term);

            if (known && scored.insert(token.term).second) {
                out.terms.push_back({.term = token.term, .weight = 1.0, .label = {}, .stem = false, .stems = {}});
                out.highlight.terms.insert(token.term);
            }
            // Other forms, by stem (not inside quotes: a phrase is "exactly this").
            // A word may have several possible stems (Azerbaijani "nəfəsi":
            // nəfəs or nəfə); together they are ONE term, so it counts once.
            bool has_forms = false;
            if (!part.phrase) {
                std::vector<std::string> stems;
                for (std::string& stem : text::query_stems(surface, token.term)) {
                    if (!index.stem_postings(stem).empty()) stems.push_back(std::move(stem));
                }
                has_forms = !stems.empty();
                std::string key;  // to score each set of stems once
                for (const std::string& stem : stems) key += stem + ' ';
                const auto forms = index.stem_postings(stems);
                // If every occurrence of the stems IS this exact word, they
                // find nothing new: skip them (no double counting).
                if (has_forms && scored_stems.insert(key).second &&
                    !(known && same_occurrences(forms, index.postings(token.term)))) {
                    out.highlight.stems.insert(stems.begin(), stems.end());
                    out.terms.push_back({.term = stems.front(),
                                         .weight = kStemWeight,
                                         .label = typed + " (any form)",
                                         .stem = true,
                                         .stems = std::move(stems)});
                }
            }
            if (known || has_forms) {
                // Found as typed or in another form: not a typo.
                corrected.push_back(typed);
                continue;
            }

            const auto candidates = closest(token.term);
            if (candidates.empty()) {
                corrected.push_back(typed);
                continue;
            }
            // Inside quotes: only suggest the correction, don't search for it.
            if (!part.phrase && scored.insert(token.term).second) {
                for (const auto& candidate : candidates) {
                    out.terms.push_back({
                        .term = candidate.term,
                        .weight = 1.0 / (1.0 + static_cast<double>(candidate.distance)),
                        .label = std::format("{} (for {})", shown(candidate.term), typed),
                        .stem = false,
                        .stems = {},
                    });
                    out.highlight.terms.insert(candidate.term);
                }
            }
            corrected.push_back(shown(candidates.front().term));
            changed = true;
        }

        if (corrected.empty()) continue;  // only punctuation
        std::string joined;
        for (const std::string& word : corrected) {
            if (!joined.empty()) joined += ' ';
            joined += word;
        }
        corrected_parts.push_back(part.phrase ? '"' + joined + '"' : joined);
        if (!phrase.empty()) out.phrases.push_back(std::move(phrase));
    }

    if (changed) {
        std::string joined;
        for (const std::string& part : corrected_parts) {
            if (!joined.empty()) joined += ' ';
            joined += part;
        }
        out.did_you_mean = joined;
    }
    return out;
}

/// Documents that contain every phrase of the query, ascending.
/// Without phrases: nothing to check (std::nullopt = "all allowed").
std::optional<std::vector<index::DocId>> phrase_matches(const ExpandedQuery& query,
                                                        const index::InvertedIndex& index) {
    if (query.phrases.empty()) return std::nullopt;
    std::vector<index::DocId> allowed;
    for (std::size_t i = 0; i < query.phrases.size(); ++i) {
        std::vector<index::DocId> docs = index.match_phrase(query.phrases[i]);
        if (i == 0) {
            allowed = std::move(docs);
        } else {
            std::vector<index::DocId> both;
            std::ranges::set_intersection(allowed, docs, std::back_inserter(both));
            allowed = std::move(both);
        }
    }
    return allowed;
}

/// The result snippet: around the first phrase if the query has one and the
/// text contains it, else around the first matching word.
Snippet snippet_for(std::string_view text, const ExpandedQuery& query) {
    std::optional<std::size_t> first;
    for (const auto& phrase : query.phrases) {
        const auto at = find_phrase(text, phrase);
        if (at && (!first || *at < *first)) first = at;
    }
    return first ? make_snippet_at(text, query.highlight, *first) : make_snippet(text, query.highlight);
}

SourceRef ref_of(const Source& s) {
    return SourceRef{.id = s.id, .name = s.name, .kind = s.kind, .vault_name = s.vault_name};
}

Location location_of(const StoredDocument& doc, std::size_t match_offset) {
    Location location;
    location.type = std::string(ingest::to_string(doc.data.type));
    location.path = doc.path;
    location.url = doc.url;
    if (doc.data.type == ingest::DocumentType::pdf) {
        location.page = doc.data.page_at(match_offset);
    }
    return location;
}

}  // namespace

SearchResponse Engine::search(const SearchRequest& request) const {
    const auto started = std::chrono::steady_clock::now();

    SearchResponse response;
    response.page = std::max<std::size_t>(1, request.page);
    response.page_size = std::clamp<std::size_t>(request.page_size, 1, 50);

    std::shared_lock lock(state_->mutex);

    const auto vocabulary = state_->current_vocabulary();
    const ExpandedQuery query = expand_query(request.q, state_->index, vocabulary.get());
    response.did_you_mean = query.did_you_mean;

    if (!query.terms.empty()) {
        const ranking::Bm25Ranker ranker(state_->index, state_->options.bm25);
        const auto scored = ranker.rank_terms(query.terms);
        const Marks& highlight_terms = query.highlight;
        const auto allowed = phrase_matches(query, state_->index);  // quoted phrases

        // Only documents of ready sources (and of the chosen source, if any).
        std::unordered_map<std::string, const Source*> sources;
        for (const Source& s : state_->sources) sources[s.id] = &s;

        std::vector<std::pair<const ranking::ScoredDocument*, const StoredDocument*>> matches;
        for (const auto& result : scored) {
            if (allowed && !std::ranges::binary_search(*allowed, result.doc)) continue;
            const auto& doc = state_->documents.at(state_->document_by_doc.at(result.doc));
            const auto source = sources.find(doc.source_id);
            if (source == sources.end() || source->second->status != SourceStatus::ready) continue;
            if (!request.source.empty() && doc.source_id != request.source) continue;
            matches.emplace_back(&result, &doc);
        }

        response.total = matches.size();
        const std::size_t first = (response.page - 1) * response.page_size;
        for (std::size_t i = first; i < matches.size() && i < first + response.page_size; ++i) {
            const auto& [scored_doc, doc] = matches[i];

            SearchResult result;
            result.id = doc->id;
            result.title = doc->data.title;
            result.score = scored_doc->score;
            result.source = ref_of(*sources.at(doc->source_id));

            const Snippet snippet = snippet_for(doc->data.plain, query);
            result.snippet = snippet.text;
            result.location = location_of(*doc, snippet.match_offset);
            for (const Range& r : find_highlights(result.title, highlight_terms)) {
                result.highlights.push_back({.field = "title", .range = r});
            }
            for (const Range& r : snippet.highlights) {
                result.highlights.push_back({.field = "snippet", .range = r});
            }

            if (request.explain) {
                for (const auto& part : scored_doc->contributions) {
                    std::string detail = std::format("tf={}, idf={:.2f}", part.tf, part.idf);
                    if (part.in_title) detail += std::format(", boost={:.1f}", state_->options.bm25.title_boost);
                    if (part.weight < 1.0) detail += std::format(", weight={:.2f}", part.weight);
                    const std::string label = part.in_title ? std::format("BM25: '{}' in title", part.label)
                                                            : std::format("BM25: '{}'", part.label);
                    result.explanation.push_back({.label = label, .value = part.value, .detail = detail});
                }
            }
            response.results.push_back(std::move(result));
        }
    }

    response.took_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
    return response;
}

DocumentView Engine::document(const std::string& id, std::string_view q) const {
    std::shared_lock lock(state_->mutex);
    const auto it = state_->documents.find(id);
    if (it == state_->documents.end()) throw EngineError(404, "Document not found");
    const StoredDocument& doc = it->second;
    const Source* source = state_->find_source(doc.source_id);
    if (!source) throw EngineError(404, "Document not found");

    const auto vocabulary = state_->current_vocabulary();
    const ExpandedQuery query = expand_query(q, state_->index, vocabulary.get());
    const Marks& terms = query.highlight;

    DocumentView view;
    view.id = doc.id;
    view.title = doc.data.title;
    view.source = ref_of(*source);
    view.location = location_of(doc, snippet_for(doc.data.plain, query).match_offset);
    view.content = doc.data.content;
    view.highlights = find_highlights(doc.data.content, terms);
    view.has_file = doc.data.type == ingest::DocumentType::pdf && (!doc.original.empty() || !source->folder.empty());
    return view;
}

std::vector<std::string> Engine::suggest(std::string_view prefix, std::size_t limit) const {
    limit = std::clamp<std::size_t>(limit, 1, 10);

    // Only the last word is completed, and only while it is being typed:
    // "binary se" completes "se"; "binary " (ending in a space) does not.
    const auto tokens = text::tokenize(prefix);
    if (tokens.empty() || tokens.back().end() != prefix.size()) return {};
    const text::Token& last = tokens.back();
    const std::string before = text::lowercase(prefix.substr(0, last.start));

    std::shared_lock lock(state_->mutex);
    const auto vocabulary = state_->current_vocabulary();

    std::vector<std::string> suggestions;
    std::unordered_set<std::string> seen;
    for (const auto& entry : vocabulary->complete(last.term, limit)) {
        const std::string_view shown = state_->index.display_form(entry.term);
        std::string suggestion = before + std::string(shown.empty() ? std::string_view(entry.term) : shown);
        if (seen.insert(suggestion).second) suggestions.push_back(std::move(suggestion));
    }
    return suggestions;
}

StoredFile Engine::document_file(const std::string& id) const {
    std::shared_lock lock(state_->mutex);
    const auto it = state_->documents.find(id);
    if (it == state_->documents.end()) throw EngineError(404, "File not found");
    const StoredDocument& doc = it->second;
    const Source* source = state_->find_source(doc.source_id);
    // Live folders: the file in its folder. Uploads: our copy in files/.
    fs::path file;
    if (source && !source->folder.empty()) {
        file = fs::path(source->folder) / doc.path;
    } else if (!doc.original.empty()) {
        file = state_->files_dir / doc.original;
    } else {
        throw EngineError(404, "File not found");
    }
    const char* type = doc.data.type == ingest::DocumentType::pdf        ? "application/pdf"
                       : doc.data.type == ingest::DocumentType::markdown ? "text/markdown; charset=utf-8"
                                                                         : "text/plain; charset=utf-8";
    const auto slash = doc.path.find_last_of('/');
    return StoredFile{.path = file.string(),
                      .content_type = type,
                      .filename = slash == std::string::npos ? doc.path : doc.path.substr(slash + 1)};
}

}  // namespace search::engine
