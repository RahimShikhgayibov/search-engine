#pragma once

#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "search/engine/types.hpp"

namespace search::engine {

/// The folded terms a result should be highlighted for.
using TermSet = std::unordered_set<std::string>;

/// Where the words of `terms` occur in `text`, as UTF-16 ranges for the
/// frontend. Words are compared after folding, so "seher" marks "Şəhər".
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
[[nodiscard]] Snippet make_snippet(std::string_view text, const TermSet& terms, std::size_t max_bytes = 240);

}  // namespace search::engine
