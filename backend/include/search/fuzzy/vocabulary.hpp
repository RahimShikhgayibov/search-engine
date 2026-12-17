#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace search::fuzzy {

/// Every known word in a trie (prefix tree), for two jobs:
///
///   1. Autocomplete: walk down the letters typed so far ("fu"), then list
///      the words below that point ("fuzzy", "function", ...).
///   2. Typo-tolerant lookup: find all words within N edits of "fuzy"
///      without comparing it to every word one by one.
///
/// A trie stores shared beginnings once:
///
///   (root) ─ f ─ u ─ z ─ z ─ y*         * = a word ends here
///                  └ n ─ c ─ t ─ i ─ o ─ n*
///
/// Words are folded terms (as in the index), with their document frequency
/// so the most common words come first.
class Vocabulary {
public:
    struct Entry {
        std::string term;
        std::size_t document_frequency = 0;
        std::size_t distance = 0;  ///< edits from the searched word (fuzzy only)
        bool operator==(const Entry&) const = default;
    };

    /// Adds a word (or updates its frequency).
    void add(std::string_view term, std::size_t document_frequency);

    [[nodiscard]] std::size_t size() const { return words_; }
    [[nodiscard]] bool contains(std::string_view term) const;

    /// Words starting with `prefix`, most frequent first, then shorter,
    /// then alphabetical. At most `limit`.
    [[nodiscard]] std::vector<Entry> complete(std::string_view prefix, std::size_t limit) const;

    /// Words within `max_distance` edits of `word` (Damerau-Levenshtein: a
    /// swap of two neighbouring letters is one edit), closest first, then most
    /// frequent, then alphabetical. At most `limit`.
    [[nodiscard]] std::vector<Entry> within(std::string_view word, std::size_t max_distance, std::size_t limit) const;

private:
    struct Node {
        /// (letter, child node index), kept sorted by letter.
        std::vector<std::pair<char32_t, std::size_t>> children;
        std::size_t document_frequency = 0;
        bool is_word = false;
    };

    std::size_t child(std::size_t node, char32_t letter) const;  ///< 0 = none

    std::vector<Node> nodes_{Node{}};  // nodes_[0] is the root; indexes instead of pointers
    std::size_t words_ = 0;
};

}  // namespace search::fuzzy
