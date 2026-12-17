#pragma once

// Which stems a word is filed under. One place decides this for the index,
// the query and the highlighter, so the three always agree.
//
// The index keeps every word as it is ("indexing") AND, separately, under
// its stem ("index"). Exact words keep working for phrases, typo tolerance
// and autocomplete; stems let one form of a word find the others.

#include <string>
#include <string_view>
#include <vector>

namespace search::text {

/// Does the word, as written, contain a letter of the Azerbaijani alphabet
/// that English doesn't use (ə ı ğ ş ç ö ü, either case)?
[[nodiscard]] bool has_azerbaijani_letter(std::string_view surface);

/// The stems of a word, given as written (`surface`, "Indexing") and folded
/// (`term`, "indexing"):
///
///   indexing -> {index}    Indexes -> {index}    bm25 -> {}   şəhər -> {}
///
/// Empty = the word is not stemmed: numbers and codes ("bm25"), and for now
/// words with Azerbaijani letters (the English stemmer would only damage
/// them; an Azerbaijani stemmer is the next step).
[[nodiscard]] std::vector<std::string> word_stems(std::string_view surface, std::string_view term);

}  // namespace search::text
