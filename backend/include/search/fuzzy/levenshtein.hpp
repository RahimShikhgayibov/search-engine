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

/// Damerau-Levenshtein distance (the "optimal string alignment" variant):
/// like levenshtein, plus a fourth edit: swapping two neighbouring letters
/// counts as ONE edit instead of two.
///
///   "sehre"  -> "seher"   1  (swap r and e; plain Levenshtein says 2)
///   "teh"    -> "the"     1
///   "ca"     -> "abc"     3  (a letter that was swapped is not edited again)
///
/// Swaps are the most common typing mistake (one finger is faster than the
/// other), which is why search engines count them as one typo.
/// O(|a| * |b|) time, O(|b|) memory (three rows instead of one).
[[nodiscard]] std::size_t damerau_levenshtein(std::u32string_view a, std::u32string_view b);

/// Same, for UTF-8 strings.
[[nodiscard]] std::size_t damerau_levenshtein(std::string_view a, std::string_view b);

/// How many typos a word of this length may have and still match, like
/// Elasticsearch's "AUTO" setting: 1–2 letters: 0, 3–5 letters: 1, longer: 2.
/// Short words with typos would match almost anything.
[[nodiscard]] std::size_t max_typos_for_length(std::size_t letters);

}  // namespace search::fuzzy
