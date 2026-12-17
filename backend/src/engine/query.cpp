#include "search/engine/query.hpp"

#include <array>

namespace search::engine {

namespace {

/// The quote characters, as UTF-8 bytes: " “ ” « »
constexpr std::array<std::string_view, 5> kQuotes = {"\"", "\xE2\x80\x9C", "\xE2\x80\x9D", "\xC2\xAB", "\xC2\xBB"};

/// Length in bytes of the quote character starting at byte `i`, or 0.
std::size_t quote_at(std::string_view query, std::size_t i) {
    for (std::string_view quote : kQuotes) {
        if (query.substr(i).starts_with(quote)) return quote.size();
    }
    return 0;
}

bool is_blank(std::string_view s) { return s.find_first_not_of(" \t\r\n") == std::string_view::npos; }

}  // namespace

std::vector<QueryPart> split_query(std::string_view query) {
    std::vector<QueryPart> parts;
    std::string current;
    bool inside = false;  // between an opening and a closing quote?

    auto flush = [&](bool phrase) {
        if (!is_blank(current)) parts.push_back(QueryPart{.text = current, .phrase = phrase});
        current.clear();
    };

    for (std::size_t i = 0; i < query.size();) {
        if (const std::size_t quote = quote_at(query, i); quote > 0) {
            // A quote ends the current part: a phrase if we were inside.
            flush(inside);
            inside = !inside;
            i += quote;
        } else {
            current += query[i];
            ++i;
        }
    }
    // Whatever is left is plain words, even after an opening quote that was
    // never closed: "binary se is someone still typing, not a phrase yet.
    flush(false);
    return parts;
}

}  // namespace search::engine
