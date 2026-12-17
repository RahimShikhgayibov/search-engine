#include "search/index/inverted_index.hpp"

#include <algorithm>
#include <limits>
#include <map>
#include <stdexcept>
#include <unordered_set>

#include "search/text/stemming.hpp"
#include "search/text/tokenizer.hpp"
#include "search/text/unicode.hpp"

namespace search::index {

namespace {

/// Shared empty list, so postings() can return a reference even for
/// unknown terms (no allocation, no copying).
const std::vector<Posting> kNoPostings;

/// Finds the posting of `doc` in a list sorted by doc id (binary search).
std::vector<Posting>::iterator find_posting(std::vector<Posting>& list, DocId doc) {
    auto it = std::lower_bound(list.begin(), list.end(), doc,
                               [](const Posting& posting, DocId id) { return posting.doc < id; });
    return (it != list.end() && it->doc == doc) ? it : list.end();
}

/// AND of two sorted lists with two pointers: walk both at once and keep
/// what appears in both. O(a + b), no extra memory besides the result.
///
///   a: 1 3 5 8      b: 3 4 8 9      ->  3 8
std::vector<DocId> intersect(const std::vector<DocId>& a, const std::vector<DocId>& b) {
    std::vector<DocId> result;
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i] < b[j]) {
            ++i;
        } else if (b[j] < a[i]) {
            ++j;
        } else {
            result.push_back(a[i]);
            ++i;
            ++j;
        }
    }
    return result;
}

std::vector<DocId> doc_ids(const std::vector<Posting>& list) {
    std::vector<DocId> ids;
    ids.reserve(list.size());
    for (const Posting& posting : list) {
        ids.push_back(posting.doc);
    }
    return ids;
}

}  // namespace

DocId InvertedIndex::add_document(std::string_view text) { return add_document({}, text); }

DocId InvertedIndex::add_document(std::string_view title, std::string_view body) {
    if (documents_.size() >= std::numeric_limits<DocId>::max()) {
        throw std::length_error("InvertedIndex: too many documents");
    }
    const auto doc = static_cast<DocId>(documents_.size());

    const auto title_tokens = text::tokenize(title);
    const auto body_tokens = text::tokenize(body);

    // Which language? Decides which stemmers its words get (see
    // text::word_stems).
    std::size_t with_az_letters = 0;
    for (const auto* part : {&title_tokens, &body_tokens}) {
        const std::string_view text = part == &title_tokens ? title : body;
        for (const text::Token& token : *part) {
            if (text::has_azerbaijani_letter(text.substr(token.start, token.length))) ++with_az_letters;
        }
    }

    DocumentInfo info;
    info.alive = true;
    info.azerbaijani = text::looks_azerbaijani(title_tokens.size() + body_tokens.size(), with_az_letters);
    add_tokens(doc, info, title, title_tokens, 0);
    info.title_length = info.length;
    // The body starts one position after the title (see the header): a
    // phrase never spans the two.
    add_tokens(doc, info, body, body_tokens, info.title_length == 0 ? 0 : info.title_length + 1);

    total_length_ += info.length;
    documents_.push_back(std::move(info));
    ++live_documents_;
    return doc;
}

bool InvertedIndex::add_posting(std::vector<Posting>& list, DocId doc, std::uint32_t position) {
    // This document has the newest (largest) id, so if it already has a
    // posting here, it is the LAST one in the list. Checking the back is
    // enough: no search, and the list stays sorted.
    const bool first = list.empty() || list.back().doc != doc;
    if (first) list.push_back(Posting{.doc = doc, .positions = {}});
    // Tokens come in text order, so positions are appended ascending.
    list.back().positions.push_back(position);
    return first;
}

void InvertedIndex::add_tokens(DocId doc, DocumentInfo& info, std::string_view text,
                               const std::vector<text::Token>& tokens, std::uint32_t first_position) {
    info.length += static_cast<std::uint32_t>(tokens.size());

    for (const text::Token& token : tokens) {
        const auto position = first_position + static_cast<std::uint32_t>(token.position);
        const std::string_view surface = text.substr(token.start, token.length);

        std::vector<Posting>& list = postings_[token.term];
        if (list.empty()) {
            // A brand-new word: remember how it was written, for display.
            display_forms_.try_emplace(token.term, text::lowercase(surface));
        }
        if (add_posting(list, doc, position)) {
            info.terms.push_back(token.term);  // first time we see this term here
        }

        // The same occurrence, filed under its stem too (same position).
        for (std::string& stem : text::word_stems(surface, token.term, info.azerbaijani)) {
            if (add_posting(stem_postings_[stem], doc, position)) info.stems.push_back(std::move(stem));
        }
    }
}
bool InvertedIndex::is_azerbaijani(DocId doc) const {
    return doc < documents_.size() && documents_[doc].alive && documents_[doc].azerbaijani;
}

