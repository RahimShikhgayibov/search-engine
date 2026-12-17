#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "search/engine/types.hpp"
#include "search/text/token.hpp"

namespace search::engine {

/// The folded terms a result should be highlighted for.
using TermSet = std::unordered_set<std::string>;

/// What to mark in a text: exact words, and every form of some words.
///
///   terms {"index"}           marks "Index", "INDEX"         (folded match)
///   stems {"index"}           also marks "indexing", "indexes": any word
///                             whose stem is "index" (text::query_stems)
///
/// Marks are always placed on the words as they are written in the text:
/// stemming only decides WHICH words are marked.
struct Marks {
    TermSet terms;
    TermSet stems;

    /// Is `token` (a word of `text`) one to mark?
    [[nodiscard]] bool matches(const text::Token& token, std::string_view text) const;
    [[nodiscard]] bool empty() const { return terms.empty() && stems.empty(); }
};

/// Where the marked words occur in `text`, as UTF-16 ranges for the
/// frontend. Words are compared after folding, so "seher" marks "Şəhər".
[[nodiscard]] std::vector<Range> find_highlights(std::string_view text, const Marks& marks);
[[nodiscard]] std::vector<Range> find_highlights(std::string_view text, const TermSet& terms);

/// A short piece of `text` around the first match, for a result list.
struct Snippet {
    std::string text;              ///< plain, one line, "…" where cut
    std::vector<Range> highlights; ///< inside `text`, UTF-16
    std::size_t match_offset = 0;  ///< byte offset of the first match in the original text
};

/// About `max_bytes` long, starting a little before the first match, cut
/// at word boundaries; line breaks and runs of spaces become one space.
/// Without any match it starts at the beginning.
[[nodiscard]] Snippet make_snippet(std::string_view text, const Marks& marks, std::size_t max_bytes = 240);
[[nodiscard]] Snippet make_snippet(std::string_view text, const TermSet& terms, std::size_t max_bytes = 240);

/// Same, but around a match at byte `match_offset` that the caller already
/// found (for example where a phrase starts, see find_phrase).
[[nodiscard]] Snippet make_snippet_at(std::string_view text, const Marks& marks, std::size_t match_offset,
                                      std::size_t max_bytes = 240);
[[nodiscard]] Snippet make_snippet_at(std::string_view text, const TermSet& terms, std::size_t match_offset,
                                      std::size_t max_bytes = 240);

/// Byte offset of the first place where the folded `terms` appear one after
/// the other in `text` ("binary search" -> where "Binary Search" starts),
/// or nothing if they never do.
[[nodiscard]] std::optional<std::size_t> find_phrase(std::string_view text, const std::vector<std::string>& terms);

}  // namespace search::engine
