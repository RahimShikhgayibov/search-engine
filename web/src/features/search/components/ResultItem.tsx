/**
 * One search result:
 *
 *   [MD] Study notes › Algorithms/Binary search.md
 *   Binary search explained                       <- title
 *   Binary search finds an item in a sorted...    <- snippet
 *   score 4
 *
 * The parts the backend reports as matches are highlighted.
 * With scoring shown, a debug panel explains the score.
 */
import type { SearchResult } from '../../../api/types'
import { DOCUMENT_TYPE_BADGE, describeLocation } from '../../../shared/sourceLabels'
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
  const title = <HighlightedText text={result.title} ranges={titleRanges} />

  return (
    <article className={styles.item}>
      <p className={styles.origin}>
        <span className={styles.badge}>{DOCUMENT_TYPE_BADGE[result.location.type]}</span>
        <span className={styles.sourceName}>{result.source.name}</span>
        <span className={styles.location}>› {describeLocation(result.location)}</span>
      </p>
      <h2 className={styles.title}>
        {result.location.type === 'web' && result.location.url ? (
          // External page: open in a new tab, without giving it access to ours.
          <a href={result.location.url} target="_blank" rel="noopener noreferrer">
            {title}
          </a>
        ) : (
          title
        )}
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
