#pragma once

#include <cstddef>
#include <string_view>

namespace search::fuzzy {

/// Levenshtein (edit) distance: the minimum number of single-letter edits
/// (insert, delete, replace) that turn `a` into `b`.
///
///   "fuzy"   -> "fuzzy"   1  (insert z)
///   "serch"  -> "search"  1  (insert a)
///   "kitten" -> "sitting" 3
///
/// Counts letters (Unicode code points), not bytes: "ş" is one letter.
/// Classic dynamic programming, O(|a| * |b|) time, O(|b|) memory.
[[nodiscard]] std::size_t levenshtein(std::u32string_view a, std::u32string_view b);

/// Same, for UTF-8 strings.
[[nodiscard]] std::size_t levenshtein(std::string_view a, std::string_view b);

/// How many typos a word of this length may have and still match, like
/// Elasticsearch's "AUTO" setting: 1–2 letters: 0, 3–5 letters: 1, longer: 2.
/// Short words with typos would match almost anything.
[[nodiscard]] std::size_t max_typos_for_length(std::size_t letters);

}  // namespace search::fuzzy
