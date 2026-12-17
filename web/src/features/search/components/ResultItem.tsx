/**
 * One search result:
 *
 *   [MD] Study notes › Algorithms/Binary search.md
 *   Binary search explained                       <- title, opens the viewer
 *   Binary search finds an item in a sorted...    <- snippet
 *   score 4
 *
 * The parts the backend reports as matches are highlighted.
 * With scoring shown, a debug panel explains the score.
 */
import { Link } from 'react-router'
import type { SearchResult } from '../../../api/types'
import { formatScore } from '../../../shared/format'
import { documentPath } from '../../../shared/openLinks'
import { DOCUMENT_TYPE_BADGE, describeLocation } from '../../../shared/sourceLabels'
import { HighlightedText } from './HighlightedText'
import { ScoreBreakdown } from './ScoreBreakdown'
import styles from './ResultItem.module.css'

interface ResultItemProps {
  result: SearchResult
  /** The search, passed on to the viewer so it can mark the matches. */
  query: string
  /** 1-based position in the whole result set, shown in debug mode. */
  rank: number
  showScoring: boolean
}

export function ResultItem({ result, query, rank, showScoring }: ResultItemProps) {
  const titleRanges = result.highlights.filter((h) => h.field === 'title')
  const snippetRanges = result.highlights.filter((h) => h.field === 'snippet')
  const webUrl = result.location.type === 'web' ? result.location.url : undefined

  return (
    <article className={styles.item}>
      <p className={styles.origin}>
        <span className={styles.badge}>{DOCUMENT_TYPE_BADGE[result.location.type]}</span>
        <span className={styles.sourceName}>{result.source.name}</span>
        <span className={styles.location}>› {describeLocation(result.location)}</span>
        {webUrl && (
          // The live page, in a new tab, without giving it access to ours.
          <a
            href={webUrl}
            target="_blank"
            rel="noopener noreferrer"
            className={styles.external}
            aria-label={`Open ${result.title} on the web`}
          >
            ↗
          </a>
        )}
      </p>
      <h2 className={styles.title}>
        {/* Every result opens in the viewer, with the matches marked. */}
        <Link to={documentPath(result.id, query)}>
          <HighlightedText text={result.title} ranges={titleRanges} />
        </Link>
      </h2>
      <p className={styles.snippet}>
        <HighlightedText text={result.snippet} ranges={snippetRanges} />
      </p>
      <span className={styles.score}>
        {showScoring && <>#{rank} · </>}score {formatScore(result.score)}
      </span>
      {showScoring && result.explanation && result.explanation.length > 0 && (
        <ScoreBreakdown score={result.score} factors={result.explanation} />
      )}
    </article>
  )
}
