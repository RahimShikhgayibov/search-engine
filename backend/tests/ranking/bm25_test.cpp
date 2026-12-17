#include "search/ranking/bm25.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <string>
#include <vector>

using search::index::DocId;
using search::index::InvertedIndex;
using search::ranking::Bm25Params;
using search::ranking::Bm25Ranker;
using search::ranking::ScoredDocument;

namespace {

std::vector<DocId> order(const std::vector<ScoredDocument>& results) {
    std::vector<DocId> ids;
    for (const auto& r : results) {
        ids.push_back(r.doc);
    }
    return ids;
}

double score_of(const std::vector<ScoredDocument>& results, DocId doc) {
    for (const auto& r : results) {
        if (r.doc == doc) {
            return r.score;
        }
    }
    return -1.0;
}

using Ids = std::vector<DocId>;

}  // namespace

// ── Exact numbers, computed by hand from the formula ────────────────────────

TEST(Bm25, MatchesTheFormulaOnTheTwoNotes) {
    InvertedIndex index;
    const DocId park = index.add_document("Şəhər mərkəzində park var");           // 4 words
    const DocId baku = index.add_document("Bakı gözəl şəhərdir, Bakı böyükdür");  // 5 words
    const Bm25Ranker ranker(index);

    // N = 2, average length = 4.5, k1 = 1.2, b = 0.75
    // idf("park") = ln(1 + (2 - 1 + 0.5) / (1 + 0.5)) = ln 2
    EXPECT_NEAR(ranker.idf("park"), std::log(2.0), 1e-12);

    // "park": tf 1 in a 4-word note
    //   0.6931 * 1 * 2.2 / (1 + 1.2 * (0.25 + 0.75 * 4 / 4.5)) = 0.726154...
    const auto park_results = ranker.rank("park");
    ASSERT_EQ(park_results.size(), 1u);
    EXPECT_EQ(park_results[0].doc, park);
    EXPECT_NEAR(park_results[0].score, 0.7261541891580381, 1e-12);

    // "baki": tf 2 in a 5-word note
    //   0.6931 * 2 * 2.2 / (2 + 1.2 * (0.25 + 0.75 * 5 / 4.5)) = 0.924196...
    const auto baku_results = ranker.rank("Bakı");
    ASSERT_EQ(baku_results.size(), 1u);
    EXPECT_EQ(baku_results[0].doc, baku);
    EXPECT_NEAR(baku_results[0].score, 0.9241962407465938, 1e-12);
}

// ── The three ideas of BM25, each in isolation ──────────────────────────────

TEST(Bm25, RareWordsCountMoreThanCommonOnes) {
    InvertedIndex index;
    // "common" is in every document; "rare" in one.
    const DocId target = index.add_document("common rare");
    index.add_document("common filler");
    index.add_document("common filler");
    index.add_document("common filler");
    const Bm25Ranker ranker(index);

    EXPECT_GT(ranker.idf("rare"), ranker.idf("common"));
    EXPECT_GT(ranker.idf("common"), 0.0);  // never negative, even in every doc

    const auto results = ranker.rank("common rare");
    ASSERT_FALSE(results.empty());
    EXPECT_EQ(results[0].doc, target);
}

TEST(Bm25, MoreRepetitionsScoreHigherButWithDiminishingReturns) {
    InvertedIndex index;
    // Same length (4 words) so only the repetitions differ.
    const DocId once = index.add_document("index a b c");
    const DocId twice = index.add_document("index index b c");
    const DocId four = index.add_document("index index index index");
    index.add_document("other words only here");
    const Bm25Ranker ranker(index);

    const auto results = ranker.rank("index");

    EXPECT_EQ(order(results), (Ids{four, twice, once}));
    const double s1 = score_of(results, once);
    const double s2 = score_of(results, twice);
    const double s4 = score_of(results, four);
    // Saturation (k1): 2 repetitions are not worth 2x, 4 are not worth 4x.
    EXPECT_LT(s2, 2.0 * s1);
    EXPECT_LT(s4, 2.0 * s2);
}

