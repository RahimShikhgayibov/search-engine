// PDF files, read with Poppler (the library behind most Linux PDF viewers).
//
// Reading PDFs is not what this project is about, so a library is fine
// here. What we add: one text with page boundaries, so a search result can
// say "page 4" and the viewer can open the PDF at that page.

#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

#include <poppler/cpp/poppler-document.h>
#include <poppler/cpp/poppler-page.h>

#include "search/ingest/document.hpp"
#include "search/text/unicode.hpp"

namespace search::ingest {

ExtractedDocument extract_pdf(std::string_view path, std::string_view bytes) {
    if (bytes.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw std::runtime_error("PDF is too large");
    }

    // Poppler returns raw pointers it expects us to delete; unique_ptr does
    // that automatically (RAII), even if something below throws.
    const std::unique_ptr<poppler::document> pdf(
        poppler::document::load_from_raw_data(bytes.data(), static_cast<int>(bytes.size())));
    if (!pdf) {
        throw std::runtime_error("not a readable PDF: " + std::string(path));
    }
    if (pdf->is_locked()) {
        throw std::runtime_error("PDF is password-protected: " + std::string(path));
    }

    ExtractedDocument doc;
    doc.type = DocumentType::pdf;
    doc.title = title_from_path(path);

    for (int i = 0; i < pdf->pages(); ++i) {
        const std::unique_ptr<poppler::page> page(pdf->create_page(i));
        if (i > 0) {
            doc.plain += "\n\n";  // a blank line between pages
        }
        doc.page_starts.push_back(doc.plain.size());
        if (page) {
            const poppler::byte_array utf8 = page->text().to_utf8();
            doc.plain += text::sanitize_utf8(std::string_view(utf8.data(), utf8.size()));
        }
    }

    doc.content = doc.plain;  // the viewer shows the extracted text
    return doc;
}

}  // namespace search::ingest
