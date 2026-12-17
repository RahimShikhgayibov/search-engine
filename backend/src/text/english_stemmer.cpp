// The Snowball English stemmer, step by step as in algorithms/english.sbl.
//
// Words are processed as ASCII strings. Two ideas from the definition:
//
//   R1, R2  "regions" at the end of the word. R1 starts after the first
//           consonant that follows a vowel; R2 is the same rule applied
//           again inside R1.  beautiful: b-e-a-u-t|i-f|u-l -> R1 = "iful",
//           R2 = "ul". Most suffixes are only removed when they lie inside
//           R1 or R2, so short words are left alone ("ring" keeps its "ing").
//   Y       a 'y' that acts as a consonant (at the start, or after a vowel,
//           "say", "yes") is written 'Y' while stemming, so it is not taken
//           for a vowel, and turned back into 'y' at the end.
//
// Each step looks for the LONGEST of its suffixes at the end of the word;
// if that one's condition fails, the step does nothing (it does not try a
// shorter suffix). This "longest match, then condition" rule matters and is
// why every step below first picks a suffix, then checks.

#include "search/text/english_stemmer.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <utility>

namespace search::text {

namespace {

bool is_vowel(char c) {  // 'Y' (a consonant y) is not a vowel
    return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y';
}
bool is_vowel_wxy(char c) { return is_vowel(c) || c == 'w' || c == 'x' || c == 'Y'; }
bool is_valid_li(char c) {  // letters before which "li" may be removed
    return std::string_view("cdeghkmnrt").find(c) != std::string_view::npos;
}
bool is_aeo(char c) { return c == 'a' || c == 'e' || c == 'o'; }

/// The longest of `suffixes` that `word` ends with, or nothing.
template <std::size_t N>
std::optional<std::string_view> longest_suffix(const std::string& word, const std::array<std::string_view, N>& suffixes) {
    std::optional<std::string_view> best;
    for (std::string_view s : suffixes) {
        if (word.ends_with(s) && (!best || s.size() > best->size())) best = s;
    }
    return best;
}

/// Replaces the last `length` letters with `with`.
void replace_end(std::string& word, std::size_t length, std::string_view with) {
    word.resize(word.size() - length);
    word += with;
}

struct Stemmer {
    std::string w;
    std::size_t p1 = 0;  // R1 = w[p1..]
    std::size_t p2 = 0;  // R2 = w[p2..]

    bool in_r1(std::size_t pos) const { return pos >= p1; }
    bool in_r2(std::size_t pos) const { return pos >= p2; }

    /// Does w[0..end) end in a "short syllable"?
    ///   consonant (not w, x, Y) + vowel + consonant at the end: "hop", "rap"
    ///   or vowel + consonant as the whole word: "at", "on"
    ///   or "past" (pasted/pasting -> paste)
    bool short_syllable(std::size_t end) const {
        if (end >= 3 && !is_vowel_wxy(w[end - 1]) && is_vowel(w[end - 2]) && !is_vowel(w[end - 3])) return true;
        if (end == 2 && !is_vowel(w[1]) && is_vowel(w[0])) return true;
        return std::string_view(w).substr(0, end).ends_with("past");
    }

    // prelude: drop a leading apostrophe; mark consonant y's as 'Y'.
    bool prelude() {
        bool y_found = false;
        if (!w.empty() && w.front() == '\'') w.erase(0, 1);
        if (!w.empty() && w.front() == 'y') {
            w.front() = 'Y';
            y_found = true;
        }
        for (std::size_t i = 1; i < w.size(); ++i) {
            if (w[i] == 'y' && is_vowel(w[i - 1])) {
                w[i] = 'Y';
                y_found = true;
            }
        }
        return y_found;
    }

    /// From `from`: just past the first vowel, then just past the next
    /// consonant. Nothing if the word ends first.
    std::optional<std::size_t> after_vowel_then_consonant(std::size_t from) const {
        std::size_t i = from;
        while (i < w.size() && !is_vowel(w[i])) ++i;
        if (i == w.size()) return std::nullopt;
        ++i;
        while (i < w.size() && is_vowel(w[i])) ++i;
        if (i == w.size()) return std::nullopt;
        return i + 1;
    }

    void mark_regions() {
        p1 = p2 = w.size();
        // Some prefixes end R1 early, so their families stem together
        // (general/generous/generic all keep "gener").
        static constexpr std::array<std::string_view, 9> kPrefixes = {
            "gener", "commun", "arsen", "past", "univers", "later", "emerg", "organ", "inter"};
        std::optional<std::size_t> r1;
        for (std::string_view prefix : kPrefixes) {
            if (w.starts_with(prefix) && (!r1 || prefix.size() > *r1)) r1 = prefix.size();
        }
        if (!r1) r1 = after_vowel_then_consonant(0);
        if (!r1) return;
        p1 = *r1;
        if (auto r2 = after_vowel_then_consonant(p1)) p2 = *r2;
    }

