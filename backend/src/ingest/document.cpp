#include "search/ingest/document.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>

#include "search/text/unicode.hpp"

namespace search::ingest {

std::string_view to_string(DocumentType type) {
    switch (type) {
        case DocumentType::pdf:
            return "pdf";
        case DocumentType::text:
            return "text";
        case DocumentType::markdown:
            return "markdown";
        case DocumentType::web:
            return "web";
    }
    return "text";
}

std::size_t ExtractedDocument::page_at(std::size_t offset) const {
    if (page_starts.empty()) {
        return 1;
    }
    // The last page that starts at or before `offset`.
    // upper_bound finds the first start AFTER offset; the page before it.
    const auto after = std::upper_bound(page_starts.begin(), page_starts.end(), offset);
    return static_cast<std::size_t>(std::max<std::ptrdiff_t>(1, after - page_starts.begin()));
}

std::string title_from_path(std::string_view path) {
    const std::size_t slash = path.find_last_of("/\\");
    std::string_view name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    const std::size_t dot = name.find_last_of('.');
    if (dot != std::string_view::npos && dot > 0) {
        name = name.substr(0, dot);
    }
    return std::string(name);
}

std::optional<DocumentType> type_from_path(std::string_view path) {
    const std::size_t dot = path.find_last_of('.');
    if (dot == std::string_view::npos) {
        return std::nullopt;
    }
    std::string extension(path.substr(dot + 1));
    std::ranges::transform(extension, extension.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (extension == "pdf") return DocumentType::pdf;
    if (extension == "txt") return DocumentType::text;
    if (extension == "md") return DocumentType::markdown;
    return std::nullopt;
}

ExtractedDocument extract_text(std::string_view path, std::string_view bytes) {
    ExtractedDocument doc;
    doc.title = title_from_path(path);
    doc.content = text::sanitize_utf8(bytes);
    doc.plain = doc.content;
    doc.type = DocumentType::text;
    return doc;
}

ExtractedDocument extract(std::string_view path, std::string_view bytes) {
    const auto type = type_from_path(path);
    if (!type) {
        throw std::invalid_argument("unsupported file type: " + std::string(path));
    }
    switch (*type) {
        case DocumentType::pdf:
            return extract_pdf(path, bytes);
        case DocumentType::markdown:
            return extract_markdown(path, bytes);
        case DocumentType::text:
        case DocumentType::web:
            break;
    }
    return extract_text(path, bytes);
}

}  // namespace search::ingest
