#include "search/engine/query.hpp"

#include <gtest/gtest.h>

#include <vector>

using search::engine::QueryPart;
using search::engine::split_query;

using Parts = std::vector<QueryPart>;

TEST(SplitQuery, PlainWordsAreOnePart) {
    EXPECT_EQ(split_query("binary search"), (Parts{{.text = "binary search", .phrase = false}}));
}

TEST(SplitQuery, QuotedWordsAreAPhraseAndTheOrderIsKept) {
    EXPECT_EQ(split_query("\"binary search\" trie"),
              (Parts{{.text = "binary search", .phrase = true}, {.text = " trie", .phrase = false}}));
    EXPECT_EQ(split_query("trie \"binary search\""),
              (Parts{{.text = "trie ", .phrase = false}, {.text = "binary search", .phrase = true}}));
}

TEST(SplitQuery, SeveralPhrases) {
    EXPECT_EQ(split_query("\"a b\" \"c d\""),
              (Parts{{.text = "a b", .phrase = true}, {.text = "c d", .phrase = true}}));
}

TEST(SplitQuery, AnUnclosedQuoteIsStillPlainWords) {
    // Someone still typing: no phrase yet.
    EXPECT_EQ(split_query("\"binary se"), (Parts{{.text = "binary se", .phrase = false}}));
    EXPECT_EQ(split_query("\"a b\" \"c"),
              (Parts{{.text = "a b", .phrase = true}, {.text = "c", .phrase = false}}));
}

TEST(SplitQuery, CurlyAndAngleQuotesWork) {
    EXPECT_EQ(split_query("\xE2\x80\x9C" "binary search" "\xE2\x80\x9D"),  // “binary search”
              (Parts{{.text = "binary search", .phrase = true}}));
    EXPECT_EQ(split_query("\xC2\xAB" "şəhər mərkəzi" "\xC2\xBB"),  // «şəhər mərkəzi»
              (Parts{{.text = "şəhər mərkəzi", .phrase = true}}));
}

TEST(SplitQuery, EmptyPartsAreDropped) {
    EXPECT_TRUE(split_query("").empty());
    EXPECT_TRUE(split_query("\"\"").empty());
    EXPECT_TRUE(split_query("  \"  \"  ").empty());
}