TEST(Bm25, AMatchInAShortTextCountsMoreThanInALongOne) {
    InvertedIndex index;
    const DocId short_note = index.add_document("trie notes");
    const DocId long_note = index.add_document("trie and a lot of other words about many other things here");
    const Bm25Ranker ranker(index);

    const auto results = ranker.rank("trie");

    EXPECT_EQ(order(results), (Ids{short_note, long_note}));
}

TEST(Bm25, WithBZeroLengthDoesNotMatter) {
    InvertedIndex index;
    const DocId short_note = index.add_document("trie notes");
    const DocId long_note = index.add_document("trie and a lot of other words about many other things here");
    const Bm25Ranker ranker(index, Bm25Params{.k1 = 1.2, .b = 0.0});

    const auto results = ranker.rank("trie");

    ASSERT_EQ(results.size(), 2u);
    EXPECT_DOUBLE_EQ(score_of(results, short_note), score_of(results, long_note));
}

// ── Matching behaviour ───────────────────────────────────────────────────────

TEST(Bm25, DocumentsWithMoreQueryWordsComeFirst) {
    InvertedIndex index;
    const DocId one_word = index.add_document("binary trees");
    const DocId both_words = index.add_document("binary search");
    const DocId other_word = index.add_document("linear search");
    const Bm25Ranker ranker(index);

    const auto results = ranker.rank("binary search");

    // OR matching: all three contain a word, but the one with both wins.
    ASSERT_EQ(results.size(), 3u);
    EXPECT_EQ(results[0].doc, both_words);
    EXPECT_NE(score_of(results, one_word), -1.0);
    EXPECT_NE(score_of(results, other_word), -1.0);
}

TEST(Bm25, ContributionsAddUpToTheScore) {
    InvertedIndex index;
    index.add_document("binary search on sorted arrays");
    index.add_document("search engines rank documents");
    const Bm25Ranker ranker(index);

    for (const ScoredDocument& result : ranker.rank("binary search sorted")) {
        double sum = 0.0;
        for (const auto& part : result.contributions) {
            sum += part.value;
            EXPECT_GT(part.tf, 0u);
            EXPECT_GT(part.idf, 0.0);
        }
        // The "Show scoring" panel relies on this: factors sum to the score.
        EXPECT_NEAR(sum, result.score, 1e-12);
    }
}

TEST(Bm25, EqualScoresAreOrderedByDocId) {
    InvertedIndex index;
    index.add_document("same text");
    index.add_document("same text");
    index.add_document("same text");
    const Bm25Ranker ranker(index);

    EXPECT_EQ(order(ranker.rank("same")), (Ids{0, 1, 2}));
}

TEST(Bm25, LimitKeepsOnlyTheBest) {
    InvertedIndex index;
    for (int i = 1; i <= 6; ++i) {
        // Document i repeats "word" i times, then pads to 6 words.
        std::string text;
        for (int k = 0; k < 6; ++k) {
            text += (k < i) ? "word " : "pad ";
        }
        index.add_document(text);
    }
    index.add_document("unrelated");
    const Bm25Ranker ranker(index);

    const auto top = ranker.rank("word", 3);

    EXPECT_EQ(order(top), (Ids{5, 4, 3}));
    EXPECT_EQ(ranker.rank("word").size(), 6u);
    EXPECT_TRUE(ranker.rank("word", 0).empty());
}

TEST(Bm25, NothingToRank) {
    InvertedIndex empty_index;
    EXPECT_TRUE(Bm25Ranker(empty_index).rank("anything").empty());

    InvertedIndex index;
    index.add_document("some text");
    const Bm25Ranker ranker(index);
    EXPECT_TRUE(ranker.rank("").empty());
    EXPECT_TRUE(ranker.rank("missing").empty());
    EXPECT_DOUBLE_EQ(ranker.idf("missing"), 0.0);
}

