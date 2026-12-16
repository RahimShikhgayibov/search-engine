/**
 * The one place the app calls to search. Components never call the mock
 * or `fetch` directly; they go through here.
 *
 * Which backend is used depends on one environment variable:
 *   - VITE_API_BASE_URL not set   -> the in-browser mock
 *   - VITE_API_BASE_URL=http://localhost:5000 -> the real .NET API
 *
 * So switching to the real backend (Phase 7) is a config change, not a
 * code change. See web/.env.example.
 */
import type { SearchRequest, SearchResponse, SuggestResponse } from '../types'
import { mockSearch } from './mockSearch'
import { mockSuggest } from './mockSuggest'

const API_BASE_URL: string | undefined = import.meta.env.VITE_API_BASE_URL

/** An HTTP error from the backend, with the status code kept for the UI. */
export class ApiError extends Error {
  readonly status: number

  constructor(status: number, message: string) {
    super(message)
    this.name = 'ApiError'
    this.status = status
  }
}

/** Builds `?q=...&page=...` from an object, skipping undefined values. */
export function toQueryString(params: Record<string, string | number | boolean | undefined>): string {
  const search = new URLSearchParams()
  for (const [key, value] of Object.entries(params)) {
    if (value !== undefined) search.set(key, String(value))
  }
  return search.toString()
}

/** GET a JSON endpoint of the real backend. */
export async function getJson<T>(path: string, signal?: AbortSignal): Promise<T> {
  const response = await fetch(`${API_BASE_URL}${path}`, { signal })
  if (!response.ok) {
    // The contract says errors look like { "error": "..." }. Fall back to
    // the status text if the body is not JSON.
    const body: unknown = await response.json().catch(() => null)
    const message =
      body && typeof body === 'object' && 'error' in body && typeof body.error === 'string'
        ? body.error
        : response.statusText
    throw new ApiError(response.status, message)
  }
  return (await response.json()) as T
}

/** True when the app talks to the real backend instead of the mock. */
export const usesRealApi = Boolean(API_BASE_URL)

export function search(request: SearchRequest, signal?: AbortSignal): Promise<SearchResponse> {
  if (!usesRealApi) return mockSearch(request, signal)
  const query = toQueryString({
    q: request.q,
    page: request.page,
    pageSize: request.pageSize,
    // Only sent when on, so normal requests stay short.
    explain: request.explain ? true : undefined,
  })
  return getJson<SearchResponse>(`/api/search?${query}`, signal)
}

export function suggest(prefix: string, limit: number, signal?: AbortSignal): Promise<SuggestResponse> {
  if (!usesRealApi) return mockSuggest(prefix, limit, signal)
  return getJson<SuggestResponse>(`/api/suggest?${toQueryString({ q: prefix, limit })}`, signal)
}
