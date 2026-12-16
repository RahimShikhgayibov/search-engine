/**
 * Keeps the search in the page URL: /?q=fuzzy&page=2&source=src-notes
 *
 * Why? A search becomes a link: it can be bookmarked, shared, reloaded,
 * and the browser's Back/Forward buttons move between searches.
 *
 * Two ways to write the URL:
 *   'push'    adds a history entry (Enter, picking a suggestion, a new page),
 *             so Back returns to the previous search;
 *   'replace' overwrites the current entry (search-as-you-type), so Back
 *             doesn't step through "f", "fu", "fuz", ... one letter at a time.
 *
 * Built on React Router's useSearchParams, so it plays well with the
 * router's own navigation (links between pages).
 */
import { useCallback } from 'react'
import { useSearchParams } from 'react-router'

export interface SearchState {
  q: string
  page: number
  /** Only search this source. Empty = all sources. */
  source: string
}

export type HistoryMode = 'push' | 'replace'

/** Reads q, page and source; bad or missing values fall back to defaults. */
export function parseSearchState(search: string | URLSearchParams): SearchState {
  const params = typeof search === 'string' ? new URLSearchParams(search) : search
  const q = (params.get('q') ?? '').trim()
  const page = Number.parseInt(params.get('page') ?? '1', 10)
  return {
    q,
    page: Number.isInteger(page) && page >= 1 ? page : 1,
    source: (params.get('source') ?? '').trim(),
  }
}

/** The query string for a state; defaults (page 1, all sources) are left out. */
export function formatSearchState({ q, page, source }: SearchState): URLSearchParams {
  const params = new URLSearchParams()
  if (q) params.set('q', q)
  if (q && page > 1) params.set('page', String(page))
  if (source) params.set('source', source)
  return params
}

export function useUrlSearchState(): readonly [SearchState, (next: SearchState, mode: HistoryMode) => void] {
  const [params, setParams] = useSearchParams()
  const state = parseSearchState(params)

  const update = useCallback(
    (next: SearchState, mode: HistoryMode) => {
      const nextParams = formatSearchState(next)
      // Never push a duplicate entry: Back would then seem to do nothing.
      const same = nextParams.toString() === new URLSearchParams(window.location.search).toString()
      setParams(nextParams, { replace: mode === 'replace' || same })
    },
    [setParams],
  )

  return [state, update] as const
}