TEST(Bm25, FollowsTheIndexWhenDocumentsAreRemoved) {
    InvertedIndex index;
    const DocId a = index.add_document("alpha beta");
    const DocId b = index.add_document("alpha gamma");
    const Bm25Ranker ranker(index);

    index.remove_document(a);

    EXPECT_EQ(order(ranker.rank("alpha beta")), (Ids{b}));
}

TEST(Bm25, WeightsScaleATermsShareOfTheScore) {
    InvertedIndex index;
    index.add_document("fuzzy search");
    index.add_document("other text");
    const Bm25Ranker ranker(index);

    const auto full = ranker.rank_terms({{.term = "fuzzy", .weight = 1.0, .label = "", .stem = false, .stems = {}}});
    const auto half = ranker.rank_terms({{.term = "fuzzy", .weight = 0.5, .label = "fuzzy (for fuzy)", .stem = false, .stems = {}}});

    ASSERT_EQ(full.size(), 1u);
    ASSERT_EQ(half.size(), 1u);
    EXPECT_NEAR(half[0].score, full[0].score / 2.0, 1e-12);
    EXPECT_EQ(half[0].contributions[0].label, "fuzzy (for fuzy)");
    EXPECT_EQ(full[0].contributions[0].label, "fuzzy");
}

// ── Title boost ─────────────────────────────────────────────────────────────

TEST(Bm25, AWordInTheTitleScoresHigher) {
    InvertedIndex index;
    // Same body length, same tf: only the title differs.
    const DocId in_body = index.add_document("Lecture notes", "ranking with bm25 today");
    const DocId in_title = index.add_document("BM25 notes", "ranking with bm25 today");
    const Bm25Ranker ranker(index);

    const auto results = ranker.rank("bm25");

    EXPECT_EQ(order(results), (Ids{in_title, in_body}));
    // The title one has two parts: the normal BM25 part and the boost.
    const ScoredDocument& top = results[0];
    ASSERT_EQ(top.contributions.size(), 2u);
    EXPECT_FALSE(top.contributions[0].in_title);
    EXPECT_TRUE(top.contributions[1].in_title);
    EXPECT_EQ(top.contributions[1].tf, 1u);  // once in the title
    // boost = title_boost (1) * idf
    EXPECT_NEAR(top.contributions[1].value, ranker.idf("bm25"), 1e-12);
    EXPECT_NEAR(top.score, top.contributions[0].value + top.contributions[1].value, 1e-12);
}

TEST(Bm25, ATitleMatchCanBeatMoreBodyMatches) {
    InvertedIndex index;
    // A long text that names bm25 once in its title, and a note that only
    // mentions it twice in passing: the title says what the document is about.
    const DocId about = index.add_document("BM25", "a b c d e f g h i j bm25 k l m n o p q r s");
    const DocId mentions = index.add_document("Misc", "a b c bm25 d e bm25 f g h i j k l m n o p q");
    index.add_document("Other", "x y z");
    const Bm25Ranker ranker(index);

    EXPECT_EQ(order(ranker.rank("bm25")), (Ids{about, mentions}));
}

TEST(Bm25, TitleBoostZeroTurnsItOff) {
    InvertedIndex index;
    const DocId doc = index.add_document("BM25", "bm25");
    const Bm25Ranker ranker(index, Bm25Params{.k1 = 1.2, .b = 0.75, .title_boost = 0.0});

    const auto results = ranker.rank("bm25");

    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].doc, doc);
    EXPECT_EQ(results[0].contributions.size(), 1u);
}

TEST(Bm25, TypoMatchesGetAWeightedTitleBoost) {
    InvertedIndex index;
    index.add_document("Fuzzy search", "text");
    index.add_document("Other", "text");
    const Bm25Ranker ranker(index);

    const auto results = ranker.rank_terms({{.term = "fuzzy", .weight = 0.5, .label = "fuzzy (for fuzy)", .stem = false, .stems = {}}});

    ASSERT_EQ(results.size(), 1u);
    ASSERT_EQ(results[0].contributions.size(), 2u);
    EXPECT_NEAR(results[0].contributions[1].value, 0.5 * ranker.idf("fuzzy"), 1e-12);
}
