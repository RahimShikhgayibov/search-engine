import type { Source } from '../../api/types'

/**
 * The one message a source card shows under its name, if any:
 *   failed            -> the error, in red
 *   ready + warning   -> the warning, in amber (e.g. a scanned PDF),
 *                        so "Ready" is never silent about a problem
 */
export interface SourceNotice {
  tone: 'error' | 'warning'
  text: string
}

export function sourceNotice(source: Source): SourceNotice | null {
  if (source.status === 'failed' && source.error) return { tone: 'error', text: source.error }
  if (source.status === 'ready' && source.warning) return { tone: 'warning', text: source.warning }
  return null
}

/** The status badge's text: "Ready" turns into "Ready, with warnings". */
export function statusLabel(source: Source): string {
  if (source.status === 'indexing') return 'Indexing…'
  if (source.status === 'failed') return 'Failed'
  return source.warning ? 'Ready, with warnings' : 'Ready'
}
