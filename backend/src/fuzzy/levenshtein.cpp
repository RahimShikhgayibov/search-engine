#include "search/fuzzy/levenshtein.hpp"

#include <algorithm>
#include <numeric>
#include <vector>

#include "search/text/unicode.hpp"

namespace search::fuzzy {

std::size_t levenshtein(std::u32string_view a, std::u32string_view b) {
    // row[j] = distance between the first i letters of a and the first j of b.
    // Only the previous row is needed to compute the next one, so one row
    // (plus a variable for the diagonal) is enough.
    //
    //        ""  s  e  a  r  c  h
    //   ""    0  1  2  3  4  5  6
    //   s     1  0  1  2  3  4  5
    //   e     2  1  0  1  2  3  4
    //   r     3  2  1  1  1  2  3      "ser" vs "sear": 1 (insert a)
    //   ...
    std::vector<std::size_t> row(b.size() + 1);
    std::iota(row.begin(), row.end(), std::size_t{0});  // turning "" into b[0..j) takes j inserts

    for (std::size_t i = 1; i <= a.size(); ++i) {
        std::size_t diagonal = row[0];  // row[i-1][j-1]
        row[0] = i;                     // turning a[0..i) into "" takes i deletes
        for (std::size_t j = 1; j <= b.size(); ++j) {
            const std::size_t above = row[j];  // row[i-1][j]
            const std::size_t replace = diagonal + (a[i - 1] == b[j - 1] ? 0 : 1);
            row[j] = std::min({above + 1,       // delete a[i-1]
                               row[j - 1] + 1,  // insert b[j-1]
                               replace});       // replace (or keep, if equal)
            diagonal = above;
        }
    }
    return row[b.size()];
}

std::size_t levenshtein(std::string_view a, std::string_view b) {
    return levenshtein(text::to_code_points(a), text::to_code_points(b));
}

std::size_t damerau_levenshtein(std::u32string_view a, std::u32string_view b) {
    // The same table as levenshtein, but a swap looks two rows back:
    //
    //   a = "...xy",  b = "...yx"  ->  d[i][j] can be d[i-2][j-2] + 1
    //
    // So we keep three rows: two_back (i-2), previous (i-1), current (i).
    std::vector<std::size_t> two_back(b.size() + 1);
    std::vector<std::size_t> previous(b.size() + 1);
    std::vector<std::size_t> current(b.size() + 1);
    std::iota(previous.begin(), previous.end(), std::size_t{0});

    for (std::size_t i = 1; i <= a.size(); ++i) {
        current[0] = i;
        for (std::size_t j = 1; j <= b.size(); ++j) {
            const std::size_t replace = previous[j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1);
            current[j] = std::min({previous[j] + 1,     // delete a[i-1]
                                   current[j - 1] + 1,  // insert b[j-1]
                                   replace});           // replace (or keep)
            const bool swapped = i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1];
            if (swapped) {
                current[j] = std::min(current[j], two_back[j - 2] + 1);  // swap the two letters
            }
        }
        // Shift the rows down by one: the oldest row's memory is reused.
        std::swap(two_back, previous);
        std::swap(previous, current);
    }
    return previous[b.size()];
}

std::size_t damerau_levenshtein(std::string_view a, std::string_view b) {
    return damerau_levenshtein(text::to_code_points(a), text::to_code_points(b));
}

std::size_t max_typos_for_length(std::size_t letters) {
    if (letters <= 2) return 0;
    if (letters <= 5) return 1;
    return 2;
}

}  // namespace search::fuzzy
