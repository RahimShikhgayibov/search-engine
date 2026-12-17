#include "search/text/stemming.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using search::text::has_azerbaijani_letter;
using search::text::word_stems;

using Stems = std::vector<std::string>;

TEST(Stemming, EnglishWordsGetTheirSnowballStem) {
    EXPECT_EQ(word_stems("Indexing", "indexing"), (Stems{"index"}));
    EXPECT_EQ(word_stems("index", "index"), (Stems{"index"}));  // the base form has a stem too
}

TEST(Stemming, NumbersAndCodesAreNotStemmed) {
    EXPECT_TRUE(word_stems("BM25", "bm25").empty());
    EXPECT_TRUE(word_stems("2026", "2026").empty());
}

TEST(Stemming, AzerbaijaniWordsAreLeftForTheirOwnStemmer) {
    EXPECT_TRUE(word_stems("şəhərdə", "seherde").empty());
    EXPECT_TRUE(word_stems("Gözəl", "gozel").empty());
}

TEST(Stemming, KnowsTheAzerbaijaniLetters) {
    for (const char* word : {"ə", "Ə", "ı", "İ", "ğ", "Ğ", "ş", "Ş", "ç", "Ç", "ö", "Ö", "ü", "Ü"}) {
        EXPECT_TRUE(has_azerbaijani_letter(word)) << word;
    }
    EXPECT_FALSE(has_azerbaijani_letter("index"));
    EXPECT_FALSE(has_azerbaijani_letter("café"));  // é is not one of them
}
