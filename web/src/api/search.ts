/**
 * Search and autocomplete. Components never call the mock or `fetch`
 * directly; they go through these functions.
 */
import * as mock from '../mock/search'
import { getJson, toQueryString, usesRealApi } from './client'
import type { SearchRequest, SearchResponse, SuggestResponse } from './types'

export function search(request: SearchRequest, signal?: AbortSignal): Promise<SearchResponse> {
  if (!usesRealApi) return mock.search(request, signal)
  const query = toQueryString({
    q: request.q,
    page: request.page,
    pageSize: request.pageSize,
    // Only sent when set, so normal requests stay short.
    explain: request.explain ? true : undefined,
    source: request.source,
  })
  return getJson<SearchResponse>(`/api/search?${query}`, signal)
}

export function suggest(prefix: string, limit: number, signal?: AbortSignal): Promise<SuggestResponse> {
  if (!usesRealApi) return mock.suggest(prefix, limit, signal)
  return getJson<SuggestResponse>(`/api/suggest?${toQueryString({ q: prefix, limit })}`, signal)
}
