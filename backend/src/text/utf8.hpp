#pragma once

// Small private helpers around utf8proc, shared by normalizer.cpp and
// tokenizer.cpp. Not part of the public headers in include/.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include <utf8proc.h>

namespace search::text::utf8 {

/// One decoded character: its Unicode code point and how many bytes it took.
/// code_point is -1 when the bytes at that place are not valid UTF-8.
struct Decoded {
    std::int32_t code_point;
    std::size_t byte_count;
};

/// Reads the character that starts at text[offset].
/// For invalid bytes it returns {-1, 1}, so the caller can skip one byte
/// and carry on instead of getting stuck.
inline Decoded decode_at(std::string_view text, std::size_t offset) {
    utf8proc_int32_t code_point = -1;
    const auto* bytes = reinterpret_cast<const utf8proc_uint8_t*>(text.data() + offset);
    const auto remaining = static_cast<utf8proc_ssize_t>(text.size() - offset);

    const utf8proc_ssize_t read = utf8proc_iterate(bytes, remaining, &code_point);
    if (read <= 0) {
        return {-1, 1};
    }
    return {code_point, static_cast<std::size_t>(read)};
}

/// Appends one code point to `out` as UTF-8 (1 to 4 bytes).
inline void append(std::string& out, std::int32_t code_point) {
    utf8proc_uint8_t buffer[4];
    const utf8proc_ssize_t size = utf8proc_encode_char(code_point, buffer);
    out.append(reinterpret_cast<const char*>(buffer), static_cast<std::size_t>(size));
}

inline bool is_letter_or_digit(std::int32_t code_point) {
    switch (utf8proc_category(code_point)) {
        case UTF8PROC_CATEGORY_LU:  // uppercase letter
        case UTF8PROC_CATEGORY_LL:  // lowercase letter
        case UTF8PROC_CATEGORY_LT:  // titlecase letter
        case UTF8PROC_CATEGORY_LM:  // modifier letter
        case UTF8PROC_CATEGORY_LO:  // other letter (e.g. Chinese)
        case UTF8PROC_CATEGORY_ND:  // decimal digit
            return true;
        default:
            return false;
    }
}

/// Accent marks that attach to the letter before them.
inline bool is_combining_mark(std::int32_t code_point) {
    const utf8proc_category_t category = utf8proc_category(code_point);
    return category == UTF8PROC_CATEGORY_MN || category == UTF8PROC_CATEGORY_MC;
}

}  // namespace search::text::utf8
