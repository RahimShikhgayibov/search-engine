// A light, careful Azerbaijani stemmer.
//
// An Azerbaijani noun is built in a fixed order (endings in folded form):
//
//   stem + PLURAL + POSSESSIVE + CASE + "IS"
//   şəhər + lər   + imiz       + də   + dir   = şəhərlərimizdədir
//
// So endings are removed from the right, one slot at a time:
//   "is" (-dır) -> case (-da, -dan, -ın...) -> possessive (-ımız, -ı...) -> plural (-lar)
// with at most ONE ending per slot.
//
// Folding first (ı->i, ə->e, ü->u, ...) merges the vowel-harmony variants:
// -dır/-dir/-dur/-dür become just "dir" and "dur". Vowels after folding are
// a e i o u; every other letter is a consonant (y included).
//
// Each ending has rules:
//   min    letters that must stay (short roots like ev, su, iş are fine
//          after clear endings: evlər -> ev; but "alma" can't lose its "a")
//   after  what the letter before it must be: some endings only follow a
//          vowel (-nın: Bakının) or a consonant (-ın: kitabın)
//   sure   true:  it surely is an ending (removed);
//          false: it may be part of the word, or a shorter ending may be
//          meant: every reading is kept
//
// Within a slot, endings are tried longest first. Every one that fits gives
// a reading; a SURE one ends the search. If none was sure, "no ending in
// this slot" is a reading too. So "nəfəsi" gives nəfə (-si), nəfəs (-i)
// and nəfəsi: the right one is among them, and the same happens on the
// query side, so forms of one word always share a stem.

#include "search/text/azerbaijani_stemmer.hpp"

#include <algorithm>
#include <array>

