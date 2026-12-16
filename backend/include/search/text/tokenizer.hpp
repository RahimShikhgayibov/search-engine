#pragma once

#include <string_view>
#include <vector>

#include "search/text/token.hpp"

namespace search::text {

/// Splits UTF-8 text into words (tokens). Step 1 of every search: documents
/// are tokenized before indexing, queries before they are looked up.
///
/// Rules:
///   - A word is a run of letters and digits: "BM25", "şəhər", "2026".
///   - Accent marks written as separate characters belong to the word
///     before them ("s" + combining cedilla is still one word, "ş").
///   - Everything else separates words: spaces, punctuation, hyphens,
///     apostrophes, emoji. "fuzzy-search" is two words.
///   - Bytes that are not valid UTF-8 are skipped, as separators.
///   - Each word is folded with search::text::fold ("Şəhər" -> "seher").
///
/// Known limits, on purpose for now: no stemming ("şəhəri" != "şəhər") and
/// no stop words ("the", "və" are kept). Both come in later steps.
[[nodiscard]] std::vector<Token> tokenize(std::string_view text);

}  // namespace search::text
