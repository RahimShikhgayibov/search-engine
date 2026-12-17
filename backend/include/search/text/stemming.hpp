#pragma once

// Which stems a word is filed under. One place decides this for the index,
// the query and the highlighter, so they always agree.
//
// The index keeps every word as it is ("indexing") AND, separately, under
// its stems ("index"). Exact words keep working for phrases, typo tolerance
// and autocomplete; stems let one form of a word find the others.
//
// Two stemmers: English (Snowball) and Azerbaijani (light). Which one fits a
// word?
//   - a word with an Azerbaijani letter (ə ı ğ ş ç ö ü) is Azerbaijani;
//   - a plain a-z word ("kitablar", "indexing") could be either: in an
//     Azerbaijani text it gets both stems, elsewhere the English one;
//   - a query has no "text" around it, so a plain a-z query word gets both:
//     "seherde" typed without the letters still finds "şəhərdə".

#include <string>
#include <string_view>
#include <vector>

namespace search::text {

/// Does the word, as written, contain a letter of the Azerbaijani alphabet
/// that English doesn't use (ə ı ğ ş ç ö ü, either case)?
[[nodiscard]] bool has_azerbaijani_letter(std::string_view surface);

/// Does a text look Azerbaijani? Yes when at least one word in ten has an
/// Azerbaijani letter: in Azerbaijani prose most words do; in English text
/// only a few names would.
[[nodiscard]] bool looks_azerbaijani(std::size_t words, std::size_t words_with_azerbaijani_letters);

/// The stems a word of a document is filed under, given as written
/// (`surface`, "Şəhərdə") and folded (`term`, "seherde"), and whether the
/// document is Azerbaijani:
///
///   indexing (English text)     -> {index}
///   Şəhərdə                     -> {seher}
///   kitablar (Azerbaijani text) -> {kitab, kitablar}   (Azerbaijani, English)
///   bm25                        -> {}                  (not stemmed)
[[nodiscard]] std::vector<std::string> word_stems(std::string_view surface, std::string_view term,
                                                  bool azerbaijani_text);

/// The stems a QUERY word is looked up by (also used to decide which words
/// of a text to highlight): every language the word could be in.
[[nodiscard]] std::vector<std::string> query_stems(std::string_view surface, std::string_view term);

}  // namespace search::text