namespace search::text {

namespace {

enum class After { any, vowel, consonant, i_or_u };

struct Ending {
    std::string_view text;
    std::size_t min;  // letters that must stay
    After after;
    bool sure;
};

bool is_vowel(char c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u'; }

// Longest first within each slot: the first ending that fits is used.
constexpr std::array<Ending, 2> kIs = {{
    {"dir", 2, After::any, true},  // -dır -dir   kitabdır, şəhərdir
    {"dur", 2, After::any, true},  // -dur -dür   doğrudur, böyükdür
}};

// (No "-nda" after a possessive, as in kitab-ı-n-da: "gəlində" is gəlin + -də,
// not gəl + -i-n-də. Removing just -da and then -ın in the possessive slot
// covers both: kitabında -> kitabın -> kitab.)
constexpr std::array<Ending, 14> kCase = {{
    {"daki", 2, After::any, true},     // -dakı -dəki  şəhərdəki
    {"deki", 2, After::any, true},
    {"dan", 2, After::any, true},      // ablative  evdən, kitabdan
    {"den", 2, After::any, true},
    // After folding, Bakı+nın and Azərbaycan+ın both end in "...nin":
    // unsure, so both readings are kept.
    {"nin", 3, After::vowel, false},   // genitive after a vowel  Bakının, ananın (not qa-nun)
    {"nun", 3, After::vowel, false},
    {"da", 2, After::any, true},       // locative  evdə, kitabda
    {"de", 2, After::any, true},
    {"ni", 3, After::vowel, false},    // accusative after a vowel  Bakını (but insan+ı)
    {"nu", 3, After::vowel, false},
    {"na", 3, After::i_or_u, false},   // dative after a possessive  evinə (Ukraina!)
    {"ne", 3, After::i_or_u, false},
    {"ya", 3, After::vowel, false},    // dative after a vowel  Bakıya (Asiya!)
    {"ye", 3, After::vowel, false},
}};

// Endings of one letter or two that are as often part of the word.
constexpr std::array<Ending, 4> kCaseShort = {{
    {"in", 4, After::consonant, false},  // genitive  kitabın (but gəlin, məzmun)
    {"un", 4, After::consonant, false},
    {"a", 4, After::consonant, false},   // dative  şəhərə (but forma, alma)
    {"e", 4, After::consonant, false},
}};

constexpr std::array<Ending, 16> kPossessive = {{
    {"imiz", 2, After::consonant, true},  // our   kitabımız
    {"umuz", 2, After::consonant, true},
    {"iniz", 2, After::consonant, true},  // your (plural)  kitabınız
    {"unuz", 2, After::consonant, true},
    {"miz", 2, After::vowel, true},       // after a vowel  ailəmiz
    {"muz", 2, After::vowel, true},
    {"niz", 2, After::vowel, true},
    {"nuz", 2, After::vowel, true},
    {"si", 3, After::vowel, false},       // his/her after a vowel  vəzifəsi (but nəfəs+i, siyasi)
    {"su", 3, After::vowel, false},
    {"in", 4, After::consonant, false},   // your; or his + n before a case: kitabın-da (but gəlin)
    {"un", 4, After::consonant, false},
    {"im", 4, After::consonant, false},   // my  kitabım (but hakim, alim)
    {"um", 4, After::consonant, false},
    {"i", 4, After::consonant, false},    // his/her, or "the" (accusative)  kitabı (but ərazi)
    {"u", 4, After::consonant, false},
}};

constexpr std::array<Ending, 2> kPlural = {{
    {"lar", 2, After::any, true},  // -lar -lər  kitablar, evlər
    {"ler", 2, After::any, true},
}};

/// Words that only look inflected, folded. Kept as they are, also when
/// they are what is left after removing endings (meydanda -> meydan stops).
bool is_kept(std::string_view word) {
    static constexpr std::array<std::string_view, 49> kKept = {
        // look like -da/-də, -dan/-dən
        "qayda", "fayda", "ifade", "irade", "sade", "zade", "vida", "seda", "meydan", "vicdan", "zindan", "nadan",
        "guldan", "camadan", "beden", "meden", "gerden",
        // look like -lar/-lər, -dır, -niz/-miz
        "dollar", "mudir", "nadir", "qadir", "deniz", "temiz", "semiz", "yeni",
        // the user's examples of words that must stay whole
        "alma", "gelin", "ana", "ata", "ilan",
        // pronouns: "onda" is "in it", not "on" (ten) + -da
        "onlar", "bunlar", "sunlar", "onun", "ona", "onu", "onda", "ondan", "bunun", "buna", "bunu", "bunda",
        "bundan", "menim", "senin", "bizim", "sizin", "hansi", "kimi",
    };
    return std::ranges::find(kKept, word) != kKept.end();
}

bool fits(std::string_view word, const Ending& ending) {
    if (!word.ends_with(ending.text)) return false;
    const std::size_t rest = word.size() - ending.text.size();
    if (rest < ending.min) return false;
    const char before = word[rest - 1];
    switch (ending.after) {
        case After::any: return true;
        case After::vowel: return is_vowel(before);
        case After::consonant: return !is_vowel(before);
        case After::i_or_u: return before == 'i' || before == 'u';
    }
    return false;
}

/// Removes endings slot by slot; unsure endings split the work into several
/// readings (see the top of the file).
void strip(std::string word, std::size_t slot, std::vector<std::string>& out) {
    static const std::array<std::vector<Ending>, 4> kSlots = {
        std::vector<Ending>(kIs.begin(), kIs.end()),
        [] {
            std::vector<Ending> all(kCase.begin(), kCase.end());
            all.insert(all.end(), kCaseShort.begin(), kCaseShort.end());
            return all;
        }(),
        std::vector<Ending>(kPossessive.begin(), kPossessive.end()),
        std::vector<Ending>(kPlural.begin(), kPlural.end()),
    };
    if (slot == kSlots.size() || is_kept(word)) {
        if (std::ranges::find(out, word) == out.end()) out.push_back(std::move(word));
        return;
    }
    for (const Ending& ending : kSlots[slot]) {
        if (!fits(word, ending)) continue;
        strip(word.substr(0, word.size() - ending.text.size()), slot + 1, out);  // reading: it is this ending
        if (ending.sure) return;                                                   // and surely nothing else
    }
    strip(std::move(word), slot + 1, out);  // reading: no ending in this slot
}

}  // namespace

std::vector<std::string> stem_azerbaijani(std::string_view folded) {
    if (folded.empty() || !std::ranges::all_of(folded, [](char c) { return c >= 'a' && c <= 'z'; })) {
        return {std::string(folded)};
    }
    std::vector<std::string> stems;
    strip(std::string(folded), 0, stems);
    return stems;
}

}  // namespace search::text
