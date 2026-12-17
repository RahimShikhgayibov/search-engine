// The Azerbaijani test set: which forms must find each other, and which
// words must never be cut or mixed up.

#include "search/text/azerbaijani_stemmer.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "search/text/normalizer.hpp"

using search::text::fold;
using search::text::stem_azerbaijani;

namespace {

using Stems = std::vector<std::string>;

/// Stems of a word as written (folded first, like the index does).
Stems stems(const std::string& word) { return stem_azerbaijani(fold(word)); }

/// Do two words share a stem (= would one find the other)?
bool meet(const std::string& a, const std::string& b) {
    const Stems x = stems(a);
    const Stems y = stems(b);
    return std::ranges::any_of(x, [&](const std::string& s) { return std::ranges::find(y, s) != y.end(); });
}

void expect_family(const std::string& base, const std::vector<std::string>& forms) {
    for (const std::string& form : forms) {
        EXPECT_TRUE(meet(base, form)) << base << " should find " << form << " (stems of " << form << ": "
                                      << ::testing::PrintToString(stems(form)) << ")";
    }
}

}  // namespace

// ── Forms that must find each other ─────────────────────────────────────────

TEST(AzerbaijaniStemmer, TheFormsOfShaharMeet) {
    // The example from the plan: şəhər / şəhərdə / şəhərlər / şəhərdir.
    expect_family("şəhər", {"şəhərdə", "şəhərlər", "şəhərdir", "şəhərin", "şəhərdən", "şəhərlərdə", "şəhərlərdən",
                            "şəhərdəki", "şəhəri", "şəhərini", "şəhərinin", "şəhərində", "şəhərindən", "şəhərə",
                            "şəhərimiz", "şəhərlərimiz", "şəhərlərdir", "şəhərləri"});
    EXPECT_EQ(stems("şəhərlərimizdədir"), (Stems{"seher"}));  // plural + our + in + is
}

TEST(AzerbaijaniStemmer, TheFormsOfKitabMeet) {
    expect_family("kitab", {"kitablar", "kitabda", "kitabdan", "kitabın", "kitabı", "kitabım", "kitabımız",
                            "kitabınız", "kitabdır", "kitabları", "kitablarda", "kitabdakı", "kitabında"});
}

TEST(AzerbaijaniStemmer, WordsEndingInAVowelUseTheirOwnEndings) {
    // After a vowel Azerbaijani adds a consonant: -nın, -nı, -ya, -sı, -mız.
    expect_family("Bakı", {"Bakıda", "Bakıdan", "Bakının", "Bakını", "Bakıya", "Bakıdakı"});
    expect_family("ailə", {"ailələr", "ailədə", "ailənin", "ailəsi", "ailəmiz", "ailəyə"});
}

TEST(AzerbaijaniStemmer, ShortRootsMeetThroughClearEndings) {
    // -lər, -də, -dən, -dir are clear enough to leave a two-letter root.
    expect_family("ev", {"evlər", "evdə", "evdən", "evdir"});
    expect_family("iş", {"işlər", "işdə"});
    expect_family("dərs", {"dərslər", "dərsdə", "dərsin", "dərsdir"});
}

TEST(AzerbaijaniStemmer, DiacriticsDontMatter) {
    // Folding first: typed without ə, ş... gives the same stems.
    EXPECT_EQ(stems("seherde"), stems("şəhərdə"));
    EXPECT_EQ(stems("SƏHƏRLƏR"), stems("seherler"));
}

// ── Words that must not be damaged ──────────────────────────────────────────

TEST(AzerbaijaniStemmer, ShortAndLookalikeWordsStayWhole) {
    for (const char* word : {"alma", "gəlin", "ana", "ata", "ilan", "qadın", "dərin", "bütün", "qanun", "lazım",
                             "mühüm", "hakim", "alim", "qayda", "fayda", "ifadə", "iradə", "meydan", "vicdan",
                             "bədən", "dollar", "müdir", "nadir", "dəniz", "təmiz", "yeni", "kitab", "dərs"}) {
        EXPECT_EQ(stems(word), (Stems{fold(word)})) << word;
    }
}

TEST(AzerbaijaniStemmer, HomonymsDontMeet) {
    EXPECT_FALSE(meet("gəlin", "gəl"));     // bride / come
    EXPECT_FALSE(meet("alma", "almaq"));    // apple / to take
    EXPECT_FALSE(meet("qanun", "qan"));     // law / blood
    EXPECT_FALSE(meet("meydan", "mey"));    // square / wine
    EXPECT_FALSE(meet("meydanda", "mey"));  // ...in any form
    EXPECT_FALSE(meet("qayda", "qay"));
    EXPECT_FALSE(meet("ifadə", "ifa"));     // expression / performance
    EXPECT_FALSE(meet("onda", "on"));       // in it / ten
    EXPECT_FALSE(meet("onlar", "on"));      // they / ten
    EXPECT_FALSE(meet("dollar", "dol"));
}

TEST(AzerbaijaniStemmer, LookalikesStillMeetTheirOwnForms) {
    expect_family("meydan", {"meydanda", "meydanlar", "meydandan", "meydandır"});
    expect_family("qayda", {"qaydalar", "qaydada", "qaydanın"});
    expect_family("alma", {"almalar", "almada"});
    expect_family("gəlin", {"gəlinlər", "gəlində"});
}

// ── Endings that may be part of the word: both readings ─────────────────────

TEST(AzerbaijaniStemmer, UnsureEndingsKeepBothReadings) {
    // -ı in "kitabı" is an ending...
    EXPECT_EQ(stems("kitabı"), (Stems{"kitab", "kitabi"}));
    // ...but in "ərazi" (territory) it belongs to the word. Keeping both
    // readings on both sides makes every form of ərazi meet anyway.
    expect_family("ərazi", {"ərazilər", "ərazidə", "ərazinin"});
    expect_family("qonşu", {"qonşular", "qonşuda", "qonşunun"});
    expect_family("forma", {"formada", "formalar"});  // -a here is not "to"
    expect_family("məzmun", {"məzmunu", "məzmunda"});
}

TEST(AzerbaijaniStemmer, FoldedLookalikeEndingsKeepEveryReading) {
    // Folded, Azərbaycan+ın and "Azərbayca"+nın look the same: the right
    // reading must be among the stems.
    expect_family("Azərbaycan", {"Azərbaycanın", "Azərbaycanda", "Azərbaycanı"});
    expect_family("insan", {"insanı", "insanın", "insanlar"});
    expect_family("nəfəs", {"nəfəsi", "nəfəsin"});
    expect_family("siyasi", {"siyasilər"});
    expect_family("respublika", {"respublikası", "respublikalar"});
}

TEST(AzerbaijaniStemmer, OnlyPlainLettersAreStemmed) {
    EXPECT_EQ(stem_azerbaijani("bm25"), (Stems{"bm25"}));
    EXPECT_EQ(stem_azerbaijani(""), (Stems{""}));
}
