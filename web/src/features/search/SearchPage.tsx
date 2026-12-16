/**
 * The search page: owns the search state and connects the pieces.
 *
 *   SearchBar  --(text)-->  SearchPage  --(response)-->  ResultList
 *
 * Phase 2: search as you type. The flow is
 *   text (every key press) -> debounced (300 ms quiet) -> useSearch -> API
 * Phase 3: autocomplete runs alongside with a shorter debounce:
 *   text -> debounced (150 ms) -> useSuggestions -> API
 */
import { useState } from 'react'
import { useDebouncedValue } from '../../shared/useDebouncedValue'
import { ResultList } from './components/ResultList'
import { SearchBar } from './components/SearchBar'
import { useSearch } from './useSearch'
import { useSuggestions } from './useSuggestions'
import styles from './SearchPage.module.css'

const DEBOUNCE_MS = 300
const SUGGEST_DEBOUNCE_MS = 150

export function SearchPage() {
  // What is in the input right now, updated on every key press.
  const [text, setText] = useState('')
  // What we actually search for: the trimmed text, once typing pauses.
  const [query, flushQuery] = useDebouncedValue(text.trim(), DEBOUNCE_MS)
  const [prefix] = useDebouncedValue(text.trim(), SUGGEST_DEBOUNCE_MS)
  const suggestions = useSuggestions(prefix)

  const { data, error, isPending, isFetching, isPlaceholderData, refetch } = useSearch(query, 1)

  /** Put a value in the box and search it immediately (suggestions, "Did you mean"). */
  function searchFor(value: string) {
    setText(value)
    flushQuery(value)
  }

  // `isPending` is true while there is no data at all for this key yet.
  // For an empty query the request is disabled, so we treat it as idle.
  const isIdle = query === ''

  return (
    <main className={styles.page}>
      <h1 className={styles.heading}>Search Engine</h1>
      <SearchBar
        value={text}
        onChange={setText}
        onSubmit={() => flushQuery()}
        onSelectSuggestion={searchFor}
        suggestions={suggestions}
        isFetching={!isIdle && isFetching}
      />

      {isIdle && <p className={styles.hint}>Start typing to search.</p>}

      {!isIdle && error && (
        <div className={styles.error} role="alert">
          <span>Search failed: {error.message}</span>
          <button className={styles.retry} type="button" onClick={() => refetch()}>
            Try again
          </button>
        </div>
      )}

      {!isIdle && !error && isPending && <p className={styles.hint}>Searching…</p>}

      {!isIdle && !error && data && (
        // Previous results stay visible but dimmed while new ones load.
        <div className={isPlaceholderData ? styles.stale : undefined} aria-busy={isPlaceholderData}>
          <ResultList response={data} query={query} onSearchInstead={searchFor} />
        </div>
      )}
    </main>
  )
}
