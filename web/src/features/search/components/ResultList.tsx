/**
 * The list of results plus a one-line summary ("3 results in 300 ms").
 * Also handles the "nothing found" case.
 */
import type { SearchResponse } from '../types'
import { ResultItem } from './ResultItem'
import styles from './ResultList.module.css'

interface ResultListProps {
  response: SearchResponse
  /** The query these results belong to, shown in the empty message. */
  query: string
}

export function ResultList({ response, query }: ResultListProps) {
  if (response.total === 0) {
    return <p className={styles.summary}>No results for “{query}”.</p>
  }

  return (
    <section aria-label="Search results">
      <p className={styles.summary}>
        {response.total} {response.total === 1 ? 'result' : 'results'} in {response.tookMs} ms
      </p>
      {/*
        `key` tells React which item is which between renders.
        We use the document id, never the array index: if the order changes,
        an index key would make React reuse the wrong item.
      */}
      {response.results.map((result) => (
        <ResultItem key={result.id} result={result} />
      ))}
    </section>
  )
}
