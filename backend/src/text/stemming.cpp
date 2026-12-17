#include "search/text/stemming.hpp"

#include <array>

#include "search/text/english_stemmer.hpp"

namespace search::text {

bool has_azerbaijani_letter(std::string_view surface) {
    // UTF-8 bytes of ə Ə ı İ ğ Ğ ş Ş ç Ç ö Ö ü Ü.
    static constexpr std::array<std::string_view, 14> kLetters = {
        "\xC9\x99", "\xC6\x8F", "\xC4\xB1", "\xC4\xB0", "\xC4\x9F", "\xC4\x9E", "\xC5\x9F",
        "\xC5\x9E", "\xC3\xA7", "\xC3\x87", "\xC3\xB6", "\xC3\x96", "\xC3\xBC", "\xC3\x9C",
    };
    for (std::string_view letter : kLetters) {
        if (surface.find(letter) != std::string_view::npos) return true;
    }
    return false;
}

std::vector<std::string> word_stems(std::string_view surface, std::string_view term) {
    if (term.empty() || has_azerbaijani_letter(surface)) return {};
    for (char c : term) {
        if (c < 'a' || c > 'z') return {};  // digits, codes, other scripts
    }
    return {stem_english(term)};
}

}  // namespace search::text
