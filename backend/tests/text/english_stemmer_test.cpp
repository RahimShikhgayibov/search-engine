#include "search/text/english_stemmer.hpp"

#include <gtest/gtest.h>

#include <fstream>
#include <string>

using search::text::stem_english;

TEST(EnglishStemmer, CommonForms) {
    EXPECT_EQ(stem_english("indexing"), "index");
    EXPECT_EQ(stem_english("indexes"), "index");
    EXPECT_EQ(stem_english("indexed"), "index");
    EXPECT_EQ(stem_english("running"), "run");  // double consonant: runn -> run
    EXPECT_EQ(stem_english("runs"), "run");
    EXPECT_EQ(stem_english("searching"), "search");
    EXPECT_EQ(stem_english("searches"), "search");
    EXPECT_EQ(stem_english("studies"), "studi");  // a stem need not be a word
    EXPECT_EQ(stem_english("study"), "studi");
    EXPECT_EQ(stem_english("hoping"), "hope");  // short word: the e comes back
    EXPECT_EQ(stem_english("hopping"), "hop");
}

TEST(EnglishStemmer, ShortAndSpecialWordsStay) {
    EXPECT_EQ(stem_english("is"), "is");     // fewer than 3 letters
    EXPECT_EQ(stem_english("sing"), "sing");  // no vowel before "ing"
    EXPECT_EQ(stem_english("news"), "news");  // not a plural
    EXPECT_EQ(stem_english("bias"), "bias");
    EXPECT_EQ(stem_english("proceed"), "proceed");
    EXPECT_EQ(stem_english("dying"), "die");
    EXPECT_EQ(stem_english("generous"), "generous");  // gener- keeps its family together
    EXPECT_EQ(stem_english("general"), "general");
}

TEST(EnglishStemmer, LeavesNonEnglishTokensAlone) {
    EXPECT_EQ(stem_english("bm25"), "bm25");
    EXPECT_EQ(stem_english("2026"), "2026");
    EXPECT_EQ(stem_english("şəhər"), "şəhər");
    EXPECT_EQ(stem_english(""), "");
}

// The official Snowball test list: every one of its 42,649 words must get
// exactly the official stem.
TEST(EnglishStemmer, MatchesTheOfficialSnowballVocabulary) {
    std::ifstream file(std::string(SEARCH_TEST_DATA_DIR) + "/snowball-english.tsv");
    ASSERT_TRUE(file) << "missing tests/data/snowball-english.tsv";

    std::size_t words = 0;
    std::size_t wrong = 0;
    for (std::string line; std::getline(file, line);) {
        const auto tab = line.find('\t');
        ASSERT_NE(tab, std::string::npos) << line;
        const std::string word = line.substr(0, tab);
        const std::string expected = line.substr(tab + 1);
        ++words;
        const std::string got = stem_english(word);
        if (got != expected && ++wrong <= 20) {
            ADD_FAILURE() << word << ": expected " << expected << ", got " << got;
        }
    }
    EXPECT_EQ(words, 42649u);
    EXPECT_EQ(wrong, 0u) << wrong << " of " << words << " words stemmed differently";
}
