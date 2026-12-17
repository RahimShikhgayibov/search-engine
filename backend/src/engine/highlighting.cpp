#include "search/engine/highlighting.hpp"

#include <algorithm>

#include "search/text/tokenizer.hpp"
#include "search/text/unicode.hpp"

namespace search::engine {

namespace {

constexpr std::size_t kContextBefore = 60;  // bytes of text shown before the first match

bool is_space(char c) { return c == ' ' || c == '\n' || c == '\t'; }

/// Line breaks and runs of spaces -> one space, so a snippet is one line.
std::string collapse_whitespace(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    bool pending_space = false;
    for (char c : text) {
        if (is_space(c)) {
            pending_space = !out.empty();
            continue;
        }
        if (pending_space) {
            out += ' ';
            pending_space = false;
        }
        out += c;
    }
    return out;
}

}  // namespace

std::vector<Range> find_highlights(std::string_view text, const TermSet& terms) {
    std::vector<Range> ranges;
    if (terms.empty()) {
        return ranges;
    }
    // Byte offsets -> UTF-16 offsets. Walking forward and counting only the
    // new part each time keeps this linear instead of quadratic.
    std::size_t byte_cursor = 0;
    std::size_t utf16_cursor = 0;
    for (const text::Token& token : text::tokenize(text)) {
        if (!terms.contains(token.term)) {
            continue;
        }
        utf16_cursor += text::utf16_length(text.substr(byte_cursor, token.start - byte_cursor));
        byte_cursor = token.start;
        const std::size_t length = text::utf16_length(text.substr(token.start, token.length));
        ranges.push_back(Range{.start = utf16_cursor, .end = utf16_cursor + length});
    }
    return ranges;
}

Snippet make_snippet(std::string_view text, const TermSet& terms, std::size_t max_bytes) {
    Snippet snippet;

    // 1. Where is the first match?
    std::size_t first = 0;
    bool found = false;
    for (const text::Token& token : text::tokenize(text)) {
        if (terms.contains(token.term)) {
            first = token.start;
            found = true;
            break;
        }
    }
    snippet.match_offset = found ? first : 0;

    // 2. Window: a little context before the match, then up to max_bytes.
    std::size_t start = first > kContextBefore ? first - kContextBefore : 0;
    start = text::align_to_char_start(text, start);
    if (start > 0) {
        // Start at the next word, not in the middle of one.
        const std::size_t space = text.find_first_of(" \n\t", start);
        start = (space != std::string_view::npos && space < first) ? space + 1 : start;
    }
    std::size_t end = std::min(text.size(), start + max_bytes);
    end = text::align_to_char_start(text, end);
    if (end < text.size()) {
        // End after a whole word.
        const std::size_t space = text.find_last_of(" \n\t", end);
        if (space != std::string_view::npos && space > start) {
            end = space;
        }
    }

    // 3. One clean line, with "…" where text was cut off.
    std::string body = collapse_whitespace(text.substr(start, end - start));
    snippet.text = (start > 0 ? "…" : "") + body + (end < text.size() ? "…" : "");

    // 4. Highlights are found in the final snippet itself, so they always
    //    line up with what the user sees.
    snippet.highlights = find_highlights(snippet.text, terms);
    return snippet;
}

}  // namespace search::engine
