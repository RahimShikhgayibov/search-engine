/**
 * Mock implementation of GET /api/search.
 *
 * IMPORTANT: this is intentionally naive. It only does a case-insensitive
 * substring match and a trivial score. The real algorithms (fuzzy matching,
 * ranking) belong to the backend and are written by hand there.
 * The frontend only depends on the response *shape*, not on how good it is.
 */
import type { HighlightRange, SearchRequest, SearchResponse, SearchResult } from '../types'
import { mockDocuments } from './mockData'

/** Fake network delay so loading states are visible during development. */
const MOCK_DELAY_MS = 300

/** Every [start, end) position where `needle` occurs in `text` (case-insensitive). */
function findAll(text: string, needle: string): Array<{ start: number; end: number }> {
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

export async function mockSearch(request: SearchRequest): Promise<SearchResponse> {
  const startedAt = performance.now()
  await new Promise((resolve) => setTimeout(resolve, MOCK_DELAY_MS))

  const needle = request.q.trim().toLowerCase()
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
      matches.push({ ...doc, score, highlights })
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
  }
}
