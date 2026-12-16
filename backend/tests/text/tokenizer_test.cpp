#include "search/text/tokenizer.hpp"

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

using search::text::Token;
using search::text::tokenize;

namespace {

/// Just the terms, to keep the tests short.
std::vector<std::string> terms(std::string_view text) {
    std::vector<std::string> result;
    for (const Token& token : tokenize(text)) {
        result.push_back(token.term);
    }
    return result;
}

using Terms = std::vector<std::string>;

}  // namespace

TEST(Tokenize, SplitsOnSpacesAndPunctuation) {
    EXPECT_EQ(terms("Binary search, is... fast!"), (Terms{"binary", "search", "is", "fast"}));
}

TEST(Tokenize, FoldsEveryWord) {
    EXPECT_EQ(terms("Bakı şəhəri"), (Terms{"baki", "seheri"}));
}

TEST(Tokenize, LettersAndDigitsTogetherStayOneWord) {
    EXPECT_EQ(terms("BM25 uses k1 (2026)"), (Terms{"bm25", "uses", "k1", "2026"}));
}

TEST(Tokenize, HyphensAndApostrophesSplitWords) {
    EXPECT_EQ(terms("fuzzy-search"), (Terms{"fuzzy", "search"}));
    EXPECT_EQ(terms("Azərbaycan'ın"), (Terms{"azerbaycan", "in"}));
}

TEST(Tokenize, PositionsCountWordsFromZero) {
    const auto tokens = tokenize("one, two; three");

    ASSERT_EQ(tokens.size(), 3u);
    EXPECT_EQ(tokens[0].position, 0u);
    EXPECT_EQ(tokens[1].position, 1u);
    EXPECT_EQ(tokens[2].position, 2u);
}

TEST(Tokenize, StartAndLengthAreBytesOfTheOriginalText) {
    const std::string text = "Bakı şəhəri, 2026!";

    const auto tokens = tokenize(text);

    // The UI highlights the ORIGINAL spelling, so slicing the original text
    // with start/length must give back exactly what was written.
    ASSERT_EQ(tokens.size(), 3u);
    EXPECT_EQ(text.substr(tokens[0].start, tokens[0].length), "Bakı");
    EXPECT_EQ(text.substr(tokens[1].start, tokens[1].length), "şəhəri");
    EXPECT_EQ(text.substr(tokens[2].start, tokens[2].length), "2026");

    // "ı" takes 2 bytes, so "şəhəri" starts at byte 6, not 5.
    EXPECT_EQ(tokens[1].start, 6u);
    // 6 letters, but ş, ə, ə take 2 bytes each: 9 bytes.
    EXPECT_EQ(tokens[1].length, 9u);
    EXPECT_EQ(tokens[1].end(), 15u);
}

TEST(Tokenize, KeepsCombiningAccentsInsideTheWord) {
    // "şəhər" written with "s" + combining cedilla instead of "ş".
    const std::string text = "şəhər";

    const auto tokens = tokenize(text);

    ASSERT_EQ(tokens.size(), 1u);
    EXPECT_EQ(tokens[0].term, "seher");
    EXPECT_EQ(tokens[0].length, text.size());
}

TEST(Tokenize, ReturnsNothingWhenThereAreNoWords) {
    EXPECT_TRUE(tokenize("").empty());
    EXPECT_TRUE(tokenize("   ").empty());
    EXPECT_TRUE(tokenize("... !!! ---").empty());
    EXPECT_TRUE(tokenize("🙂 🚀").empty());
}

TEST(Tokenize, SkipsInvalidUtf8BytesAsSeparators) {
    // A broken byte between two words must not crash or swallow them.
    const std::string text = std::string("good") + "\xFF" + "word";

    EXPECT_EQ(terms(text), (Terms{"good", "word"}));
}

TEST(Tokenize, QueryAndDocumentMeetInTheMiddle) {
    // The whole point of folding: a query typed without Azerbaijani letters
    // finds the document written with them.
    const auto document = tokenize("Şəhər mərkəzi");
    const auto query = tokenize("seher");

    ASSERT_FALSE(document.empty());
    ASSERT_FALSE(query.empty());
    EXPECT_EQ(document[0].term, query[0].term);
}
