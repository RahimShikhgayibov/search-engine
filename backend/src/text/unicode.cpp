#include "search/text/unicode.hpp"

#include "utf8.hpp"

namespace search::text {

std::string sanitize_utf8(std::string_view bytes) {
    // A UTF-8 file may start with the invisible "byte-order mark" EF BB BF.
    constexpr std::string_view kBom = "\xEF\xBB\xBF";
    if (bytes.starts_with(kBom)) {
        bytes.remove_prefix(kBom.size());
    }

    std::string out;
    out.reserve(bytes.size());
    for (std::size_t offset = 0; offset < bytes.size();) {
        const auto [code_point, byte_count] = utf8::decode_at(bytes, offset);
        if (code_point < 0) {
            out += "\xEF\xBF\xBD";  // U+FFFD REPLACEMENT CHARACTER "�"
        } else if (code_point == '\r') {
            // "\r\n" -> "\n"; a lone "\r" (old Mac files) -> "\n" too.
            if (offset + 1 >= bytes.size() || bytes[offset + 1] != '\n') {
                out += '\n';
            }
        } else if (code_point < 0x20 && code_point != '\n' && code_point != '\t') {
            out += ' ';  // form feed, vertical tab, NUL, ...: invisible, often shown as a box
        } else if (code_point == 0x7F) {
            out += ' ';  // DEL
        } else {
            out.append(bytes.substr(offset, byte_count));
        }
        offset += byte_count;
    }
    return out;
}

std::size_t utf16_length(std::string_view utf8) {
    std::size_t units = 0;
    for (std::size_t offset = 0; offset < utf8.size();) {
        const auto [code_point, byte_count] = utf8::decode_at(utf8, offset);
        // Code points above U+FFFF (emoji, rare scripts) need two UTF-16
        // units (a "surrogate pair"); everything else needs one.
        units += code_point > 0xFFFF ? 2 : 1;
        offset += byte_count;
    }
    return units;
}

std::size_t align_to_char_start(std::string_view utf8, std::size_t offset) {
    if (offset >= utf8.size()) {
        return utf8.size();
    }
    // Continuation bytes look like 10xxxxxx; a character starts elsewhere.
    while (offset > 0 && (static_cast<unsigned char>(utf8[offset]) & 0xC0) == 0x80) {
        --offset;
    }
    return offset;
}

std::u32string to_code_points(std::string_view utf8) {
    std::u32string out;
    out.reserve(utf8.size());
    for (std::size_t offset = 0; offset < utf8.size();) {
        const auto [code_point, byte_count] = utf8::decode_at(utf8, offset);
        out.push_back(code_point < 0 ? U'\uFFFD' : static_cast<char32_t>(code_point));
        offset += byte_count;
    }
    return out;
}

std::string from_code_points(std::u32string_view code_points) {
    std::string out;
    out.reserve(code_points.size());
    for (char32_t c : code_points) {
        utf8::append(out, static_cast<std::int32_t>(c));
    }
    return out;
}

std::string lowercase(std::string_view utf8) {
    std::string out;
    out.reserve(utf8.size());
    for (std::size_t offset = 0; offset < utf8.size();) {
        const auto [code_point, byte_count] = utf8::decode_at(utf8, offset);
        if (code_point >= 0) {
            utf8::append(out, utf8proc_tolower(code_point));
        }
        offset += byte_count;
    }
    return out;
}

}  // namespace search::text