std::uint32_t InvertedIndex::title_length(DocId doc) const {
    if (doc >= documents_.size() || !documents_[doc].alive) {
        return 0;
    }
    return documents_[doc].title_length;
}

bool InvertedIndex::remove_document(DocId doc) {
    if (doc >= documents_.size() || !documents_[doc].alive) {
        return false;
    }
    DocumentInfo& info = documents_[doc];

    // Only the document's own terms need touching, not the whole index.
    for (const std::string& term : info.terms) {
        auto entry = postings_.find(term);
        if (entry == postings_.end()) {
            continue;
        }
        std::vector<Posting>& list = entry->second;
        if (auto it = find_posting(list, doc); it != list.end()) {
            list.erase(it);  // erase keeps the remaining list sorted
        }
        if (list.empty()) {
            display_forms_.erase(term);
            postings_.erase(entry);  // invariant: no empty posting lists
        }
    }

    for (const std::string& stem : info.stems) {
        auto entry = stem_postings_.find(stem);
        if (entry == stem_postings_.end()) continue;
        std::vector<Posting>& list = entry->second;
        if (auto it = find_posting(list, doc); it != list.end()) list.erase(it);
        if (list.empty()) stem_postings_.erase(entry);
    }

    total_length_ -= info.length;
    info = DocumentInfo{};  // frees its term list; alive = false
    --live_documents_;
    return true;
}

const std::vector<Posting>& InvertedIndex::postings(std::string_view term) const {
    // Thanks to StringHash + std::equal_to<>, find() takes the string_view
    // directly. A plain unordered_map<std::string, ...> would build a
    // temporary std::string on every lookup.
    auto entry = postings_.find(term);
    return entry == postings_.end() ? kNoPostings : entry->second;
}

const std::vector<Posting>& InvertedIndex::stem_postings(std::string_view stem) const {
    auto entry = stem_postings_.find(stem);
    return entry == stem_postings_.end() ? kNoPostings : entry->second;
}

std::vector<Posting> InvertedIndex::stem_postings(const std::vector<std::string>& stems) const {
    if (stems.size() == 1) return stem_postings(stems.front());
    // Merge by document (each list is sorted by doc), then union positions.
    std::map<DocId, std::vector<std::uint32_t>> merged;
    for (const std::string& stem : stems) {
        for (const Posting& posting : stem_postings(stem)) {
            auto& positions = merged[posting.doc];
            positions.insert(positions.end(), posting.positions.begin(), posting.positions.end());
        }
    }
    std::vector<Posting> out;
    out.reserve(merged.size());
    for (auto& [doc, positions] : merged) {
        std::sort(positions.begin(), positions.end());
        positions.erase(std::unique(positions.begin(), positions.end()), positions.end());
        out.push_back(Posting{.doc = doc, .positions = std::move(positions)});
    }
    return out;
}

std::vector<std::string> InvertedIndex::query_terms(std::string_view query) {
    std::vector<std::string> terms;
    std::unordered_set<std::string> seen;
    for (const text::Token& token : text::tokenize(query)) {
        // "search search" is the same as "search".
        if (seen.insert(token.term).second) {
            terms.push_back(token.term);
        }
    }
    return terms;
}

