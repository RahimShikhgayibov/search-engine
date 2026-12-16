/**
 * One search result: title, snippet and score.
 * The parts the backend reports as matches are highlighted.
 */
import type { SearchResult } from '../types'
import { HighlightedText } from './HighlightedText'
import styles from './ResultItem.module.css'

interface ResultItemProps {
  result: SearchResult
}

export function ResultItem({ result }: ResultItemProps) {
  const titleRanges = result.highlights.filter((h) => h.field === 'title')
  const snippetRanges = result.highlights.filter((h) => h.field === 'snippet')

  return (
    <article className={styles.item}>
      <h2 className={styles.title}>
        <HighlightedText text={result.title} ranges={titleRanges} />
      </h2>
      <p className={styles.snippet}>
        <HighlightedText text={result.snippet} ranges={snippetRanges} />
      </p>
      <span className={styles.score}>score {result.score}</span>
    </article>
  )
}
