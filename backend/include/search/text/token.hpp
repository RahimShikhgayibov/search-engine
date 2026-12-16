#pragma once

#include <cstddef>
#include <string>

namespace search::text {

/// One word found in a text.
///
/// Example: in "Bakı şəhəri" the second token is
///   term "seheri", position 1, start 6, length 9
///
/// Offsets are in BYTES of the original UTF-8 text, because that is what a
/// C++ string is: a sequence of bytes. Azerbaijani letters like "ş", "ə",
/// "ı" take 2 bytes each, so "şəhəri" is 6 letters but 9 bytes, and it
/// starts at byte 6 (not 5) because the "ı" in "Bakı" takes 2 bytes.
/// The API layer converts byte offsets to the character offsets the frontend
/// uses (see docs/api-contract.md, "highlights").
struct Token {
    /// The folded word that goes into the index: "seheri" for "şəhəri".
    /// Queries are folded the same way, so both sides meet in the middle.
    std::string term;

    /// Word number in the text: 0 for the first word, 1 for the second...
    /// Used later for phrase search ("binary search" = two words in a row).
    std::size_t position = 0;

    /// First byte of the word in the original text.
    std::size_t start = 0;

    /// Number of bytes the word takes in the original text.
    std::size_t length = 0;

    /// One past the last byte, so text.substr(start, length) == text[start, end).
    [[nodiscard]] std::size_t end() const { return start + length; }

    /// Compare every field (C++20 generates this for us). Handy in tests.
    bool operator==(const Token&) const = default;
};

}  // namespace search::text
