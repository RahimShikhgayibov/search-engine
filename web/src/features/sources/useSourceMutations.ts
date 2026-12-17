/**
 * Changing sources (add, re-index, delete) with TanStack Query mutations.
 * After each change the sources list is refetched, which also restarts
 * status polling while the new source indexes.
 */
import { useMutation, useQueryClient } from '@tanstack/react-query'
import { addFolder, addWebsite, deleteSource, reindexSource, uploadSource } from '../../api/sources'
import { SOURCES_KEY } from './useSources'

function useRefreshSources() {
  const queryClient = useQueryClient()
  return () => queryClient.invalidateQueries({ queryKey: SOURCES_KEY })
}

export function useUploadSource() {
  const refresh = useRefreshSources()
  return useMutation({ mutationFn: uploadSource, onSuccess: refresh })
}

export function useAddFolder() {
  const refresh = useRefreshSources()
  return useMutation({ mutationFn: addFolder, onSuccess: refresh })
}

export function useAddWebsite() {
  const refresh = useRefreshSources()
  return useMutation({ mutationFn: addWebsite, onSuccess: refresh })
}

export function useReindexSource() {
  const refresh = useRefreshSources()
  return useMutation({ mutationFn: reindexSource, onSuccess: refresh })
}

export function useDeleteSource() {
  const refresh = useRefreshSources()
  return useMutation({ mutationFn: deleteSource, onSuccess: refresh })
}
