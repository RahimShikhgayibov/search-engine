/**
 * One search result: title, snippet and score.
 *
 * Highlighting the matched words comes in Phase 4. For now the text is
 * shown as-is, even though `result.highlights` already arrives from the API.
 */
import type { SearchResult } from '../types'
import styles from './ResultItem.module.css'

interface ResultItemProps {
  result: SearchResult
}

export function ResultItem({ result }: ResultItemProps) {
  return (
    <article className={styles.item}>
      <h2 className={styles.title}>{result.title}</h2>
      <p className={styles.snippet}>{result.snippet}</p>
      <span className={styles.score}>score {result.score}</span>
    </article>
  )
}
