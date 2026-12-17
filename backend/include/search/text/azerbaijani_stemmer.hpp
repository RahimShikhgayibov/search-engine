#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace search::text {

/// A light Azerbaijani stemmer: it removes only the most common endings
/// (plural, cases, possessives, the "-dır" of "is"), so the forms of a noun
/// meet:
///
///   şəhər, şəhərdə, şəhərlər, şəhərdir, şəhərdən, şəhərdəki,
///   şəhərlərimiz, şəhərində                      -> all have "seher"
///
/// It works on FOLDED words (search::text::fold: ə->e, ı->i, ş->s, ...),
/// the way the index stores them, and returns one or more stems:
///
///   - Endings that clearly are endings (-lar/-lər, -da/-də, -dan/-dən,
///     -dır, -nın, -ımız, ...) are removed.
///   - A short ending that may just as well be part of the word (-ı/-i,
///     -a/-ə, -ın/-in, -ım/-im) gives BOTH readings: "kitabı" -> {kitabi,
///     kitab}. Both sides of a search do this, so "ərazi" (territory, where
///     the -i belongs to the word) and "ərazilər" still find each other.
///   - Never too short a stem: what is left must keep at least 2-4 letters
///     depending on the ending, so "alma" (apple) never becomes "alm", and
///     "gəlin" (bride) never meets "gəl" (come).
///   - Words that only LOOK inflected (meydan, qayda, ifadə, müdir, dəniz,
///     onlar...) are kept as they are.
///
/// Input that is not a-z letters (digits, other scripts) is returned as is.
[[nodiscard]] std::vector<std::string> stem_azerbaijani(std::string_view folded);

}  // namespace search::text
