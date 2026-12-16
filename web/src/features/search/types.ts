/**
 * API contract between the frontend (web/) and the backend (backend/).
 *
 * This file mirrors docs/api-contract.md. If the contract changes,
 * update both places in the same commit.
 *
 *   GET /api/search?q=<query>&page=<page>&pageSize=<pageSize>&explain=<bool>
 *   GET /api/suggest?q=<prefix>&limit=<limit>
 */

/** A [start, end) character range inside a result's title or snippet. */
export interface HighlightRange {
  /** Which text field the range points into. */
  field: 'title' | 'snippet'
  /** Index of the first matched character (inclusive). */
  start: number
  /** Index just after the last matched character (exclusive). */
  end: number
}

/** One named part of a score, for the debug panel. */
export interface ScoreFactor {
  /** Short name, e.g. "BM25: 'fuzzy' in title". */
  label: string
  /** How much this factor adds to the score. Factors add up to `score`. */
  value: number
  /** Optional numbers behind it, e.g. "tf=2, idf=1.39". */
  detail?: string
}

/** One document returned by a search. */
export interface SearchResult {
  id: string
  title: string
  snippet: string
  /** Relevance score from the ranking algorithm. Higher is better. */
  score: number
  highlights: HighlightRange[]
  /** How the score was built. Only present when the request had explain=true. */
  explanation?: ScoreFactor[]
}

/** Query parameters the frontend sends. */
export interface SearchRequest {
  q: string
  /** 1-based page number. */
  page: number
  pageSize: number
  /** Ask the backend to explain each score (debug panel). */
  explain?: boolean
}

/** Body the backend returns. */
export interface SearchResponse {
  results: SearchResult[]
  /** Total number of matches across all pages. */
  total: number
  page: number
  pageSize: number
  /** How long the search took on the server, in milliseconds. */
  tookMs: number
  /**
   * A better spelling of the query, when the backend thinks there is one
   * ("fuzy" -> "fuzzy"). null or absent when the query looks fine.
   */
  didYouMean?: string | null
}

/** Body of GET /api/suggest: completions for what the user is typing. */
export interface SuggestResponse {
  /** Best first. At most `limit` items. */
  suggestions: string[]
}