std::vector<DocId> InvertedIndex::match_all(std::string_view query) const {
    const std::vector<std::string> terms = query_terms(query);
    if (terms.empty()) {
        return {};
    }

    // Collect the posting lists and sort them shortest first. Intersecting
    // the rarest word first keeps the running result small, so every next
    // step is cheaper; and if any word is unknown, we stop at once.
    std::vector<const std::vector<Posting>*> lists;
    lists.reserve(terms.size());
    for (const std::string& term : terms) {
        const std::vector<Posting>& list = postings(term);
        if (list.empty()) {
            return {};  // one word appears nowhere: no document has them all
        }
        lists.push_back(&list);
    }
    std::sort(lists.begin(), lists.end(), [](const auto* a, const auto* b) { return a->size() < b->size(); });

    std::vector<DocId> result = doc_ids(*lists.front());
    for (std::size_t k = 1; k < lists.size() && !result.empty(); ++k) {
        result = intersect(result, doc_ids(*lists[k]));
    }
    return result;
}

std::vector<DocId> InvertedIndex::match_any(std::string_view query) const {
    std::vector<DocId> result;
    for (const std::string& term : query_terms(query)) {
        const std::vector<DocId> ids = doc_ids(postings(term));
        std::vector<DocId> merged;
        merged.reserve(result.size() + ids.size());
        // Both lists are sorted, so a merge (like in merge sort) gives a
        // sorted union; set_union also drops the duplicates.
        std::set_union(result.begin(), result.end(), ids.begin(), ids.end(), std::back_inserter(merged));
        result = std::move(merged);
    }
    return result;
}

std::vector<DocId> InvertedIndex::match_phrase(std::string_view phrase) const {
    std::vector<std::string> terms;
    for (const text::Token& token : text::tokenize(phrase)) {
        terms.push_back(token.term);  // no de-duplication: order and repeats matter
    }
    return match_phrase(terms);
}

std::vector<DocId> InvertedIndex::match_phrase(const std::vector<std::string>& terms) const {
    if (terms.empty()) {
        return {};
    }

    // 1. Documents that contain every word at all (the AND from match_all),
    //    rarest word first. Only these can contain the phrase.
    std::vector<const std::vector<Posting>*> lists;  // lists[i] belongs to terms[i]
    for (const std::string& term : terms) {
        const std::vector<Posting>& list = postings(term);
        if (list.empty()) {
            return {};
        }
        lists.push_back(&list);
    }
    std::vector<const std::vector<Posting>*> by_size = lists;
    std::sort(by_size.begin(), by_size.end(), [](const auto* a, const auto* b) { return a->size() < b->size(); });
    std::vector<DocId> candidates = doc_ids(*by_size.front());
    for (std::size_t k = 1; k < by_size.size() && !candidates.empty(); ++k) {
        candidates = intersect(candidates, doc_ids(*by_size[k]));
    }

    // 2. In each candidate, try every place the first word appears: word i
    //    of the phrase must then be at position p + i. Positions are sorted,
    //    so each check is a binary search.
    auto posting_of = [](const std::vector<Posting>& list, DocId doc) -> const Posting& {
        return *std::lower_bound(list.begin(), list.end(), doc,
                                 [](const Posting& posting, DocId id) { return posting.doc < id; });
    };
    std::vector<DocId> result;
    for (const DocId doc : candidates) {
        std::vector<const std::vector<std::uint32_t>*> positions;
        for (const auto* list : lists) {
            positions.push_back(&posting_of(*list, doc).positions);  // present: doc is in every list
        }
        const bool found = std::ranges::any_of(*positions.front(), [&](std::uint32_t start) {
            for (std::size_t i = 1; i < positions.size(); ++i) {
                const auto wanted = start + static_cast<std::uint32_t>(i);
                if (!std::binary_search(positions[i]->begin(), positions[i]->end(), wanted)) return false;
            }
            return true;
        });
        if (found) {
            result.push_back(doc);
        }
    }
    return result;
}

void InvertedIndex::for_each_term(const std::function<void(std::string_view, std::size_t)>& visit) const {
    for (const auto& [term, list] : postings_) {
        visit(term, list.size());
    }
}

std::string_view InvertedIndex::display_form(std::string_view term) const {
    const auto it = display_forms_.find(term);
    return it == display_forms_.end() ? std::string_view{} : std::string_view(it->second);
}

double InvertedIndex::average_document_length() const {
    if (live_documents_ == 0) {
        return 0.0;
    }
    return static_cast<double>(total_length_) / static_cast<double>(live_documents_);
}

std::uint32_t InvertedIndex::document_length(DocId doc) const {
    if (doc >= documents_.size() || !documents_[doc].alive) {
        return 0;
    }
    return documents_[doc].length;
}

}  // namespace search::index
