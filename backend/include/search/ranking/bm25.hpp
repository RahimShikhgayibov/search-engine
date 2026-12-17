#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "search/index/inverted_index.hpp"

namespace search::ranking {

/// BM25's two knobs. The defaults are the values most search engines use
/// (Lucene and Elasticsearch included).
struct Bm25Params {
    /// Saturation: how fast repeating a word stops adding score.
    /// 0 = only "contains or not" counts; bigger = repetitions count longer.
    double k1 = 1.2;

    /// Length normalization: 0 = document length is ignored,
    /// 1 = fully normalized. A match in a short note counts more than the
    /// same match in a long book.
    double b = 0.75;
};

/// How much one query term added to a document's score, with the numbers
/// behind it. The API turns these into the "Show scoring" panel.
struct TermContribution {
    std::string term;           ///< folded query term, e.g. "park"
    std::uint32_t tf = 0;       ///< times it appears in the document
    double idf = 0.0;           ///< how rare it is across all documents
    double value = 0.0;         ///< its share of the score
};

/// One search result before it is turned into JSON.
struct ScoredDocument {
    index::DocId doc = 0;
    double score = 0.0;  ///< sum of the contributions' values
    std::vector<TermContribution> contributions;
};

/// Orders matching documents by relevance with Okapi BM25, the ranking
/// function behind most search engines since the 1990s.
///
/// For each query term t and document d:
///
///   idf(t)      = ln(1 + (N - df + 0.5) / (df + 0.5))
///   part(t, d)  = idf(t) * tf * (k1 + 1) / (tf + k1 * (1 - b + b * len(d) / avglen))
///   score(d)    = sum of part(t, d) over the query terms d contains
///
///   N = documents in the index,  df = documents containing t,
///   tf = times t appears in d,   len(d) / avglen = d's length vs average.
///
/// A document matches when it contains at least one query term (OR);
/// documents containing more of the terms naturally score higher.
class Bm25Ranker {
public:
    /// Keeps a reference to the index: the ranker must not outlive it.
    explicit Bm25Ranker(const index::InvertedIndex& index, Bm25Params params = {});

    /// Matching documents, best first. Ties (equal scores) are ordered by
    /// doc id, so the same query always gives the same order.
    /// `limit` keeps only the best N, which is cheaper than sorting all.
    [[nodiscard]] std::vector<ScoredDocument> rank(std::string_view query,
                                                   std::size_t limit = std::numeric_limits<std::size_t>::max()) const;

    /// Inverse document frequency of a folded term (0 if it appears nowhere).
    [[nodiscard]] double idf(std::string_view term) const;

private:
    const index::InvertedIndex& index_;
    Bm25Params params_;
};

}  // namespace search::ranking
