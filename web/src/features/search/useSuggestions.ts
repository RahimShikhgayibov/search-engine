/**
 * Fetches autocomplete suggestions for the text being typed.
 * Same TanStack Query pattern as useSearch, with a shorter debounce upstream.
 */
import { keepPreviousData, useQuery } from '@tanstack/react-query'
import { suggest } from '../../api/search'

const SUGGEST_LIMIT = 5
/** Below this length suggestions are too vague to be useful. */
export const MIN_SUGGEST_LENGTH = 2

export function useSuggestions(prefix: string) {
  const enabled = prefix.length >= MIN_SUGGEST_LENGTH
  const query = useQuery({
    queryKey: ['suggest', prefix],
    queryFn: ({ signal }) => suggest(prefix, SUGGEST_LIMIT, signal),
    enabled,
    placeholderData: keepPreviousData,
  })
  return enabled ? (query.data?.suggestions ?? []) : []
}
