#include "search/text/normalizer.hpp"

#include <cstdlib>
#include <memory>
#include <stdexcept>

#include <utf8proc.h>

#include "utf8.hpp"

namespace search::text {

namespace {

// utf8proc_map returns memory allocated with C's malloc(), which must be
// released with free(). Wrapping it in a unique_ptr with free() as the
// deleter (RAII) means it is freed automatically, even if an exception is
// thrown later. No manual free() calls to forget.
struct FreeDeleter {
    void operator()(utf8proc_uint8_t* p) const { std::free(p); }
};
using CBuffer = std::unique_ptr<utf8proc_uint8_t, FreeDeleter>;

/// Step 1: Unicode canonical decomposition (NFD).
/// "ş" (1 code point) becomes "s" + U+0327 COMBINING CEDILLA (2 code points).
std::string decompose(std::string_view word) {
    utf8proc_uint8_t* raw = nullptr;
    const utf8proc_ssize_t size =
        utf8proc_map(reinterpret_cast<const utf8proc_uint8_t*>(word.data()),
                     static_cast<utf8proc_ssize_t>(word.size()), &raw,
                     static_cast<utf8proc_option_t>(UTF8PROC_DECOMPOSE | UTF8PROC_STABLE));
    CBuffer owned(raw);  // from here on, freed automatically

    if (size < 0) {
        throw std::invalid_argument(std::string("fold: not valid UTF-8: ") + utf8proc_errmsg(size));
    }
    return {reinterpret_cast<const char*>(owned.get()), static_cast<std::size_t>(size)};
}

/// Step 3 + 4 for one code point.
std::int32_t fold_letter(std::int32_t code_point) {
    switch (code_point) {
        // "ə" is a letter of its own in Unicode, not "e" + an accent, so
        // decomposition leaves it alone. Map it by hand.
        case 0x0259:  // ə
        case 0x018F:  // Ə
            return 'e';
        // Dotless "ı". Its capital "I" is plain ASCII and lowercases to "i".
        case 0x0131:  // ı
            return 'i';
        default:
            // Simple Unicode lowercase. It does not depend on the machine's
            // language settings, so results are the same on every server.
            return utf8proc_tolower(code_point);
    }
}

}  // namespace

std::string fold(std::string_view word) {
    const std::string decomposed = decompose(word);

    std::string folded;
    folded.reserve(decomposed.size());  // the result is never longer

    for (std::size_t offset = 0; offset < decomposed.size();) {
        const auto [code_point, byte_count] = utf8::decode_at(decomposed, offset);
        offset += byte_count;

        // Step 2: drop the accents split off in step 1.
        if (code_point < 0 || utf8::is_combining_mark(code_point)) {
            continue;
        }
        utf8::append(folded, fold_letter(code_point));
    }
    return folded;
}

}  // namespace search::text
