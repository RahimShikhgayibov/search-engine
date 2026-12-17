#include "search/fuzzy/levenshtein.hpp"
#include "search/fuzzy/vocabulary.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace search::fuzzy;

// ── Levenshtein ──────────────────────────────────────────────────────────────

TEST(Levenshtein, ClassicExamples) {
    EXPECT_EQ(levenshtein(std::string_view("kitten"), std::string_view("sitting")), 3u);
    EXPECT_EQ(levenshtein(std::string_view("fuzy"), std::string_view("fuzzy")), 1u);     // insert
    EXPECT_EQ(levenshtein(std::string_view("search"), std::string_view("serch")), 1u);   // delete
    EXPECT_EQ(levenshtein(std::string_view("index"), std::string_view("indez")), 1u);    // replace
    EXPECT_EQ(levenshtein(std::string_view("same"), std::string_view("same")), 0u);
    EXPECT_EQ(levenshtein(std::string_view(""), std::string_view("abc")), 3u);
    EXPECT_EQ(levenshtein(std::string_view("abc"), std::string_view("")), 3u);
}

TEST(Levenshtein, CountsLettersNotBytes) {
    // "ş" is 2 bytes but one letter: replacing it with "s" is one edit.
    EXPECT_EQ(levenshtein(std::string_view("şəhər"), std::string_view("seher")), 3u);  // ş, ə, ə
    EXPECT_EQ(levenshtein(std::string_view("ş"), std::string_view("s")), 1u);
}

TEST(Levenshtein, IsSymmetric) {
    EXPECT_EQ(levenshtein(std::string_view("flaw"), std::string_view("lawn")),
              levenshtein(std::string_view("lawn"), std::string_view("flaw")));
}

// ── Damerau-Levenshtein ──────────────────────────────────────────────────────

TEST(DamerauLevenshtein, ASwapIsOneEdit) {
    EXPECT_EQ(damerau_levenshtein(std::string_view("sehre"), std::string_view("seher")), 1u);
    EXPECT_EQ(damerau_levenshtein(std::string_view("teh"), std::string_view("the")), 1u);
    EXPECT_EQ(damerau_levenshtein(std::string_view("ab"), std::string_view("ba")), 1u);
    // Plain Levenshtein needs two edits for the same swaps.
    EXPECT_EQ(levenshtein(std::string_view("sehre"), std::string_view("seher")), 2u);
    EXPECT_EQ(levenshtein(std::string_view("ab"), std::string_view("ba")), 2u);
}

TEST(DamerauLevenshtein, OtherwiseTheSameAsLevenshtein) {
    for (const auto& [a, b] : std::vector<std::pair<std::string, std::string>>{
             {"kitten", "sitting"}, {"fuzy", "fuzzy"}, {"search", "serch"}, {"index", "indez"},
             {"same", "same"}, {"", "abc"}, {"abc", ""}, {"şəhər", "seher"}}) {
        EXPECT_EQ(damerau_levenshtein(std::string_view(a), std::string_view(b)),
                  levenshtein(std::string_view(a), std::string_view(b)))
            << a << " / " << b;
    }
}

TEST(DamerauLevenshtein, SwapsAndOtherEditsAddUp) {
    // Two separate swaps: 2.
    EXPECT_EQ(damerau_levenshtein(std::string_view("abcd"), std::string_view("badc")), 2u);
    // A swap (1), a missing letter (1), and both together (2).
    EXPECT_EQ(damerau_levenshtein(std::string_view("binray"), std::string_view("binary")), 1u);
    EXPECT_EQ(damerau_levenshtein(std::string_view("binry"), std::string_view("binary")), 1u);
    EXPECT_EQ(damerau_levenshtein(std::string_view("bnray"), std::string_view("binary")), 2u);
    // The "optimal string alignment" rule: swapped letters are not edited
    // again, so "ca" -> "abc" is 3 (true Damerau would say 2).
    EXPECT_EQ(damerau_levenshtein(std::string_view("ca"), std::string_view("abc")), 3u);
}

TEST(DamerauLevenshtein, CountsLettersAndIsSymmetric) {
    EXPECT_EQ(damerau_levenshtein(std::string_view("əş"), std::string_view("şə")), 1u);  // 2-byte letters
    EXPECT_EQ(damerau_levenshtein(std::string_view("flaw"), std::string_view("lawn")),
              damerau_levenshtein(std::string_view("lawn"), std::string_view("flaw")));
}

TEST(Levenshtein, TyposAllowedGrowWithLength) {
    EXPECT_EQ(max_typos_for_length(2), 0u);
    EXPECT_EQ(max_typos_for_length(3), 1u);
    EXPECT_EQ(max_typos_for_length(5), 1u);
    EXPECT_EQ(max_typos_for_length(6), 2u);
    EXPECT_EQ(max_typos_for_length(20), 2u);
}

// ── Vocabulary trie ──────────────────────────────────────────────────────────

namespace {

Vocabulary sample() {
    Vocabulary v;
    v.add("fuzzy", 5);
    v.add("function", 9);
    v.add("fun", 2);
    v.add("search", 7);
    v.add("seher", 3);
    v.add("serch", 1);  // a typo that also exists somewhere
    return v;
}

std::vector<std::string> terms(const std::vector<Vocabulary::Entry>& entries) {
    std::vector<std::string> out;
    for (const auto& e : entries) out.push_back(e.term);
    return out;
}

}  // namespace

