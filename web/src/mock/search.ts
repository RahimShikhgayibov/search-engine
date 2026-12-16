/**
 * Mock GET /api/search and GET /api/suggest.
 *
 * IMPORTANT: intentionally naive. Case-insensitive substring match and a
 * trivial score. The real algorithms (tokenizing, inverted index, BM25,
 * fuzzy matching, tries) belong to the backend and are written by hand there.
 * The frontend only depends on the response *shape*, not on how good it is.
 *
 * Dev helpers:
 *   - searching for exactly "!error" makes the mock fail (error state);
 *   - a few hard-coded typos return a "Did you mean?" suggestion.
 */
import type { HighlightRange, SearchRequest, SearchResponse, SearchResult, SuggestResponse } from '../api/types'
import { mockDelay } from './delay'
import { findSource, searchableDocuments, toSourceRef } from './store'
import { findAll, makeSnippet, stripMarkdown, words } from './text'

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
  seher: 'şəhər',
}

export async function search(request: SearchRequest, signal?: AbortSignal): Promise<SearchResponse> {
  const startedAt = performance.now()
  await mockDelay(300, signal)

  const needle = request.q.trim().toLowerCase()
  if (needle === '!error') {
    throw new Error('Mock failure requested with "!error"')
  }

  const matches: SearchResult[] = []

  if (needle.length > 0) {
    for (const doc of searchableDocuments(request.source)) {
      // Search the plain text: Markdown marks shouldn't match or show.
      const text = doc.location.type === 'markdown' ? stripMarkdown(doc.content) : doc.content
      const titleHits = findAll(doc.title, needle).length
      const contentHits = findAll(text, needle).length
      if (titleHits === 0 && contentHits === 0) continue

      const snippet = makeSnippet(text, needle)
      const highlights: HighlightRange[] = [
        ...findAll(doc.title, needle).map((r) => ({ field: 'title' as const, ...r })),
        ...findAll(snippet, needle).map((r) => ({ field: 'snippet' as const, ...r })),
      ]

      // Trivial score: a title hit counts double. Real ranking lives in the backend.
      const score = titleHits * 2 + contentHits
      const source = findSource(doc.sourceId)!
      const result: SearchResult = {
        id: doc.id,
        title: doc.title,
        snippet,
        score,
        highlights,
        source: toSourceRef(source),
        location: doc.location,
      }
      if (request.explain) {
        result.explanation = [
          { label: 'Title matches', value: titleHits * 2, detail: `${titleHits} × 2` },
          { label: 'Content matches', value: contentHits, detail: `${contentHits} × 1` },
        ].filter((factor) => factor.value > 0)
      }
      matches.push(result)
    }
  }

  matches.sort((a, b) => b.score - a.score)

  const offset = (request.page - 1) * request.pageSize
  return {
    results: matches.slice(offset, offset + request.pageSize),
    total: matches.length,
    page: request.page,
    pageSize: request.pageSize,
    tookMs: Math.round(performance.now() - startedAt),
    didYouMean: MOCK_TYPOS[needle] ?? null,
  }
}

/**
 * Words that start with the prefix, alphabetically. The real version (a trie,
 * ranked by how common each word is) is backend work.
 */
export async function suggest(prefix: string, limit: number, signal?: AbortSignal): Promise<SuggestResponse> {
  await mockDelay(120, signal)
  const needle = prefix.trim().toLowerCase()
  if (needle === '') return { suggestions: [] }

  const vocabulary = new Set(searchableDocuments().flatMap((d) => words(`${d.title} ${d.content}`)))
  return {
    suggestions: [...vocabulary]
      .filter((word) => word.startsWith(needle))
      .sort()
      .slice(0, limit),
  }
}
