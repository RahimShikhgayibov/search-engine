#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "search/text/token.hpp"

namespace search::index {

/// Internal number of a document inside the index: 0, 1, 2, ...
///
/// A 4-byte number instead of the document's real id (like "doc-1001") keeps
/// every posting small; with millions of postings that matters. Ids are
/// never reused, even after a document is removed.
using DocId = std::uint32_t;

/// "This term appears in this document, at these word positions."
///
/// Example: the term "seher" in "Şəhər mərkəzi, köhnə şəhər" is
///   { doc: 7, positions: {0, 3} }
struct Posting {
    DocId doc = 0;

    /// Word positions of the term in the document, ascending.
    /// positions.size() is the term frequency (tf) that ranking needs.
    std::vector<std::uint32_t> positions;

    [[nodiscard]] std::size_t term_frequency() const { return positions.size(); }

    bool operator==(const Posting&) const = default;
};

/// The core data structure of a search engine: for every term, the list of
/// documents that contain it. Like the index at the back of a book:
///
///   "seher"  -> doc 0 (positions 0, 3), doc 2 (position 5)
///   "park"   -> doc 0 (position 2)
///
/// A search looks a word up here instead of reading every document.
///
/// Invariants (what is always true, and what the methods rely on):
///   - each term's posting list is sorted by doc id, one posting per doc;
///   - each posting's positions are ascending;
///   - a term with no postings is not stored at all.
class InvertedIndex {
public:
    /// Tokenizes `text`, adds every word to the index and returns the new
    /// document's id. Documents get ids in increasing order, which is what
    /// keeps every posting list sorted without any sorting.
    DocId add_document(std::string_view text);

    /// Same, for a document with a title. The title's words come first
    /// (positions 0, 1, ...), the body's words after them, so the index can
    /// tell a title match from a body match with one comparison:
    ///
    ///   title "BM25 basics", body "Ranking with BM25"
    ///   bm25 -> positions {0, 5}     title_length = 2
    ///           0 < 2: in the title;  5 >= 2: in the body
    ///
    /// One position is skipped between the two, so a phrase can't start at
    /// the end of the title and go on in the body.
    DocId add_document(std::string_view title, std::string_view body);

    /// Does the document look Azerbaijani? Its plain a-z words then get
    /// Azerbaijani stems as well as English ones (text::word_stems).
    [[nodiscard]] bool is_azerbaijani(DocId doc) const;

    /// Number of title words of a document (0 if none, unknown or removed).
    /// A posting's term is in the title when positions.front() < this.
    [[nodiscard]] std::uint32_t title_length(DocId doc) const;

    /// Removes a document and all its postings. Returns false if the id is
    /// unknown or already removed.
    bool remove_document(DocId doc);

    /// The posting list of one term, or an empty list if the term is unknown.
    /// `term` must already be folded (see search::text::fold), e.g. "seher".
    [[nodiscard]] const std::vector<Posting>& postings(std::string_view term) const;

    /// The posting list of a STEM: every document with any form of the word
    /// ("index" -> documents with index, indexes, indexing...), or an empty
    /// list. Positions are those of the forms. Stems are kept apart from the
    /// words themselves, so phrases, typo tolerance and autocomplete still
    /// work on exact words only. See search::text::word_stems.
    [[nodiscard]] const std::vector<Posting>& stem_postings(std::string_view stem) const;

    /// The postings of SEVERAL stems merged into one list, as if they were
    /// one stem: per document, every position of any of them, once. Used
    /// when a word has more than one possible stem (Azerbaijani "nəfəsi":
    /// nəfəs or nəfə), so that the word still counts once.
    [[nodiscard]] std::vector<Posting> stem_postings(const std::vector<std::string>& stems) const;

    /// Documents that contain EVERY word of the query (AND), ascending.
    /// The query is tokenized and folded like documents are.
    /// An empty query matches nothing.
    [[nodiscard]] std::vector<DocId> match_all(std::string_view query) const;

