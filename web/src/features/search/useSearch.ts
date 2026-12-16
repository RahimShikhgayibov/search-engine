/**
 * Fetches search results with TanStack Query.
 *
 * Why TanStack Query instead of useState + async (Phase 1)?
 *
 * 1. Race conditions. In Phase 1, if "fu" took 900 ms and "fuzzy" took
 *    300 ms, "fu"'s late answer overwrote "fuzzy"'s. Here every answer is
 *    stored under its own key (['search', q, page, ...]) and the screen only
 *    shows the answer for the *current* key, so a late answer can never win.
 *    Outdated requests are also cancelled through `signal`.
 * 2. Caching. Going back to a query you already searched is instant.
 * 3. Loading/error state, retries and refetching come for free.
 */
import { keepPreviousData, useQuery } from '@tanstack/react-query'
import { search } from '../../api/search'

/**
 * Results per page. 5 while the mock has only 12 documents, so pagination
 * is visible; raise to 10 (the API default) with a real corpus.
 */
export const PAGE_SIZE = 5

interface UseSearchOptions {
  q: string
  page: number
  /** Only this source; empty string = all sources. */
  source: string
  explain: boolean
}

export function useSearch({ q, page, source, explain }: UseSearchOptions) {
  return useQuery({
    // Everything that changes the answer is part of the key.
    queryKey: ['search', q, page, source, explain],
    queryFn: ({ signal }) =>
      search({ q, page, pageSize: PAGE_SIZE, explain, source: source || undefined }, signal),
    // Don't call the API for an empty query.
    enabled: q.length > 0,
    // While the next query loads, keep showing the previous results
    // (dimmed) instead of flashing an empty page.
    placeholderData: keepPreviousData,
  })
}
