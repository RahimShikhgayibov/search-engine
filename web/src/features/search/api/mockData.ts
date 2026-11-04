/**
 * A tiny in-memory "index" for the mock API.
 * Enough documents to test pagination and highlighting.
 */
export interface MockDocument {
  id: string
  title: string
  snippet: string
}

export const mockDocuments: MockDocument[] = [
  { id: '1', title: 'Binary search explained', snippet: 'Binary search finds an item in a sorted array by halving the search range each step.' },
  { id: '2', title: 'Levenshtein distance', snippet: 'The minimum number of single-character edits needed to turn one word into another.' },
  { id: '3', title: 'Inverted index basics', snippet: 'An inverted index maps each term to the list of documents that contain it.' },
  { id: '4', title: 'TF-IDF ranking', snippet: 'TF-IDF scores a term higher when it is frequent in a document but rare across the corpus.' },
  { id: '5', title: 'BM25 in practice', snippet: 'BM25 improves on TF-IDF with term saturation and document length normalization.' },
  { id: '6', title: 'Fuzzy search with tries', snippet: 'A trie lets fuzzy search prune whole branches that are already too many edits away.' },
  { id: '7', title: 'Fuzzy logic for ranking', snippet: 'Fuzzy logic combines partial signals like freshness and relevance into one score.' },
  { id: '8', title: 'PageRank intuition', snippet: 'PageRank treats links as votes, where votes from important pages count for more.' },
  { id: '9', title: 'Tokenization and stemming', snippet: 'Search engines split text into tokens and reduce words like "searching" to "search".' },
  { id: '10', title: 'Autocomplete with prefix trees', snippet: 'Prefix trees return every word that starts with what the user has typed so far.' },
  { id: '11', title: 'Did you mean? Spelling correction', snippet: 'Spelling correction suggests the closest known word when a search returns few results.' },
  { id: '12', title: 'Stop words', snippet: 'Very common words such as "the" and "a" are often ignored when building a search index.' },
]
