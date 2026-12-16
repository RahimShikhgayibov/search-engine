/** Reading one document in full, for the document viewer. */
import * as mock from '../mock/documents'
import { getJson, toQueryString, usesRealApi } from './client'
import type { DocumentResponse } from './types'

export function getDocument(id: string, q: string, signal?: AbortSignal): Promise<DocumentResponse> {
  if (!usesRealApi) return mock.getDocument(id, q, signal)
  const query = q ? `?${toQueryString({ q })}` : ''
  return getJson<DocumentResponse>(`/api/documents/${encodeURIComponent(id)}${query}`, signal)
}
