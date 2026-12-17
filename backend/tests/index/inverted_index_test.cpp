#include "search/index/inverted_index.hpp"

#include <gtest/gtest.h>

#include <vector>

using search::index::DocId;
using search::index::InvertedIndex;
using search::index::Posting;

namespace {

using Ids = std::vector<DocId>;
using Positions = std::vector<std::uint32_t>;

/// The two notes used in the explanation: a small, readable example.
struct TwoNotes : ::testing::Test {
    InvertedIndex index;
    DocId park = index.add_document("Şəhər mərkəzində park var");  // doc 0
    DocId baku = index.add_document("Bakı gözəl şəhərdir, Bakı böyükdür");  // doc 1
};

}  // namespace

TEST(InvertedIndex, StartsEmpty) {
    InvertedIndex index;

    EXPECT_EQ(index.document_count(), 0u);
    EXPECT_EQ(index.term_count(), 0u);
    EXPECT_TRUE(index.postings("anything").empty());
}

TEST(InvertedIndex, GivesDocumentsIncreasingIds) {
    InvertedIndex index;

    EXPECT_EQ(index.add_document("first"), 0u);
    EXPECT_EQ(index.add_document("second"), 1u);
    EXPECT_EQ(index.add_document("third"), 2u);
    EXPECT_EQ(index.document_count(), 3u);
}

TEST_F(TwoNotes, StoresFoldedTermsWithTheirDocuments) {
    // "Şəhər" is stored as "seher", so the plain spelling finds it.
    ASSERT_EQ(index.postings("seher").size(), 1u);
    EXPECT_EQ(index.postings("seher")[0], (Posting{.doc = park, .positions = {0}}));
    EXPECT_EQ(index.postings("park")[0], (Posting{.doc = park, .positions = {2}}));
}

TEST_F(TwoNotes, RemembersEveryPositionOfARepeatedWord) {
    // "Bakı" appears twice in doc 1, at word 0 and word 3.
    const auto& list = index.postings("baki");

    ASSERT_EQ(list.size(), 1u);
    EXPECT_EQ(list[0].positions, (Positions{0, 3}));
    EXPECT_EQ(list[0].term_frequency(), 2u);
}

TEST_F(TwoNotes, UnknownAndUnfoldedTermsHaveNoPostings) {
    EXPECT_TRUE(index.postings("london").empty());
    // postings() expects a folded term; "Şəhər" as written is not one.
    EXPECT_TRUE(index.postings("Şəhər").empty());
}

TEST_F(TwoNotes, KnowsDocumentLengthsInWords) {
    EXPECT_EQ(index.document_length(park), 4u);
    EXPECT_EQ(index.document_length(baku), 5u);
    EXPECT_EQ(index.document_length(99), 0u);
}

TEST_F(TwoNotes, CountsDistinctTerms) {
    // seher merkezinde park var | baki gozel seherdir boyukdur
    EXPECT_EQ(index.term_count(), 8u);
}

TEST_F(TwoNotes, MatchAllNeedsEveryWord) {
    EXPECT_EQ(index.match_all("seher park"), (Ids{park}));
    EXPECT_EQ(index.match_all("Şəhər PARK"), (Ids{park}));  // query is folded too
    EXPECT_EQ(index.match_all("seher baki"), Ids{});         // no note has both
    EXPECT_EQ(index.match_all("park london"), Ids{});        // one word is unknown
}

TEST_F(TwoNotes, MatchAnyNeedsOneWord) {
    EXPECT_EQ(index.match_any("park baki"), (Ids{park, baku}));
    EXPECT_EQ(index.match_any("london park"), (Ids{park}));
    EXPECT_EQ(index.match_any("london"), Ids{});
}

TEST_F(TwoNotes, StemmingIsNotDoneYet) {
    // "şəhərdir" is not "şəhər" yet: a known limit, solved in a later step.
    EXPECT_EQ(index.match_all("seher"), (Ids{park}));
}

TEST_F(TwoNotes, EmptyOrRepeatedQueryWords) {
    EXPECT_EQ(index.match_all(""), Ids{});
    EXPECT_EQ(index.match_all("!!!"), Ids{});
    EXPECT_EQ(index.match_any(""), Ids{});
    EXPECT_EQ(index.match_all("park park park"), (Ids{park}));
}

TEST(InvertedIndex, MatchAllIntersectsManyDocuments) {
    InvertedIndex index;
    for (int i = 0; i < 10; ++i) {
        // Every document has "common"; even ones also have "even";
        // multiples of 3 also have "three".
        std::string text = "common";
        if (i % 2 == 0) text += " even";
        if (i % 3 == 0) text += " three";
        index.add_document(text);
    }

    EXPECT_EQ(index.match_all("even three"), (Ids{0, 6}));
    EXPECT_EQ(index.match_all("common even three"), (Ids{0, 6}));
    EXPECT_EQ(index.match_any("three"), (Ids{0, 3, 6, 9}));
    EXPECT_EQ(index.postings("common").size(), 10u);
}

