/**
 * One search result: title, snippet and score.
 * The parts the backend reports as matches are highlighted.
 * With scoring shown, a debug panel explains the score.
 */
import type { SearchResult } from '../types'
import { HighlightedText } from './HighlightedText'
import { ScoreBreakdown } from './ScoreBreakdown'
import styles from './ResultItem.module.css'

interface ResultItemProps {
  result: SearchResult
  /** 1-based position in the whole result set, shown in debug mode. */
  rank: number
  showScoring: boolean
}

export function ResultItem({ result, rank, showScoring }: ResultItemProps) {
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
      <span className={styles.score}>
        {showScoring && <>#{rank} · </>}score {result.score}
      </span>
      {showScoring && result.explanation && result.explanation.length > 0 && (
        <ScoreBreakdown score={result.score} factors={result.explanation} />
      )}
    </article>
  )
}
