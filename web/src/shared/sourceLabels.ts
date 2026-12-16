/** Human-readable labels for source kinds and document types. */
import type { DocumentLocation, DocumentType, SourceKind } from '../api/types'

export const SOURCE_KIND_LABEL: Record<SourceKind, string> = {
  files: 'Files',
  obsidian: 'Obsidian vault',
  website: 'Website',
}

/** Short badge text per document type. */
export const DOCUMENT_TYPE_BADGE: Record<DocumentType, string> = {
  pdf: 'PDF',
  text: 'TXT',
  markdown: 'MD',
  web: 'WEB',
}

/**
 * Where a document is, in one short line:
 *   web       search-wiki.example.org/pagerank
 *   pdf       IR-lecture-03.pdf · page 4
 *   markdown  Algorithms/Binary search.md
 */
export function describeLocation(location: DocumentLocation): string {
  if (location.type === 'web' && location.url) {
    try {
      const url = new URL(location.url)
      return `${url.host}${url.pathname === '/' ? '' : url.pathname}`
    } catch {
      return location.url
    }
  }
  const path = location.path ?? ''
  return location.type === 'pdf' && location.page ? `${path} · page ${location.page}` : path
}