    // Step 1a: plurals and possessives ('s, sses, ies, s).
    void step_1a() {
        static constexpr std::array<std::string_view, 3> kApostrophes = {"'", "'s", "'s'"};
        if (auto s = longest_suffix(w, kApostrophes)) w.resize(w.size() - s->size());

        static constexpr std::array<std::string_view, 6> kSuffixes = {"sses", "ied", "ies", "s", "us", "ss"};
        const auto s = longest_suffix(w, kSuffixes);
        if (!s) return;
        const std::size_t pos = w.size() - s->size();
        if (*s == "sses") {
            replace_end(w, 4, "ss");
        } else if (*s == "ied" || *s == "ies") {
            replace_end(w, 3, pos >= 2 ? "i" : "ie");  // cries -> cri, ties -> tie
        } else if (*s == "s") {
            // Remove an s if there is a vowel before the letter before it:
            // gaps -> gap, but gas stays.
            for (std::size_t i = 0; i + 1 < pos; ++i) {
                if (is_vowel(w[i])) {
                    w.pop_back();
                    break;
                }
            }
        }  // "us", "ss": leave alone (bus, class)
    }

    // Step 1b: -eed, -ed, -ing (and -edly, -ingly).
    void step_1b() {
        static constexpr std::array<std::string_view, 6> kSuffixes = {"eed", "eedly", "ed", "edly", "ing", "ingly"};
        const auto s = longest_suffix(w, kSuffixes);
        if (!s) return;
        const std::size_t pos = w.size() - s->size();
        const std::string_view before = std::string_view(w).substr(0, pos);

        if (*s == "eed" || *s == "eedly") {
            // agreed -> agree; proceed/exceed/succeed stay as they are.
            if (in_r1(pos) && before != "proc" && before != "exc" && before != "succ") replace_end(w, s->size(), "ee");
            return;
        }
        if (*s == "ing") {
            // dying -> die, lying -> lie: one consonant + "ying".
            if (pos == 2 && w[1] == 'y' && !is_vowel(w[0])) {
                replace_end(w, 4, "ie");
                return;
            }
            // inning, outing, canning, herring, earring, evening stay.
            for (std::string_view keep : {"inn", "out", "cann", "herr", "earr", "even"}) {
                if (before == keep) return;
            }
        }

        // -ed, -edly, -ing, -ingly: removed if what is left has a vowel.
        bool has_vowel = false;
        for (char c : before) has_vowel = has_vowel || is_vowel(c);
        if (!has_vowel) return;  // "bed", "sing" keep their endings
        w.resize(pos);

        // Then tidy up the end of what is left.
        static constexpr std::array<std::string_view, 12> kEnds = {"at", "bl", "iz", "bb", "dd", "ff",
                                                                     "gg", "mm", "nn", "pp", "rr", "tt"};
        const auto end = longest_suffix(w, kEnds);
        if (end == "at" || end == "bl" || end == "iz") {
            w += 'e';  // luxuriat(ed) -> luxuriate, troubl(ed) -> trouble
        } else if (end) {
            // A double consonant loses one: hopp(ing) -> hop. Not for a
            // whole word like "add", "egg", "odd".
            if (!(w.size() == 3 && is_aeo(w[0]))) w.pop_back();
        } else if (w.size() == p1 && short_syllable(w.size())) {
            w += 'e';  // hop(ing) -> hope: a short word ending in a short syllable
        }
    }

    // Step 1c: a final y after a consonant (not the first letter) -> i.
    void step_1c() {
        const std::size_t n = w.size();
        if (n >= 3 && (w[n - 1] == 'y' || w[n - 1] == 'Y') && !is_vowel(w[n - 2])) w[n - 1] = 'i';
    }

    // Step 2: longer suffixes in R1, mapped to a shorter form.
    void step_2() {
        static constexpr std::array<std::pair<std::string_view, std::string_view>, 25> kRules = {{
            {"tional", "tion"}, {"enci", "ence"},   {"anci", "ance"},   {"abli", "able"},  {"entli", "ent"},
            {"izer", "ize"},    {"ization", "ize"}, {"ational", "ate"}, {"ation", "ate"},  {"ator", "ate"},
            {"alism", "al"},    {"aliti", "al"},    {"alli", "al"},     {"fulness", "ful"}, {"ousli", "ous"},
            {"ousness", "ous"}, {"iveness", "ive"}, {"iviti", "ive"},   {"biliti", "ble"}, {"bli", "ble"},
            {"ogist", "og"},    {"ogi", "og"},      {"fulli", "ful"},   {"lessli", "less"}, {"li", ""},
        }};
        apply_rules(kRules, [&](std::string_view suffix, std::size_t pos) {
            if (!in_r1(pos)) return false;
            if (suffix == "ogi") return pos >= 1 && w[pos - 1] == 'l';         // analogi -> analog
            if (suffix == "li") return pos >= 1 && is_valid_li(w[pos - 1]);  // fully: f-u-l stays
            return true;
        });
    }

