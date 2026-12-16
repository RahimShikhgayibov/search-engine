#include "search/text/normalizer.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

using search::text::fold;

TEST(Fold, AzerbaijaniLettersBecomePlainLatin) {
    EXPECT_EQ(fold("şəhər"), "seher");
    EXPECT_EQ(fold("Şəhər"), "seher");
    EXPECT_EQ(fold("ŞƏHƏR"), "seher");
    EXPECT_EQ(fold("ölkə"), "olke");
    EXPECT_EQ(fold("Gümüş"), "gumus");
    EXPECT_EQ(fold("çay"), "cay");
    EXPECT_EQ(fold("dağ"), "dag");
}

TEST(Fold, EveryKindOfIBecomesPlainI) {
    EXPECT_EQ(fold("İldız"), "ildiz");  // capital dotted İ
    EXPECT_EQ(fold("ILDIZ"), "ildiz");  // capital dotless I (Azerbaijani "ı")
    EXPECT_EQ(fold("ıldız"), "ildiz");  // small dotless ı
    EXPECT_EQ(fold("Index"), "index");  // English capital I
}

TEST(Fold, ComposedAndDecomposedInputGiveTheSameResult) {
    const std::string composed = "ş";           // one code point, U+015F
    const std::string decomposed = "ş";   // "s" + combining cedilla

    EXPECT_EQ(fold(composed), fold(decomposed));
    EXPECT_EQ(fold(decomposed), "s");
}

TEST(Fold, LowercasesAndKeepsDigits) {
    EXPECT_EQ(fold("BM25"), "bm25");
    EXPECT_EQ(fold("2026"), "2026");
    EXPECT_EQ(fold("search"), "search");
}

TEST(Fold, EmptyWordStaysEmpty) {
    EXPECT_EQ(fold(""), "");
}

TEST(Fold, RejectsInvalidUtf8) {
    // 0xFF can never appear in UTF-8.
    EXPECT_THROW((void)fold(std::string("ab\xFF")), std::invalid_argument);
}
