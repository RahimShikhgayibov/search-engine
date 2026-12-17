#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace search::engine {

/// A piece of a search query. Words inside double quotes are a phrase:
/// they must appear next to each other, in this order.
struct QueryPart {
    std::string text;     ///< without the quotes
    bool phrase = false;  ///< true = it was inside quotes

    bool operator==(const QueryPart&) const = default;
};

/// Splits a query at its quotes, keeping the order:
///
///   "binary search" trie   ->  {binary search, phrase}, {trie}
///   trie "binary search"   ->  {trie}, {binary search, phrase}
///   "binary se             ->  {binary se}   (quote never closed: plain words,
///                                             the user is still typing)
///
/// Straight quotes (") and the curly ones phones and Word put in (“ ”),
/// and « » all count. Parts that are only spaces are dropped.
[[nodiscard]] std::vector<QueryPart> split_query(std::string_view query);

}  // namespace search::engine
