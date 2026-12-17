#pragma once

#include <string>
#include <string_view>

namespace search::text {

/// The Snowball English stemmer ("Porter2"), written from its official
/// definition (snowballstem.org, algorithms/english.sbl):
///
///   indexing -> index      running -> run       studies -> studi
///   happily  -> happili    generous -> generous  news -> news
///
/// A stem is not always a real word ("studi"): it is only a key that all
/// forms of a word share. That is all search needs.
///
/// Input: a lowercase word of letters a-z (apostrophes allowed). Anything
/// else (digits, other letters) is returned unchanged: "bm25" stays "bm25".
/// Checked against the official list of 42,649 words and their stems
/// (tests/data/snowball-english.tsv).
[[nodiscard]] std::string stem_english(std::string_view word);

}  // namespace search::text
