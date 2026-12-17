#include "search/ranking/bm25.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

#include "search/text/tokenizer.hpp"

namespace search::ranking {

namespace {

/// The distinct folded terms of the query, in the order typed.
std::vector<std::string> query_terms(std::string_view query) {
    std::vector<std::string> terms;
    std::unordered_set<std::string> seen;
    for (const text::Token& token : text::tokenize(query)) {
        if (seen.insert(token.term).second) {
            terms.push_back(token.term);
        }
    }
    return terms;
}

/// Best first; equal scores by doc id, so results never shuffle.
bool better(const ScoredDocument& a, const ScoredDocument& b) {
    if (a.score != b.score) {
        return a.score > b.score;
    }
    return a.doc < b.doc;
}

}  // namespace

Bm25Ranker::Bm25Ranker(const index::InvertedIndex& index, Bm25Params params) : index_(index), params_(params) {}

double Bm25Ranker::idf(std::string_view term) const { return idf_for(index_.document_frequency(term)); }

double Bm25Ranker::idf_for(std::size_t document_frequency) const {
    const auto df = static_cast<double>(document_frequency);
    if (df == 0.0) {
        return 0.0;
    }
    const auto n = static_cast<double>(index_.document_count());
    // The "1 +" keeps idf positive even for a word in every document
    // (the original formula could go negative and punish common words).
    return std::log(1.0 + (n - df + 0.5) / (df + 0.5));
}

std::vector<ScoredDocument> Bm25Ranker::rank(std::string_view query, std::size_t limit) const {
    std::vector<QueryTerm> terms;
    for (std::string& term : query_terms(query)) {
        terms.push_back(QueryTerm{.term = std::move(term), .weight = 1.0, .label = {}, .stem = false, .stems = {}});
    }
    return rank_terms(terms, limit);
}

std::vector<ScoredDocument> Bm25Ranker::rank_terms(const std::vector<QueryTerm>& terms, std::size_t limit) const {
    const double average_length = index_.average_document_length();
    if (average_length == 0.0 || limit == 0) {
        return {};
    }

    // "Term at a time": walk each query term's posting list once and add its
    // part to every document on it. The map collects scores per document.
    std::unordered_map<index::DocId, ScoredDocument> scores;

    for (const QueryTerm& query_term : terms) {
        const std::string& term = query_term.term;
        std::vector<index::Posting> merged;  // only filled for stems
        if (query_term.stem) merged = index_.stem_postings(query_term.stems.empty() ? std::vector{term} : query_term.stems);
        const auto& postings = query_term.stem ? merged : index_.postings(term);
        if (postings.empty()) {
            continue;  // unknown word: adds nothing
        }
        // df = one posting per document. Same for every document: compute once.
        const double term_idf = idf_for(postings.size());

        for (const index::Posting& posting : postings) {
            const auto tf = static_cast<double>(posting.term_frequency());
            const auto length = static_cast<double>(index_.document_length(posting.doc));

            // 1 when the document has average length, < 1 when shorter
            // (match counts more), > 1 when longer (counts less).
            const double length_norm = 1.0 - params_.b + params_.b * (length / average_length);
            const double value =
                query_term.weight * term_idf * (tf * (params_.k1 + 1.0)) / (tf + params_.k1 * length_norm);

            ScoredDocument& scored = scores[posting.doc];
            scored.doc = posting.doc;
            scored.score += value;
            scored.contributions.push_back(TermContribution{
                .term = term,
                .label = query_term.label.empty() ? term : query_term.label,
                .tf = static_cast<std::uint32_t>(posting.term_frequency()),
                .idf = term_idf,
                .weight = query_term.weight,
                .value = value,
                .in_title = false,
            });

            // Title boost. The title's words have the smallest positions
            // (see InvertedIndex::add_document), so the term is in the title
            // exactly when its first position is below the title's length.
            const std::uint32_t title_length = index_.title_length(posting.doc);
            if (params_.title_boost > 0.0 && posting.positions.front() < title_length) {
                const auto in_title = std::ranges::count_if(posting.positions,
                                                            [&](std::uint32_t p) { return p < title_length; });
                const double bonus = query_term.weight * term_idf * params_.title_boost;
                scored.score += bonus;
                scored.contributions.push_back(TermContribution{
                    .term = term,
                    .label = query_term.label.empty() ? term : query_term.label,
                    .tf = static_cast<std::uint32_t>(in_title),
                    .idf = term_idf,
                    .weight = query_term.weight,
                    .value = bonus,
                    .in_title = true,
                });
            }
        }
    }

    std::vector<ScoredDocument> results;
    results.reserve(scores.size());
    for (auto& [doc, scored] : scores) {
        results.push_back(std::move(scored));
    }

    // Only the best `limit` need to be in order. partial_sort sorts just
    // those (about n·log(limit) work instead of n·log(n) for a full sort).
    if (limit < results.size()) {
        const auto middle = results.begin() + static_cast<std::ptrdiff_t>(limit);
        std::partial_sort(results.begin(), middle, results.end(), better);
        results.erase(middle, results.end());
    } else {
        std::sort(results.begin(), results.end(), better);
    }
    return results;
}

}  // namespace search::ranking
