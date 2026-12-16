/**
 * Links that open a document where it really lives.
 */
import type { DocumentLocation, SourceRef } from '../api/types'

/**
 * obsidian://open?vault=Study&file=SQL%2FJoins
 * Opens the note in the Obsidian app (if installed). Obsidian wants the
 * path without the ".md" extension.
 */
export function obsidianUrl(source: SourceRef, location: DocumentLocation): string | undefined {
  if (source.kind !== 'obsidian' || !source.vaultName || !location.path) return undefined
  const file = location.path.replace(/\.md$/i, '')
  return `obsidian://open?vault=${encodeURIComponent(source.vaultName)}&file=${encodeURIComponent(file)}`
}

/** A PDF link that opens at a page: browsers' PDF viewers understand #page=N. */
export function pdfUrl(fileUrl: string | undefined, page: number | undefined): string | undefined {
  if (!fileUrl) return undefined
  return page ? `${fileUrl}#page=${page}` : fileUrl
}

/** In-app viewer route, keeping the query so matches are highlighted. */
export function documentPath(id: string, q: string): string {
  const query = q ? `?q=${encodeURIComponent(q)}` : ''
  return `/documents/${encodeURIComponent(id)}${query}`
}
