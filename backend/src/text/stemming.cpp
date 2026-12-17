#include "search/text/stemming.hpp"

#include <algorithm>
#include <array>

#include "search/text/azerbaijani_stemmer.hpp"
#include "search/text/english_stemmer.hpp"

namespace search::text {

namespace {

bool is_plain(std::string_view term) {
    return !term.empty() && std::ranges::all_of(term, [](char c) { return c >= 'a' && c <= 'z'; });
}

void add_unique(std::vector<std::string>& stems, std::string stem) {
    if (std::ranges::find(stems, stem) == stems.end()) stems.push_back(std::move(stem));
}

std::vector<std::string> stems(std::string_view surface, std::string_view term, bool english, bool azerbaijani) {
    // Folded Azerbaijani words are plain a-z too ("şəhərdə" -> "seherde");
    // anything else (digits, codes, other scripts) is not stemmed.
    if (!is_plain(term)) return {};
    std::vector<std::string> out;
    const bool az_letters = has_azerbaijani_letter(surface);
    if (azerbaijani || az_letters) {
        for (std::string& stem : stem_azerbaijani(term)) add_unique(out, std::move(stem));
    }
    if (english && !az_letters) add_unique(out, stem_english(term));
    return out;
}

}  // namespace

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

bool looks_azerbaijani(std::size_t words, std::size_t words_with_azerbaijani_letters) {
    return words_with_azerbaijani_letters > 0 && words_with_azerbaijani_letters * 10 >= words;
}

std::vector<std::string> word_stems(std::string_view surface, std::string_view term, bool azerbaijani_text) {
    // English text: English stems (and Azerbaijani ones for words with
    // Azerbaijani letters, e.g. a quoted name). Azerbaijani text: plain
    // words may be either language, so both.
    return stems(surface, term, /*english=*/true, /*azerbaijani=*/azerbaijani_text);
}

std::vector<std::string> query_stems(std::string_view surface, std::string_view term) {
    return stems(surface, term, /*english=*/true, /*azerbaijani=*/true);
}

}  // namespace search::text
