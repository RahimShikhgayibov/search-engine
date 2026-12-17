#pragma once

// The engine's view of the API contract (docs/api-contract.md). The HTTP
// layer only turns these structs into JSON and back; all decisions are made
// in the engine.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace search::engine {

// ── Errors ──────────────────────────────────────────────────────────────────

/// An error the user caused or can fix, with the HTTP status to answer with
/// (400 bad input, 404 unknown id, 413 too large, 501 not available).
class EngineError : public std::runtime_error {
public:
    EngineError(int status, const std::string& message) : std::runtime_error(message), status_(status) {}
    [[nodiscard]] int status() const { return status_; }

private:
    int status_;
};

// ── Sources ─────────────────────────────────────────────────────────────────

enum class SourceKind { files, obsidian, website };
enum class SourceStatus { indexing, ready, failed };

[[nodiscard]] const char* to_string(SourceKind kind);
[[nodiscard]] const char* to_string(SourceStatus status);
[[nodiscard]] std::optional<SourceKind> parse_source_kind(std::string_view text);

struct Source {
    std::string id;
    std::string name;
    SourceKind kind = SourceKind::files;
    SourceStatus status = SourceStatus::indexing;
    std::size_t document_count = 0;
    std::string created_at;  ///< ISO 8601, UTC
    std::string error;       ///< only when failed
    /// Ready, but something is worth knowing: files that could not be read,
    /// or PDFs with no text (scanned pages). Empty = nothing to report.
    std::string warning;
    std::string url;         ///< website only
    int max_pages = 0;       ///< website only
    std::string vault_name;  ///< obsidian only

    // Live folders only (add_folder): read straight from a folder on the
    // server's computer and kept up to date while it changes.
    std::string folder;     ///< the folder (absolute path); empty = not a live folder
    std::string watching;   ///< how changes are noticed: "inotify" (instantly) or "poll"
    std::string synced_at;  ///< last time a change was picked up (ISO 8601, UTC)
};

/// The fields of a source repeated on every result.
struct SourceRef {
    std::string id;
    std::string name;
    SourceKind kind = SourceKind::files;
    std::string vault_name;
};

/// One file of an upload. `path` keeps folders for vaults ("Study/SQL/Joins.md").
struct UploadedFile {
    std::string path;
    std::string bytes;
};

// ── Documents ───────────────────────────────────────────────────────────────

/// Where a document lives (contract: `location`).
struct Location {
    std::string type;  ///< "pdf" | "text" | "markdown" | "web"
    std::string path;  ///< files / vault notes
    std::string url;   ///< web pages
    std::size_t page = 0;  ///< PDFs: page of the best match (1-based); 0 = none
};

/// A [start, end) range in UTF-16 units (what JavaScript counts).
struct Range {
    std::size_t start = 0;
    std::size_t end = 0;
    bool operator==(const Range&) const = default;
};

struct DocumentView {
    std::string id;
    std::string title;
    SourceRef source;
    Location location;
    std::string content;
    std::vector<Range> highlights;
    bool has_file = false;  ///< an original file can be downloaded (PDFs)
};

/// An original uploaded file on disk.
struct StoredFile {
    std::string path;          ///< absolute path on disk
    std::string content_type;  ///< e.g. "application/pdf"
    std::string filename;      ///< the name it was uploaded with, e.g. "lecture.pdf"
};

// ── Search ──────────────────────────────────────────────────────────────────

struct SearchRequest {
    std::string q;
    std::size_t page = 1;
    std::size_t page_size = 10;
    bool explain = false;
    std::string source;  ///< empty = all sources
};

struct HighlightRange {
    std::string field;  ///< "title" | "snippet"
    Range range;
};

struct ScoreFactor {
    std::string label;
    double value = 0.0;
    std::string detail;
};

struct SearchResult {
    std::string id;
    std::string title;
    std::string snippet;
    double score = 0.0;
    std::vector<HighlightRange> highlights;
    SourceRef source;
    Location location;
    std::vector<ScoreFactor> explanation;  ///< only filled with explain = true
};

struct SearchResponse {
    std::vector<SearchResult> results;
    std::size_t total = 0;
    std::size_t page = 1;
    std::size_t page_size = 10;
    std::int64_t took_ms = 0;
    std::optional<std::string> did_you_mean;
};

}  // namespace search::engine
