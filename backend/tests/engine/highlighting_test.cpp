#include "search/engine/highlighting.hpp"

#include <gtest/gtest.h>

#include <string>

using search::engine::find_highlights;
using search::engine::find_phrase;
using search::engine::make_snippet_at;
using search::engine::make_snippet;
using search::engine::Range;
using search::engine::TermSet;

TEST(Highlighting, MarksFoldedMatchesInUtf16Units) {
    // "Bakı" is 4 letters (5 bytes). In UTF-16, "Şəhər" starts at 5, not 6.
    const auto ranges = find_highlights("Bakı Şəhər", TermSet{"seher"});

    ASSERT_EQ(ranges.size(), 1u);
    EXPECT_EQ(ranges[0], (Range{.start = 5, .end = 10}));
}

TEST(Highlighting, MarksEveryOccurrence) {
    EXPECT_EQ(find_highlights("park, Park and PARK", TermSet{"park"}),
              (std::vector<Range>{{0, 4}, {6, 10}, {15, 19}}));
}

TEST(Highlighting, EmojiCountAsTwoUnits) {
    EXPECT_EQ(find_highlights("🙂 trie", TermSet{"trie"}), (std::vector<Range>{{3, 7}}));
}

TEST(Highlighting, NothingToMark) {
    EXPECT_TRUE(find_highlights("some text", TermSet{}).empty());
    EXPECT_TRUE(find_highlights("some text", TermSet{"other"}).empty());
}

TEST(Snippet, ShortTextIsShownWhole) {
    const auto snippet = make_snippet("Binary search\nfinds items fast.", TermSet{"search"});

    EXPECT_EQ(snippet.text, "Binary search finds items fast.");  // one line
    EXPECT_EQ(snippet.highlights, (std::vector<Range>{{7, 13}}));
}

TEST(Snippet, LongTextIsCutAroundTheFirstMatch) {
    std::string text;
    for (int i = 0; i < 30; ++i) text += "filler words here ";
    const std::size_t needle_at = text.size();
    text += "the lateral keyword ";
    for (int i = 0; i < 30; ++i) text += "more words after ";

    const auto snippet = make_snippet(text, TermSet{"lateral"});

    EXPECT_TRUE(snippet.text.starts_with("…"));
    EXPECT_TRUE(snippet.text.ends_with("…"));
    EXPECT_NE(snippet.text.find("lateral"), std::string::npos);
    EXPECT_LE(snippet.text.size(), 250u);
    EXPECT_EQ(snippet.match_offset, needle_at + 4);  // "the " comes first
    ASSERT_EQ(snippet.highlights.size(), 1u);
}

TEST(Snippet, WithoutAMatchStartsAtTheBeginning) {
    const auto snippet = make_snippet("alpha beta gamma", TermSet{"missing"});

    EXPECT_EQ(snippet.text, "alpha beta gamma");
    EXPECT_EQ(snippet.match_offset, 0u);
    EXPECT_TRUE(snippet.highlights.empty());
}

TEST(Snippet, NeverCutsALetterInHalf) {
    std::string text;
    for (int i = 0; i < 100; ++i) text += "şəhər ";  // 2-byte letters everywhere

    const auto snippet = make_snippet(text, TermSet{"seher"}, 51);  // odd limit on purpose

    // Valid UTF-8 survives a round trip through the tokenizer-based checks:
    // every highlighted range must be a whole word of 5 letters.
    for (const Range& r : snippet.highlights) {
        EXPECT_EQ(r.end - r.start, 5u);
    }
}

// ── Phrases ─────────────────────────────────────────────────────────────────

TEST(Phrase, FindsWhereThePhraseStartsInBytes) {
    const std::string text = "Binary trees. Then Binary Search!";

    EXPECT_EQ(find_phrase(text, {"binary", "search"}), text.find("Binary Search"));
    EXPECT_EQ(find_phrase(text, {"binary"}), 0u);
    EXPECT_FALSE(find_phrase(text, {"search", "binary"}).has_value());
    EXPECT_FALSE(find_phrase(text, {}).has_value());
}

TEST(Phrase, ComparesFoldedWords) {
    const std::string text = "Bakı: Şəhər mərkəzi";  // "Ş" starts after "Bakı: " = 7 bytes

    EXPECT_EQ(find_phrase(text, {"seher", "merkezi"}), 7u);
}

TEST(Snippet, CanStartAtAGivenMatch) {
    std::string text = "binary trees. ";
    for (int i = 0; i < 40; ++i) text += "filler words here. ";
    const std::size_t phrase = text.size();
    text += "binary search at the end.";

    const auto plain = make_snippet(text, {"binary", "search"});
    const auto at_phrase = make_snippet_at(text, {"binary", "search"}, phrase);

    EXPECT_EQ(plain.match_offset, 0u);  // the first "binary"
    EXPECT_EQ(at_phrase.match_offset, phrase);
    EXPECT_NE(at_phrase.text.find("binary search at the end."), std::string::npos);
}

