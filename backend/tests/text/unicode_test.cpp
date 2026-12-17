#include "search/text/unicode.hpp"

#include <gtest/gtest.h>

#include <string>

using namespace search::text;

TEST(Unicode, SanitizeKeepsValidTextUnchanged) {
    EXPECT_EQ(sanitize_utf8("Şəhər 🙂"), "Şəhər 🙂");
}

TEST(Unicode, SanitizeReplacesBrokenBytes) {
    EXPECT_EQ(sanitize_utf8(std::string("a\xFF" "b")), "a\xEF\xBF\xBD" "b");
    // A cut-off "ş" (first byte only) at the end of a file.
    EXPECT_EQ(sanitize_utf8(std::string("ab\xC5")), "ab\xEF\xBF\xBD");
}

TEST(Unicode, SanitizeNormalizesLineEndingsAndDropsTheBom) {
    EXPECT_EQ(sanitize_utf8("\xEF\xBB\xBFone\r\ntwo\rthree"), "one\ntwo\nthree");
}

TEST(Unicode, Utf16LengthCountsLikeJavaScript) {
    EXPECT_EQ(utf16_length(""), 0u);
    EXPECT_EQ(utf16_length("abc"), 3u);
    EXPECT_EQ(utf16_length("şəhər"), 5u);  // 8 bytes, 5 letters
    EXPECT_EQ(utf16_length("🙂"), 2u);      // 4 bytes, one surrogate pair
}

TEST(Unicode, AlignToCharStartNeverSplitsALetter) {
    const std::string text = "aş";  // 'a' = byte 0, 'ş' = bytes 1..2
    EXPECT_EQ(align_to_char_start(text, 0), 0u);
    EXPECT_EQ(align_to_char_start(text, 1), 1u);
    EXPECT_EQ(align_to_char_start(text, 2), 1u);  // middle of 'ş' -> its start
    EXPECT_EQ(align_to_char_start(text, 99), text.size());
}

TEST(Unicode, SanitizeTurnsControlCharactersIntoSpaces) {
    // PDF text has a form feed (\f) at the end of every page.
    EXPECT_EQ(sanitize_utf8(std::string("page one\fpage two\x01\x7F")), "page one page two  ");
    EXPECT_EQ(sanitize_utf8("tabs\tand\nlines stay"), "tabs\tand\nlines stay");
}
