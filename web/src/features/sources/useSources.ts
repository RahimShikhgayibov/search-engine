/**
 * The list of sources, shared by the search filter and the Sources page.
 *
 * While any source is still indexing, the list refreshes every 2 seconds so
 * its status (indexing -> ready) updates by itself. Once everything is
 * ready, polling stops.
 */
import { useQuery } from '@tanstack/react-query'
import { listSources } from '../../api/sources'

export const SOURCES_KEY = ['sources'] as const

export function useSources() {
  return useQuery({
    queryKey: SOURCES_KEY,
    queryFn: ({ signal }) => listSources(signal),
    select: (data) => data.sources,
    refetchInterval: (query) =>
      query.state.data?.sources.some((source) => source.status === 'indexing') ? 2000 : false,
  })
}
