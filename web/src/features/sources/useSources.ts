/**
 * The list of sources, shared by the search filter and the Sources page.
 *
 * While any source is still indexing, the list refreshes every 2 seconds so
 * its status (indexing -> ready) updates by itself. Live folders change on
 * their own (you edit a note), so while there is one the list refreshes
 * every 5 seconds. Otherwise polling stops.
 *
 * When the set of searchable documents changes (a source finished indexing,
 * was deleted, ...), cached search results and suggestions are outdated, so
 * they are marked stale and refetched.
 */
import { useQuery, useQueryClient } from '@tanstack/react-query'
import { useEffect, useRef } from 'react'
import { listSources } from '../../api/sources'

export const SOURCES_KEY = ['sources'] as const

export function useSources() {
  const query = useQuery({
    queryKey: SOURCES_KEY,
    queryFn: ({ signal }) => listSources(signal),
    select: (data) => data.sources,
    refetchInterval: (q) => {
      const sources = q.state.data?.sources ?? []
      if (sources.some((source) => source.status === 'indexing')) return 2000
      if (sources.some((source) => source.folder)) return 5000
      return false
    },
  })

  // One string that changes whenever what can be searched changes
  // (syncedAt: a live folder picked up an edit).
  const fingerprint = query.data?.map((s) => `${s.id}:${s.status}:${s.documentCount}:${s.syncedAt ?? ''}`).join('|')
  const queryClient = useQueryClient()
  const previous = useRef(fingerprint)

  useEffect(() => {
    if (previous.current !== undefined && previous.current !== fingerprint) {
      void queryClient.invalidateQueries({ queryKey: ['search'] })
      void queryClient.invalidateQueries({ queryKey: ['suggest'] })
    }
    previous.current = fingerprint
  }, [fingerprint, queryClient])

  return query
}
