/**
 * Mock implementation of GET /api/suggest.
 *
 * Deliberately naive: scans every word of every document and keeps the ones
 * that start with the prefix, alphabetically. The real version (a trie,
 * ranked by how common each word is) is backend work.
 */
import type { SuggestResponse } from '../types'
import { mockDocuments } from './mockData'
import { mockDelay } from './mockDelay'

/** Every distinct lowercase word of 3+ letters in the mock documents. */
const vocabulary: string[] = [
  ...new Set(
    mockDocuments
      .flatMap((doc) => `${doc.title} ${doc.snippet}`.toLowerCase().match(/[a-z][a-z-]{2,}/g) ?? [])
      .filter((word) => !word.endsWith('-')),
  ),
].sort()

export async function mockSuggest(prefix: string, limit: number, signal?: AbortSignal): Promise<SuggestResponse> {
  await mockDelay(120, signal)
  const needle = prefix.trim().toLowerCase()
  if (needle === '') return { suggestions: [] }
  return { suggestions: vocabulary.filter((word) => word.startsWith(needle)).slice(0, limit) }
}
