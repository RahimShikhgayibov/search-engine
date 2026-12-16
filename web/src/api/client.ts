/**
 * Low-level HTTP helpers shared by every API module.
 *
 * Which backend is used depends on one environment variable:
 *   - VITE_API_BASE_URL not set                -> the in-browser mock (src/mock)
 *   - VITE_API_BASE_URL=http://localhost:5000  -> the real .NET API
 *
 * So switching to the real backend is a config change, not a code change.
 * See web/.env.example.
 */

const API_BASE_URL: string | undefined = import.meta.env.VITE_API_BASE_URL

/** True when the app talks to the real backend instead of the mock. */
export const usesRealApi = Boolean(API_BASE_URL)

/** Full URL of a backend path, e.g. for links to files. */
export function apiUrl(path: string): string {
  return `${API_BASE_URL ?? ''}${path}`
}

/** An HTTP error from the backend, with the status code kept for the UI. */
export class ApiError extends Error {
  readonly status: number

  constructor(status: number, message: string) {
    super(message)
    this.name = 'ApiError'
    this.status = status
  }
}

/** Builds `q=...&page=...` from an object, skipping undefined values. */
export function toQueryString(params: Record<string, string | number | boolean | undefined>): string {
  const search = new URLSearchParams()
  for (const [key, value] of Object.entries(params)) {
    if (value !== undefined) search.set(key, String(value))
  }
  return search.toString()
}

/** Sends a request to the real backend and parses the JSON answer. */
export async function request<T>(path: string, init: RequestInit = {}): Promise<T> {
  const response = await fetch(apiUrl(path), init)
  if (!response.ok) {
    // The contract says errors look like { "error": "..." }. Fall back to
    // the status text if the body is not JSON.
    const body: unknown = await response.json().catch(() => null)
    const message =
      body && typeof body === 'object' && 'error' in body && typeof body.error === 'string'
        ? body.error
        : response.statusText || `HTTP ${response.status}`
    throw new ApiError(response.status, message)
  }
  // 204 No Content has no body to parse.
  if (response.status === 204) return undefined as T
  return (await response.json()) as T
}

export function getJson<T>(path: string, signal?: AbortSignal): Promise<T> {
  return request<T>(path, { signal })
}

export function sendJson<T>(method: 'POST' | 'PUT' | 'DELETE', path: string, body?: unknown): Promise<T> {
  return request<T>(path, {
    method,
    headers: body === undefined ? undefined : { 'Content-Type': 'application/json' },
    body: body === undefined ? undefined : JSON.stringify(body),
  })
}
