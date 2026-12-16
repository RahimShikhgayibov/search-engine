/** Mock GET /api/documents/{id}?q= */
import { ApiError } from '../api/client'
import type { DocumentResponse } from '../api/types'
import { mockDelay } from './delay'
import { findSource, store, toSourceRef } from './store'
import { findAll } from './text'

/** One object URL per uploaded PDF, created on first view and reused. */
const fileUrls = new Map<string, string>()

export async function getDocument(id: string, q: string, signal?: AbortSignal): Promise<DocumentResponse> {
  await mockDelay(150, signal)
  const doc = store.documents.find((d) => d.id === id)
  const source = doc && findSource(doc.sourceId)
  if (!doc || !source) throw new ApiError(404, 'Document not found')

  let fileUrl: string | undefined
  if (doc.file) {
    fileUrl = fileUrls.get(doc.id) ?? URL.createObjectURL(doc.file)
    fileUrls.set(doc.id, fileUrl)
  }

  return {
    id: doc.id,
    title: doc.title,
    source: toSourceRef(source),
    location: doc.location,
    content: doc.content,
    highlights: findAll(doc.content, q.trim()),
    fileUrl,
  }
}
