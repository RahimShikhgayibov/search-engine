#include "search/fuzzy/vocabulary.hpp"

#include <algorithm>
#include <numeric>

#include "search/text/unicode.hpp"

namespace search::fuzzy {

namespace {

bool by_frequency(const Vocabulary::Entry& a, const Vocabulary::Entry& b) {
    if (a.document_frequency != b.document_frequency) return a.document_frequency > b.document_frequency;
    if (a.term.size() != b.term.size()) return a.term.size() < b.term.size();
    return a.term < b.term;
}

bool by_distance(const Vocabulary::Entry& a, const Vocabulary::Entry& b) {
    if (a.distance != b.distance) return a.distance < b.distance;
    if (a.document_frequency != b.document_frequency) return a.document_frequency > b.document_frequency;
    return a.term < b.term;
}

void keep_best(std::vector<Vocabulary::Entry>& entries, std::size_t limit,
               bool (*better)(const Vocabulary::Entry&, const Vocabulary::Entry&)) {
    if (entries.size() > limit) {
        std::partial_sort(entries.begin(), entries.begin() + static_cast<std::ptrdiff_t>(limit), entries.end(), better);
        entries.resize(limit);
    } else {
        std::sort(entries.begin(), entries.end(), better);
    }
}

}  // namespace

std::size_t Vocabulary::child(std::size_t node, char32_t letter) const {
    const auto& children = nodes_[node].children;
    const auto it = std::lower_bound(children.begin(), children.end(), letter,
                                     [](const auto& edge, char32_t c) { return edge.first < c; });
    return (it != children.end() && it->first == letter) ? it->second : 0;
}

void Vocabulary::add(std::string_view term, std::size_t document_frequency) {
    std::size_t node = 0;
    for (char32_t letter : text::to_code_points(term)) {
        std::size_t next = child(node, letter);
        if (next == 0) {
            next = nodes_.size();
            nodes_.push_back(Node{});  // may move nodes_: re-read `children` after this
            auto& children = nodes_[node].children;
            const auto it = std::lower_bound(children.begin(), children.end(), letter,
                                             [](const auto& edge, char32_t c) { return edge.first < c; });
            children.insert(it, {letter, next});
        }
        node = next;
    }
    if (!nodes_[node].is_word) ++words_;
    nodes_[node].is_word = true;
    nodes_[node].document_frequency = document_frequency;
}

bool Vocabulary::contains(std::string_view term) const {
    std::size_t node = 0;
    for (char32_t letter : text::to_code_points(term)) {
        node = child(node, letter);
        if (node == 0) return false;
    }
    return nodes_[node].is_word;
}

std::vector<Vocabulary::Entry> Vocabulary::complete(std::string_view prefix, std::size_t limit) const {
    if (limit == 0) return {};

    // 1. Walk down the typed letters.
    std::size_t start = 0;
    const std::u32string letters = text::to_code_points(prefix);
    for (char32_t letter : letters) {
        start = child(start, letter);
        if (start == 0) return {};  // no word starts like this
    }

    // 2. Collect every word below that point (depth-first, with our own
    //    stack instead of recursion, so a very long word can't overflow).
    std::vector<Entry> found;
    std::vector<std::pair<std::size_t, std::u32string>> stack{{start, letters}};
    while (!stack.empty()) {
        auto [node, word] = std::move(stack.back());
        stack.pop_back();
        if (nodes_[node].is_word) {
            found.push_back(Entry{.term = text::from_code_points(word),
                                  .document_frequency = nodes_[node].document_frequency,
                                  .distance = 0});
        }
        for (const auto& [letter, next] : nodes_[node].children) {
            stack.emplace_back(next, word + letter);
        }
    }

    keep_best(found, limit, by_frequency);
    return found;
}

std::vector<Vocabulary::Entry> Vocabulary::within(std::string_view word, std::size_t max_distance,
                                                  std::size_t limit) const {
    if (limit == 0) return {};
    const std::u32string target = text::to_code_points(word);

    // Edit distance against every word, but sharing the work along the trie:
    // each trie node gets one DP row (see levenshtein.cpp), computed from its
    // parent's row. All words below a node share that prefix, so its row is
    // computed once for all of them.
    //
    // The distance is Damerau-Levenshtein (a swap of two neighbouring letters
    // is one edit), which looks two rows back. So each frame also carries its
    // parent's row and its own last letter: for a child with letter c,
    //   word = ...p c   (p = frame's letter)   target = ...c p
    // is a swap, worth grandparent_row[j-2] + 1.
    //
    // Pruning: if the smallest number in a row is already > max_distance,
    // no word below this node can get closer (rows never shrink below their
    // minimum; a swap also costs at least the row above's minimum), so the
    // whole branch is skipped. That is what makes this fast.
    struct Frame {
        std::size_t node;
        std::u32string word;
        std::vector<std::size_t> row;
        std::vector<std::size_t> parent_row;  ///< empty at the root
    };
    std::vector<std::size_t> first_row(target.size() + 1);
    std::iota(first_row.begin(), first_row.end(), std::size_t{0});

    std::vector<Entry> found;
    std::vector<Frame> stack{{0, U"", std::move(first_row), {}}};
    while (!stack.empty()) {
        Frame frame = std::move(stack.back());
        stack.pop_back();

        for (const auto& [letter, next] : nodes_[frame.node].children) {
            std::vector<std::size_t> row(target.size() + 1);
            row[0] = frame.row[0] + 1;
            for (std::size_t j = 1; j <= target.size(); ++j) {
                const std::size_t replace = frame.row[j - 1] + (target[j - 1] == letter ? 0 : 1);
                row[j] = std::min({frame.row[j] + 1, row[j - 1] + 1, replace});
                const bool swapped = !frame.word.empty() && j > 1 && letter == target[j - 2] &&
                                     frame.word.back() == target[j - 1];
                if (swapped) {
                    row[j] = std::min(row[j], frame.parent_row[j - 2] + 1);
                }
            }

            std::u32string word_here = frame.word + letter;
            if (nodes_[next].is_word && row.back() <= max_distance) {
                found.push_back(Entry{.term = text::from_code_points(word_here),
                                      .document_frequency = nodes_[next].document_frequency,
                                      .distance = row.back()});
            }
            if (*std::min_element(row.begin(), row.end()) <= max_distance) {
                stack.push_back(Frame{next, std::move(word_here), std::move(row), frame.row});
            }
        }
    }

    keep_best(found, limit, by_distance);
    return found;
}

}  // namespace search::fuzzy
