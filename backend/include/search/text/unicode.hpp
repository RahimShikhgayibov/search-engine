#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace search::text {

/// Returns `bytes` as valid UTF-8: every byte sequence that is not valid
/// UTF-8 is replaced with "�" (U+FFFD). Files from disk or the web can be
/// broken; JSON (the API's format) must not be. Windows line endings
/// ("\r\n") also become "\n", a leading byte-order mark is dropped, and
/// other invisible control characters (like the form feed PDF readers put
/// between pages) become spaces, so they never show up as "" boxes.
[[nodiscard]] std::string sanitize_utf8(std::string_view bytes);

/// How many UTF-16 code units a valid UTF-8 string takes: the "length" a
/// JavaScript string would report. "ş" is 2 bytes but 1 unit; an emoji is
/// 4 bytes and 2 units.
///
/// The frontend counts highlight positions this way, the backend counts in
/// bytes, so a byte offset B becomes utf16_length(text.substr(0, B)).
[[nodiscard]] std::size_t utf16_length(std::string_view utf8);

/// Moves `offset` back to the start of the UTF-8 character it falls in,
/// so cutting a string there never splits a character in half.
[[nodiscard]] std::size_t align_to_char_start(std::string_view utf8, std::size_t offset);

/// The Unicode code points of a valid UTF-8 string ("şə" -> {U+015F, U+0259}).
/// Edit distance counts letters, not bytes, so it works on these.
[[nodiscard]] std::u32string to_code_points(std::string_view utf8);

/// The UTF-8 encoding of code points (the reverse of to_code_points).
[[nodiscard]] std::string from_code_points(std::u32string_view code_points);

/// Lowercase without folding: "Şəhər" -> "şəhər". Used to show words the
/// way people write them (suggestions, "Did you mean?").
[[nodiscard]] std::string lowercase(std::string_view utf8);

}  // namespace search::text
