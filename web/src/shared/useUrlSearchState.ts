/**
 * Keeps the search (q + page) in the page URL: /?q=fuzzy&page=2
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
 * No router library needed for a single page; the browser's History API is
 * enough.
 */
import { useCallback, useEffect, useState } from 'react'

export interface SearchState {
  q: string
  page: number
}

export type HistoryMode = 'push' | 'replace'

/** Reads q and page from a query string; bad or missing values fall back. */
export function parseSearchState(search: string): SearchState {
  const params = new URLSearchParams(search)
  const q = (params.get('q') ?? '').trim()
  const page = Number.parseInt(params.get('page') ?? '1', 10)
  return { q, page: Number.isInteger(page) && page >= 1 ? page : 1 }
}

/** Builds the URL for a state; page 1 and an empty q are left out. */
export function formatSearchState({ q, page }: SearchState): string {
  const params = new URLSearchParams()
  if (q) params.set('q', q)
  if (q && page > 1) params.set('page', String(page))
  const query = params.toString()
  return query ? `?${query}` : window.location.pathname
}

export function useUrlSearchState(): readonly [SearchState, (next: SearchState, mode: HistoryMode) => void] {
  const [state, setState] = useState(() => parseSearchState(window.location.search))

  // Back/Forward: the browser changed the URL, so read it again.
  useEffect(() => {
    function handlePopState() {
      setState(parseSearchState(window.location.search))
    }
    window.addEventListener('popstate', handlePopState)
    return () => window.removeEventListener('popstate', handlePopState)
  }, [])

  const update = useCallback((next: SearchState, mode: HistoryMode) => {
    const url = formatSearchState(next)
    const current = window.location.search || window.location.pathname
    // Never push a duplicate entry: Back would then seem to do nothing.
    if (mode === 'push' && url !== current) {
      window.history.pushState(null, '', url)
    } else {
      window.history.replaceState(null, '', url)
    }
    setState(next)
  }, [])

  return [state, update] as const
}