TEST_F(TwoNotes, RemovingADocumentRemovesItsPostings) {
    EXPECT_TRUE(index.remove_document(park));

    EXPECT_EQ(index.document_count(), 1u);
    EXPECT_EQ(index.document_length(park), 0u);
    EXPECT_TRUE(index.postings("park").empty());
    EXPECT_EQ(index.match_any("park seher baki"), (Ids{baku}));
    // Terms used only by the removed note are gone from the vocabulary.
    EXPECT_EQ(index.term_count(), 4u);
}

TEST_F(TwoNotes, RemovingTwiceOrUnknownDocumentsDoesNothing) {
    EXPECT_TRUE(index.remove_document(park));
    EXPECT_FALSE(index.remove_document(park));
    EXPECT_FALSE(index.remove_document(42));
    EXPECT_EQ(index.document_count(), 1u);
}

TEST(InvertedIndex, IdsAreNeverReusedAfterRemoval) {
    InvertedIndex index;
    const DocId first = index.add_document("hello world");
    index.remove_document(first);

    const DocId second = index.add_document("hello again");

    EXPECT_NE(first, second);
    EXPECT_EQ(index.match_all("hello"), (Ids{second}));
}

TEST(InvertedIndex, RemovingFromTheMiddleKeepsListsSorted) {
    InvertedIndex index;
    for (int i = 0; i < 5; ++i) {
        index.add_document("shared word");
    }

    index.remove_document(2);

    EXPECT_EQ(index.match_all("shared"), (Ids{0, 1, 3, 4}));
}

TEST(InvertedIndex, AnEmptyDocumentStillGetsAnId) {
    InvertedIndex index;

    const DocId doc = index.add_document("   ...   ");

    EXPECT_EQ(index.document_count(), 1u);
    EXPECT_EQ(index.document_length(doc), 0u);
    EXPECT_EQ(index.term_count(), 0u);
}

TEST_F(TwoNotes, KnowsTheAverageLengthAndDocumentFrequency) {
    EXPECT_DOUBLE_EQ(index.average_document_length(), 4.5);  // (4 + 5) / 2
    EXPECT_EQ(index.document_frequency("park"), 1u);
    EXPECT_EQ(index.document_frequency("london"), 0u);

    index.remove_document(baku);

    EXPECT_DOUBLE_EQ(index.average_document_length(), 4.0);
}

TEST(InvertedIndex, AverageLengthOfAnEmptyIndexIsZero) {
    InvertedIndex index;

    EXPECT_DOUBLE_EQ(index.average_document_length(), 0.0);
}

// ── Titles ──────────────────────────────────────────────────────────────────

TEST(InvertedIndex, TitleWordsComeFirstAndTheBodyAfterAGap) {
    InvertedIndex index;

    // Title: 2 words (positions 0, 1). Body starts at 3, not 2: one position
    // is skipped so a phrase can't run from the title into the body.
    const DocId doc = index.add_document("BM25 basics", "Ranking with BM25");

    EXPECT_EQ(index.title_length(doc), 2u);
    EXPECT_EQ(index.document_length(doc), 5u);  // 2 title + 3 body words
    EXPECT_EQ(index.postings("bm25"), (std::vector<Posting>{{.doc = doc, .positions = {0, 5}}}));
    EXPECT_EQ(index.postings("ranking"), (std::vector<Posting>{{.doc = doc, .positions = {3}}}));
}

TEST(InvertedIndex, WithoutATitleNothingChanges) {
    InvertedIndex index;

    const DocId plain = index.add_document("Ranking with BM25");
    const DocId empty_title = index.add_document("", "Ranking with BM25");

    EXPECT_EQ(index.title_length(plain), 0u);
    EXPECT_EQ(index.title_length(empty_title), 0u);
    EXPECT_EQ(index.postings("bm25")[0].positions, Positions{2});
    EXPECT_EQ(index.postings("bm25")[1].positions, Positions{2});
}

TEST(InvertedIndex, RemovedDocumentsHaveNoTitle) {
    InvertedIndex index;
    const DocId doc = index.add_document("Title", "body");

    index.remove_document(doc);

    EXPECT_EQ(index.title_length(doc), 0u);
    EXPECT_EQ(index.title_length(99), 0u);  // unknown id
}

// ── Phrases ─────────────────────────────────────────────────────────────────

TEST(InvertedIndex, APhraseNeedsItsWordsNextToEachOtherInOrder) {
    InvertedIndex index;
    const DocId together = index.add_document("Binary search halves the range");
    const DocId apart = index.add_document("Binary trees make search fast");
    const DocId reversed = index.add_document("Search binary data");

    // All three contain both words...
    EXPECT_EQ(index.match_all("binary search"), (Ids{together, apart, reversed}));
    // ...but only one has them as a phrase.
    EXPECT_EQ(index.match_phrase("binary search"), (Ids{together}));
    EXPECT_EQ(index.match_phrase("search binary"), (Ids{reversed}));
}