    // Step 3: more suffixes in R1.
    void step_3() {
        static constexpr std::array<std::pair<std::string_view, std::string_view>, 9> kRules = {{
            {"tional", "tion"}, {"ational", "ate"}, {"alize", "al"}, {"icate", "ic"}, {"iciti", "ic"},
            {"ical", "ic"},     {"ful", ""},        {"ness", ""},    {"ative", ""},
        }};
        apply_rules(kRules, [&](std::string_view suffix, std::size_t pos) {
            if (!in_r1(pos)) return false;
            if (suffix == "ative") return in_r2(pos);
            return true;
        });
    }

    // Step 4: suffixes removed only in R2.
    void step_4() {
        static constexpr std::array<std::pair<std::string_view, std::string_view>, 18> kRules = {{
            {"al", ""},   {"ance", ""}, {"ence", ""}, {"er", ""},  {"ic", ""},  {"able", ""},
            {"ible", ""}, {"ant", ""},  {"ement", ""}, {"ment", ""}, {"ent", ""}, {"ism", ""},
            {"ate", ""},  {"iti", ""},  {"ous", ""},  {"ive", ""}, {"ize", ""}, {"ion", ""},
        }};
        apply_rules(kRules, [&](std::string_view suffix, std::size_t pos) {
            if (!in_r2(pos)) return false;
            if (suffix == "ion") return pos >= 1 && (w[pos - 1] == 's' || w[pos - 1] == 't');  // adoption -> adopt
            return true;
        });
    }

    // Step 5: a final e or l.
    void step_5() {
        if (w.empty()) return;
        const std::size_t pos = w.size() - 1;
        if (w.back() == 'e') {
            if (in_r2(pos) || (in_r1(pos) && !short_syllable(pos))) w.pop_back();
        } else if (w.back() == 'l') {
            if (in_r2(pos) && pos >= 1 && w[pos - 1] == 'l') w.pop_back();
        }
    }

    /// Finds the longest matching suffix of `rules`; if `allowed(suffix,
    /// start)` says yes, replaces it.
    template <std::size_t N, typename Allowed>
    void apply_rules(const std::array<std::pair<std::string_view, std::string_view>, N>& rules, Allowed allowed) {
        const std::pair<std::string_view, std::string_view>* best = nullptr;
        for (const auto& rule : rules) {
            if (w.ends_with(rule.first) && (!best || rule.first.size() > best->first.size())) {
                best = &rule;
            }
        }
        if (!best) return;
        const std::size_t pos = w.size() - best->first.size();
        if (allowed(best->first, pos)) replace_end(w, best->first.size(), best->second);
    }
};

/// Whole words with a fixed stem (exception1 in the definition).
std::optional<std::string_view> exception(std::string_view word) {
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 15> kWords = {{
        {"skis", "ski"},     {"skies", "sky"}, {"idly", "idl"},   {"gently", "gentl"}, {"ugly", "ugli"},
        {"early", "earli"},  {"only", "onli"}, {"singly", "singl"},
        // Not plurals or other forms: left as they are.
        {"sky", "sky"},      {"news", "news"}, {"howe", "howe"},  {"atlas", "atlas"},  {"cosmos", "cosmos"},
        {"bias", "bias"},    {"andes", "andes"},
    }};
    for (const auto& [from, to] : kWords) {
        if (word == from) return to;
    }
    return std::nullopt;
}

}  // namespace

std::string stem_english(std::string_view word) {
    for (char c : word) {
        if ((c < 'a' || c > 'z') && c != '\'') return std::string(word);  // not a plain English word
    }
    if (auto fixed = exception(word)) return std::string(*fixed);
    if (word.size() < 3) return std::string(word);  // too short to stem

    Stemmer s;
    s.w = word;
    const bool y_found = s.prelude();
    s.mark_regions();
    s.step_1a();
    s.step_1b();
    s.step_1c();
    s.step_2();
    s.step_3();
    s.step_4();
    s.step_5();
    if (y_found) {
        for (char& c : s.w) {
            if (c == 'Y') c = 'y';
        }
    }
    return s.w;
}

}  // namespace search::text
