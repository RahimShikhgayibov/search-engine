/**
 * The list of results plus a one-line summary ("3 results in 300 ms").
 * Also handles "nothing found" and the "Did you mean …?" suggestion.
 */
import type { SearchResponse } from '../../../api/types'
import { ResultItem } from './ResultItem'
import styles from './ResultList.module.css'

interface ResultListProps {
  response: SearchResponse
  /** The query these results belong to, shown in the empty message. */
  query: string
  /** The user clicked the "Did you mean …?" suggestion. */
  onSearchInstead: (query: string) => void
  showScoring: boolean
}

export function ResultList({ response, query, onSearchInstead, showScoring }: ResultListProps) {
  // Rank across all pages: result 1 of page 2 is #(pageSize + 1).
  const firstRank = (response.page - 1) * response.pageSize + 1

  const didYouMean = response.didYouMean ? (
    <p className={styles.didYouMean}>
      Did you mean{' '}
      <button type="button" className={styles.link} onClick={() => onSearchInstead(response.didYouMean!)}>
        {response.didYouMean}
      </button>
      ?
    </p>
  ) : null

  if (response.total === 0) {
    return (
      <>
        {didYouMean}
        <p className={styles.summary}>No results for “{query}”.</p>
      </>
    )
  }

  return (
    <section aria-label="Search results">
      {didYouMean}
      <p className={styles.summary}>
        {response.total} {response.total === 1 ? 'result' : 'results'} in {response.tookMs} ms
      </p>
      {/*
        `key` tells React which item is which between renders.
        We use the document id, never the array index: if the order changes,
        an index key would make React reuse the wrong item.
      */}
      {response.results.map((result, index) => (
        <ResultItem
          key={result.id}
          result={result}
          query={query}
          rank={firstRank + index}
          showScoring={showScoring}
        />
      ))}
    </section>
  )
}
