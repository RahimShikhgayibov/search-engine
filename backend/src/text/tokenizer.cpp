#include "search/text/tokenizer.hpp"

#include "search/text/normalizer.hpp"
#include "utf8.hpp"

namespace search::text {

std::vector<Token> tokenize(std::string_view text) {
    std::vector<Token> tokens;
    std::size_t position = 0;
    std::size_t offset = 0;  // in bytes

    while (offset < text.size()) {
        // Skip anything that can't start a word (spaces, punctuation,
        // emoji, invalid bytes).
        const auto first = utf8::decode_at(text, offset);
        if (first.code_point < 0 || !utf8::is_letter_or_digit(first.code_point)) {
            offset += first.byte_count;
            continue;
        }

        // Read the whole word: letters, digits and the accent marks that
        // belong to them.
        const std::size_t start = offset;
        offset += first.byte_count;
        while (offset < text.size()) {
            const auto next = utf8::decode_at(text, offset);
            const bool continues_word = next.code_point >= 0 && (utf8::is_letter_or_digit(next.code_point) ||
                                                                 utf8::is_combining_mark(next.code_point));
            if (!continues_word) {
                break;
            }
            offset += next.byte_count;
        }

        // string_view: a window onto `text`, no copy. Only the folded term
        // is a new string.
        const std::string_view word = text.substr(start, offset - start);
        tokens.push_back(Token{
            .term = fold(word),
            .position = position,
            .start = start,
            .length = word.size(),
        });
        ++position;
    }

    return tokens;
}

}  // namespace search::text
