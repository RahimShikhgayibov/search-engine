#include "search/text/stemming.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using search::text::has_azerbaijani_letter;
using search::text::looks_azerbaijani;
using search::text::query_stems;
using search::text::word_stems;

using Stems = std::vector<std::string>;

TEST(Stemming, EnglishTextGetsEnglishStems) {
    EXPECT_EQ(word_stems("Indexing", "indexing", false), (Stems{"index"}));
    EXPECT_EQ(word_stems("index", "index", false), (Stems{"index"}));  // the base form has a stem too
    // No Azerbaijani stemming of English text: "garden" is not "gar" + -dən.
    EXPECT_EQ(word_stems("garden", "garden", false), (Stems{"garden"}));
}

TEST(Stemming, WordsWithAzerbaijaniLettersGetAzerbaijaniStems) {
    EXPECT_EQ(word_stems("Şəhərdə", "seherde", false), (Stems{"seher"}));  // even in English text
    EXPECT_EQ(word_stems("Şəhərdə", "seherde", true), (Stems{"seher"}));   // never English ones
}

TEST(Stemming, PlainWordsInAzerbaijaniTextGetBoth) {
    // "kitablar" has no special letter: Azerbaijani or English? Both.
    EXPECT_EQ(word_stems("kitablar", "kitablar", true), (Stems{"kitab", "kitablar"}));
    EXPECT_EQ(word_stems("indexing", "indexing", true), (Stems{"indexing", "index"}));
}

TEST(Stemming, QueryWordsGetEveryLanguageTheyMayBeIn) {
    // Typed without Azerbaijani letters, still finds şəhərdə.
    EXPECT_EQ(query_stems("seherde", "seherde"), (Stems{"seher", "seherd"}));
    EXPECT_EQ(query_stems("şəhərdə", "seherde"), (Stems{"seher"}));
}

TEST(Stemming, NumbersAndCodesAreNotStemmed) {
    EXPECT_TRUE(word_stems("BM25", "bm25", true).empty());
    EXPECT_TRUE(query_stems("2026", "2026").empty());
}

TEST(Stemming, AzerbaijaniTextHasManyAzerbaijaniLetters) {
    EXPECT_TRUE(looks_azerbaijani(10, 5));    // Azerbaijani prose: about half
    EXPECT_TRUE(looks_azerbaijani(10, 1));    // one word in ten is enough
    EXPECT_FALSE(looks_azerbaijani(100, 2));  // a couple of names in English text
    EXPECT_FALSE(looks_azerbaijani(0, 0));
}

TEST(Stemming, KnowsTheAzerbaijaniLetters) {
    for (const char* word : {"ə", "Ə", "ı", "İ", "ğ", "Ğ", "ş", "Ş", "ç", "Ç", "ö", "Ö", "ü", "Ü"}) {
        EXPECT_TRUE(has_azerbaijani_letter(word)) << word;
    }
    EXPECT_FALSE(has_azerbaijani_letter("index"));
    EXPECT_FALSE(has_azerbaijani_letter("café"));  // é is not one of them
}
