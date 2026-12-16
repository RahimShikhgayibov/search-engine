/**
 * Mock implementation of GET /api/search.
 *
 * IMPORTANT: this is intentionally naive. It only does a case-insensitive
 * substring match and a trivial score. The real algorithms (fuzzy matching,
 * ranking) belong to the backend and are written by hand there.
 * The frontend only depends on the response *shape*, not on how good it is.
 *
 * Dev helpers:
 *   - searching for exactly "!error" makes the mock fail, so the error
 *     state can be tried in the browser;
 *   - a few hard-coded typos return a "Did you mean?" suggestion.
 */
import type { HighlightRange, SearchRequest, SearchResponse, SearchResult } from '../types'
import { mockDocuments } from './mockData'
import { mockDelay } from './mockDelay'

/**
 * Hard-coded "Did you mean?" answers. The real backend computes these
 * (e.g. with Levenshtein distance); a lookup table keeps the mock dumb.
 */
const MOCK_TYPOS: Record<string, string> = {
  fuzy: 'fuzzy',
  fuzzi: 'fuzzy',
  serch: 'search',
  saerch: 'search',
  rankng: 'ranking',
  indx: 'index',
  levenstein: 'levenshtein',
  autocomplet: 'autocomplete',
}

/** Every [start, end) position where `needle` occurs in `text` (case-insensitive). */
export function findAll(text: string, needle: string): Array<{ start: number; end: number }> {
  const ranges: Array<{ start: number; end: number }> = []
  const haystack = text.toLowerCase()
  let from = 0
  while (true) {
    const index = haystack.indexOf(needle, from)
    if (index === -1) break
    ranges.push({ start: index, end: index + needle.length })
    from = index + needle.length
  }
  return ranges
}

export async function mockSearch(request: SearchRequest, signal?: AbortSignal): Promise<SearchResponse> {
  const startedAt = performance.now()
  await mockDelay(300, signal)

  const needle = request.q.trim().toLowerCase()
  if (needle === '!error') {
    throw new Error('Mock failure requested with "!error"')
  }

  const matches: SearchResult[] = []

  if (needle.length > 0) {
    for (const doc of mockDocuments) {
      const titleHits = findAll(doc.title, needle)
      const snippetHits = findAll(doc.snippet, needle)
      if (titleHits.length === 0 && snippetHits.length === 0) continue

      const highlights: HighlightRange[] = [
        ...titleHits.map((r) => ({ field: 'title' as const, ...r })),
        ...snippetHits.map((r) => ({ field: 'snippet' as const, ...r })),
      ]

      // Trivial score: a title hit counts double. Real ranking lives in the backend.
      const score = titleHits.length * 2 + snippetHits.length
      const result: SearchResult = { ...doc, score, highlights }
      if (request.explain) {
        result.explanation = [
          { label: 'Title matches', value: titleHits.length * 2, detail: `${titleHits.length} × 2` },
          { label: 'Snippet matches', value: snippetHits.length, detail: `${snippetHits.length} × 1` },
        ].filter((factor) => factor.value > 0)
      }
      matches.push(result)
    }
  }

  matches.sort((a, b) => b.score - a.score)

  const offset = (request.page - 1) * request.pageSize
  const pageResults = matches.slice(offset, offset + request.pageSize)

  return {
    results: pageResults,
    total: matches.length,
    page: request.page,
    pageSize: request.pageSize,
    tookMs: Math.round(performance.now() - startedAt),
    didYouMean: MOCK_TYPOS[needle] ?? null,
  }
}
