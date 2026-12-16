#pragma once

#include <string>
#include <string_view>

namespace search::text {

/// Turns one word into its "search form": the form stored in the index and
/// the form a query is converted to before it is looked up.
///
/// Business reason: people often type Azerbaijani without its special
/// letters ("seher" for "şəhər", "olke" for "ölkə"), and English words come
/// in any case ("Index", "INDEX"). Folding both sides to one plain form makes
/// them meet in the middle:
///
///   "Şəhər" -> "seher"     "ÖLKƏ" -> "olke"     "İldız" / "ILDIZ" -> "ildiz"
///   "Index" -> "index"     "BM25" -> "bm25"
///
/// Steps:
///   1. decompose: "ş" -> "s" + combining cedilla, "İ" -> "I" + combining dot
///   2. drop the combining marks (the accents split off in step 1)
///   3. map letters decomposition can't split: "ə"/"Ə" -> "e", "ı" -> "i"
///   4. lowercase everything else
///
/// What we give up: "şəhər" and "seher" become the same term. For a personal
/// search engine that is the right trade; ranking can still prefer the exact
/// spelling later by looking at the original text.
///
/// The input must be valid UTF-8. Throws std::invalid_argument otherwise.
[[nodiscard]] std::string fold(std::string_view word);

}  // namespace search::text