TEST(InvertedIndex, APhraseMayBeAnywhereAndMoreThanOnce) {
    InvertedIndex index;
    // "binary" at 0 and 3; only the second is followed by "search".
    const DocId doc = index.add_document("binary trees and binary search, again binary search");

    EXPECT_EQ(index.match_phrase("binary search"), (Ids{doc}));
}

TEST(InvertedIndex, PhrasesAreFoldedAndIgnorePunctuation) {
    InvertedIndex index;
    const DocId doc = index.add_document("Bakı, şəhər mərkəzi: park");

    EXPECT_EQ(index.match_phrase("seher MERKEZI"), (Ids{doc}));
    EXPECT_EQ(index.match_phrase("baki seher merkezi park"), (Ids{doc}));
}

TEST(InvertedIndex, RepeatedWordsInAPhraseCount) {
    InvertedIndex index;
    const DocId twice = index.add_document("new new york");
    index.add_document("new york");

    EXPECT_EQ(index.match_phrase("new new york"), (Ids{twice}));
}

TEST(InvertedIndex, OneWordPhrasesAndUnknownWords) {
    InvertedIndex index;
    const DocId doc = index.add_document("binary search");

    EXPECT_EQ(index.match_phrase("search"), (Ids{doc}));
    EXPECT_TRUE(index.match_phrase("binary tree").empty());
    EXPECT_TRUE(index.match_phrase("").empty());
    EXPECT_TRUE(index.match_phrase(" ... ").empty());
}

TEST(InvertedIndex, APhraseDoesNotRunFromTheTitleIntoTheBody) {
    InvertedIndex index;
    // Title ends with "binary", body starts with "search".
    index.add_document("Notes on binary", "search trees");
    const DocId inside = index.add_document("Notes", "binary search trees");

    EXPECT_EQ(index.match_phrase("binary search"), (Ids{inside}));
}

TEST(InvertedIndex, RemovedDocumentsDropOutOfPhraseMatches) {
    InvertedIndex index;
    const DocId a = index.add_document("binary search");
    const DocId b = index.add_document("binary search");

    index.remove_document(a);

    EXPECT_EQ(index.match_phrase("binary search"), (Ids{b}));
}

// ── Stems ───────────────────────────────────────────────────────────────────

TEST(InvertedIndex, WordsAreFiledUnderTheirStemsToo) {
    InvertedIndex index;
    const DocId a = index.add_document("indexing notes");
    const DocId b = index.add_document("two indexes");

    // Exact words stay separate...
    EXPECT_EQ(index.postings("indexing").size(), 1u);
    EXPECT_EQ(index.postings("indexes").size(), 1u);
    EXPECT_TRUE(index.postings("index").empty());
    // ...and meet under their stem, at the same positions.
    EXPECT_EQ(index.stem_postings("index"),
              (std::vector<Posting>{{.doc = a, .positions = {0}}, {.doc = b, .positions = {1}}}));
    EXPECT_EQ(index.document_length(a), 2u);  // stems add no words
}

TEST(InvertedIndex, StemsDoNotAppearInTheVocabulary) {
    InvertedIndex index;
    index.add_document("studies");

    std::vector<std::string> terms;
    index.for_each_term([&](std::string_view term, std::size_t) { terms.emplace_back(term); });

    EXPECT_EQ(terms, (std::vector<std::string>{"studies"}));  // not "studi"
    EXPECT_EQ(index.stem_postings("studi").size(), 1u);
}

TEST(InvertedIndex, RemovingADocumentRemovesItsStems) {
    InvertedIndex index;
    const DocId a = index.add_document("running");
    const DocId b = index.add_document("runs");

    index.remove_document(a);
    EXPECT_EQ(index.stem_postings("run").size(), 1u);
    index.remove_document(b);
    EXPECT_TRUE(index.stem_postings("run").empty());
}

TEST(InvertedIndex, KnowsWhichDocumentsLookAzerbaijani) {
    InvertedIndex index;
    const DocId az = index.add_document("Qeydlər", "Bakı gözəl şəhərdir, kitablar burada.");
    const DocId en = index.add_document("Notes", "Indexing notes about Şəhər and other places in the world.");

    EXPECT_TRUE(index.is_azerbaijani(az));
    EXPECT_FALSE(index.is_azerbaijani(en));
    // Plain a-z words of the Azerbaijani text get Azerbaijani stems too.
    EXPECT_EQ(index.stem_postings("kitab").size(), 1u);
}

TEST(InvertedIndex, SeveralStemsMergeIntoOneList) {
    InvertedIndex index;
    const DocId a = index.add_document("indexing runs");  // stems index, run
    const DocId b = index.add_document("running");        // stem run

    const auto merged = index.stem_postings(std::vector<std::string>{"run", "index"});

    // One posting per document, positions of either stem, each once.
    EXPECT_EQ(merged, (std::vector<Posting>{{.doc = a, .positions = {0, 1}}, {.doc = b, .positions = {0}}}));
    EXPECT_TRUE(index.stem_postings(std::vector<std::string>{"nothing"}).empty());
}

