#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace search::ingest {

/// The kinds of documents the engine understands (same names as the API's
/// `location.type`).
enum class DocumentType { pdf, text, markdown, web };

[[nodiscard]] std::string_view to_string(DocumentType type);

/// What we get out of a file (or a web page) before indexing.
///
/// Two texts are kept on purpose:
///   content  what the document viewer shows. Markdown stays Markdown.
///   plain    what is indexed and cut into snippets. Markdown syntax
///            (#, **, [[links]], front matter) is removed, so it never
///            matches a search or shows up in a result.
/// For TXT, PDF and web pages the two are the same text.
struct ExtractedDocument {
    std::string title;
    std::string content;
    std::string plain;
    DocumentType type = DocumentType::text;

    /// PDF only: where each page starts in `plain` (byte offsets, ascending,
    /// first is 0). Used to tell the user on which page a match is.
    std::vector<std::size_t> page_starts;

    /// 1-based page number that contains byte `offset` of `plain`
    /// (1 for documents without pages).
    [[nodiscard]] std::size_t page_at(std::size_t offset) const;
};

/// "SQL/Lateral join.md" -> "Lateral join"   ("notes.txt" -> "notes")
[[nodiscard]] std::string title_from_path(std::string_view path);

/// The document type for a file name, by extension (case-insensitive):
/// .pdf, .txt, .md. Anything else: nullopt (the file is skipped).
[[nodiscard]] std::optional<DocumentType> type_from_path(std::string_view path);

/// Markdown -> plain text: drops front matter, heading marks, emphasis,
/// code fences, list and quote markers, embeds; keeps link and wiki-link
/// text ([[Note|label]] -> "label", [text](url) -> "text").
[[nodiscard]] std::string strip_markdown(std::string_view markdown);

/// Reads one uploaded file. `path` is its name inside its source
/// ("SQL/Joins.md"), `bytes` its raw content.
/// Throws std::invalid_argument for unsupported types and std::runtime_error
/// for files that can't be read (broken or password-protected PDFs).
[[nodiscard]] ExtractedDocument extract(std::string_view path, std::string_view bytes);

/// The individual readers, used by extract().
[[nodiscard]] ExtractedDocument extract_text(std::string_view path, std::string_view bytes);
[[nodiscard]] ExtractedDocument extract_markdown(std::string_view path, std::string_view bytes);
[[nodiscard]] ExtractedDocument extract_pdf(std::string_view path, std::string_view bytes);

}  // namespace search::ingest
