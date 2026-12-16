/**
 * The mock's "database": sources and documents kept in memory.
 * It starts with demo data (seed.ts) and forgets uploads on page reload.
 *
 * The real backend keeps all of this on disk, with a proper inverted index.
 */
import type { DocumentLocation, Source, SourceRef } from '../api/types'
import { seedDocuments, seedSources } from './seed'

export interface MockDocument {
  id: string
  sourceId: string
  title: string
  content: string
  location: DocumentLocation
  /** Uploaded PDFs keep the File so the viewer can open the original. */
  file?: File
}

export const store = {
  sources: [...seedSources] as Source[],
  documents: [...seedDocuments] as MockDocument[],
}

let nextId = 1000
export function newId(prefix: string): string {
  nextId += 1
  return `${prefix}-${nextId}`
}

export function findSource(id: string): Source | undefined {
  return store.sources.find((s) => s.id === id)
}

export function toSourceRef(source: Source): SourceRef {
  return { id: source.id, name: source.name, kind: source.kind, vaultName: source.vaultName }
}

/** Documents that can be searched: their source exists and is ready. */
export function searchableDocuments(sourceId?: string): MockDocument[] {
  const ready = new Set(store.sources.filter((s) => s.status === 'ready').map((s) => s.id))
  return store.documents.filter((d) => ready.has(d.sourceId) && (!sourceId || d.sourceId === sourceId))
}