TEST(Vocabulary, KnowsItsWords) {
    const Vocabulary v = sample();
    EXPECT_EQ(v.size(), 6u);
    EXPECT_TRUE(v.contains("fun"));
    EXPECT_FALSE(v.contains("fu"));      // a prefix, not a word
    EXPECT_FALSE(v.contains("funny"));
}

TEST(Vocabulary, AddingTheSameWordTwiceUpdatesIt) {
    Vocabulary v;
    v.add("word", 1);
    v.add("word", 4);
    EXPECT_EQ(v.size(), 1u);
    EXPECT_EQ(v.complete("wo", 5)[0].document_frequency, 4u);
}

TEST(Vocabulary, CompletesMostFrequentFirst) {
    const Vocabulary v = sample();
    EXPECT_EQ(terms(v.complete("fu", 10)), (std::vector<std::string>{"function", "fuzzy", "fun"}));
    EXPECT_EQ(terms(v.complete("fu", 2)), (std::vector<std::string>{"function", "fuzzy"}));
    EXPECT_EQ(terms(v.complete("fun", 10)), (std::vector<std::string>{"function", "fun"}));
    EXPECT_TRUE(v.complete("xyz", 10).empty());
    EXPECT_EQ(v.complete("", 10).size(), 6u);  // empty prefix: everything
}

TEST(Vocabulary, FindsWordsWithinSomeEdits) {
    const Vocabulary v = sample();

    // "fuzy": 1 edit from "fuzzy"; "fun" is 2 edits away.
    EXPECT_EQ(terms(v.within("fuzy", 1, 10)), (std::vector<std::string>{"fuzzy"}));
    EXPECT_EQ(terms(v.within("fuzy", 2, 10)), (std::vector<std::string>{"fuzzy", "fun"}));

    // Exact word: distance 0 comes first.
    const auto exact = v.within("search", 1, 10);
    ASSERT_FALSE(exact.empty());
    EXPECT_EQ(exact[0].term, "search");
    EXPECT_EQ(exact[0].distance, 0u);
}

TEST(Vocabulary, CloserWinsThenMoreFrequent) {
    const Vocabulary v = sample();
    // "seach": "search" (1 edit, df 7) and "serch" (2 edits)...
    const auto found = v.within("seach", 2, 10);
    ASSERT_GE(found.size(), 2u);
    EXPECT_EQ(found[0].term, "search");
    EXPECT_EQ(found[0].distance, 1u);
}

TEST(Vocabulary, FindsSwappedLettersAsOneEdit) {
    const Vocabulary v = sample();

    const auto found = v.within("sehre", 1, 10);  // e and r swapped

    ASSERT_EQ(terms(found), (std::vector<std::string>{"seher"}));
    EXPECT_EQ(found[0].distance, 1u);
    EXPECT_EQ(terms(v.within("fucntion", 1, 10)), (std::vector<std::string>{"function"}));
}

TEST(Vocabulary, AgreesWithComparingEveryWord) {
    // The trie search must find exactly what comparing every word with
    // damerau_levenshtein would find, with the same distances.
    const Vocabulary v = sample();
    const std::vector<std::string> all{"fuzzy", "function", "fun", "search", "seher", "serch"};
    for (const std::string query : {"fuzzi", "srch", "funtion", "sea", "x", "seher", "sehre", "fnu", "esarch"}) {
        for (std::size_t max = 0; max <= 2; ++max) {
            std::vector<std::string> expected;
            for (const auto& word : all) {
                if (damerau_levenshtein(std::string_view(query), std::string_view(word)) <= max) expected.push_back(word);
            }
            auto got = terms(v.within(query, max, 100));
            std::sort(expected.begin(), expected.end());
            std::sort(got.begin(), got.end());
            EXPECT_EQ(got, expected) << query << " within " << max;
        }
    }
}

TEST(Vocabulary, AgreesWithComparingEveryWordOnRandomWords) {
    // Many random short words over 4 letters: lots of shared prefixes and
    // swaps, so every branch of the trie DP gets exercised.
    std::mt19937 random(42);
    auto random_word = [&](std::size_t max_length) {
        std::uniform_int_distribution<std::size_t> length(1, max_length);
        std::uniform_int_distribution<int> letter(0, 3);
        std::string word;
        for (std::size_t n = length(random); n > 0; --n) word += static_cast<char>('a' + letter(random));
        return word;
    };
    Vocabulary v;
    std::vector<std::string> all;
    for (int i = 0; i < 300; ++i) {
        const std::string word = random_word(7);
        if (!v.contains(word)) all.push_back(word);
        v.add(word, 1);
    }
    for (int i = 0; i < 200; ++i) {
        const std::string query = random_word(8);
        for (std::size_t max = 0; max <= 2; ++max) {
            std::vector<std::pair<std::string, std::size_t>> expected;
            for (const auto& word : all) {
                const std::size_t d = damerau_levenshtein(std::string_view(query), std::string_view(word));
                if (d <= max) expected.emplace_back(word, d);
            }
            std::vector<std::pair<std::string, std::size_t>> got;
            for (const auto& entry : v.within(query, max, 10000)) got.emplace_back(entry.term, entry.distance);
            std::sort(expected.begin(), expected.end());
            std::sort(got.begin(), got.end());
            ASSERT_EQ(got, expected) << query << " within " << max;
        }
    }
}