    /// Documents that contain AT LEAST ONE word of the query (OR), ascending.
    [[nodiscard]] std::vector<DocId> match_any(std::string_view query) const;

    /// Documents where the words of `phrase` appear next to each other, in
    /// this order (phrase search), ascending. Uses the stored positions:
    ///
    ///   "binary search":  binary at {4, 9},  search at {10}
    ///   4 + 1 = 5 is not a position of search;  9 + 1 = 10 is  ->  match
    ///
    /// The phrase is tokenized and folded like documents are; repeated
    /// words count ("new new york" needs "new" twice in a row).
    /// An empty phrase matches nothing.
    [[nodiscard]] std::vector<DocId> match_phrase(std::string_view phrase) const;

    /// Same, for terms already folded.
    [[nodiscard]] std::vector<DocId> match_phrase(const std::vector<std::string>& terms) const;

    /// Number of words in a document (0 for unknown/removed documents).
    /// Ranking (BM25, step 3) uses it: a match in a short text counts more.
    [[nodiscard]] std::uint32_t document_length(DocId doc) const;

    /// Average number of words per document (0 when the index is empty).
    /// BM25 compares each document's length with this.
    [[nodiscard]] double average_document_length() const;

    /// In how many documents a term appears ("document frequency", df).
    /// Rare terms (small df) are worth more in ranking than common ones.
    [[nodiscard]] std::size_t document_frequency(std::string_view term) const { return postings(term).size(); }

    /// Documents currently in the index.
    [[nodiscard]] std::size_t document_count() const { return live_documents_; }

    /// Distinct terms currently in the index (the vocabulary size).
    [[nodiscard]] std::size_t term_count() const { return postings_.size(); }

    /// Calls `visit(term, document_frequency)` for every term, in no order.
    /// Used to build the vocabulary trie for fuzzy search and suggestions.
    void for_each_term(const std::function<void(std::string_view term, std::size_t df)>& visit) const;

    /// How the term was first written, lowercased but not folded:
    /// "şəhər" for the term "seher". Empty for unknown terms.
    [[nodiscard]] std::string_view display_form(std::string_view term) const;

private:
    /// What the index remembers about one document.
    struct DocumentInfo {
        std::uint32_t length = 0;          ///< number of words (title + body)
        std::uint32_t title_length = 0;    ///< of which in the title
        std::vector<std::string> terms;    ///< its distinct terms, to remove it fast
        std::vector<std::string> stems;    ///< its distinct stems, same reason
        bool azerbaijani = false;          ///< looks Azerbaijani (text::looks_azerbaijani)
        bool alive = false;
    };

    /// Lets the map be searched with a std::string_view without first
    /// copying it into a std::string ("heterogeneous lookup", C++20).
    struct StringHash {
        using is_transparent = void;
        std::size_t operator()(std::string_view s) const { return std::hash<std::string_view>{}(s); }
    };

    /// Adds the words of one part (title or body), starting at word number
    /// `first_position`.
    void add_tokens(DocId doc, DocumentInfo& info, std::string_view text, const std::vector<text::Token>& tokens,
                    std::uint32_t first_position);

    /// Adds one occurrence of `key` at `position` to `lists` (the word
    /// lists or the stem lists). Returns true if it is the document's first.
    static bool add_posting(std::vector<Posting>& list, DocId doc, std::uint32_t position);

    /// The distinct folded terms of a query, in no particular order.
    static std::vector<std::string> query_terms(std::string_view query);

    std::unordered_map<std::string, std::vector<Posting>, StringHash, std::equal_to<>> postings_;
    std::unordered_map<std::string, std::vector<Posting>, StringHash, std::equal_to<>> stem_postings_;
    std::unordered_map<std::string, std::string, StringHash, std::equal_to<>> display_forms_;
    std::vector<DocumentInfo> documents_;  // indexed by DocId
    std::size_t live_documents_ = 0;
    std::uint64_t total_length_ = 0;  // sum of the lengths of live documents
};

}  // namespace search::index
