/**
 * The search page: owns the search state and connects the pieces.
 *
 *   SearchBar  --(text)-->  SearchPage  --(response)-->  ResultList
 *
 * Where each piece of state lives:
 *   text               the input's content, changes on every key press
 *   q, page, source    the search actually run, kept in the URL
 *
 * Flows:
 *   typing      -> 300 ms pause -> URL replaced (q, page 1) -> useSearch
 *   Enter       -> URL pushed at once                       -> useSearch
 *   Back/Fwd    -> URL changes -> q/page and the input follow
 *   typing      -> 150 ms pause -> useSuggestions (autocomplete)
 */
import { useEffect, useState } from 'react'
import { useDebouncedValue } from '../../shared/useDebouncedValue'
import { usePersistentFlag } from '../../shared/usePersistentFlag'
import { useUrlSearchState } from '../../shared/useUrlSearchState'
import { Pagination } from './components/Pagination'
import { ResultList } from './components/ResultList'
import { SearchBar } from './components/SearchBar'
import { SourceFilter } from './components/SourceFilter'
import { PAGE_SIZE, useSearch } from './useSearch'
import { useSuggestions } from './useSuggestions'
import styles from './SearchPage.module.css'

const SEARCH_DEBOUNCE_MS = 300
const SUGGEST_DEBOUNCE_MS = 150

export function SearchPage() {
  const [{ q, page, source }, setSearchState] = useUrlSearchState()
  const [text, setText] = useState(q)

  // Back/Forward changed q: show it in the input too. This is React's
  // "adjust state when a prop changes" pattern, done during render rather
  // than in an effect so the input never shows the old text for a frame.
  const [lastUrlQuery, setLastUrlQuery] = useState(q)
  if (q !== lastUrlQuery) {
    setLastUrlQuery(q)
    setText(q)
  }

  // Search as you type: once typing pauses, write the text to the URL.
  useEffect(() => {
    const trimmed = text.trim()
    if (trimmed === q) return
    const timer = setTimeout(() => setSearchState({ q: trimmed, page: 1, source }, 'replace'), SEARCH_DEBOUNCE_MS)
    return () => clearTimeout(timer)
  }, [text, q, source, setSearchState])

  // Tab title follows the search, so browser history is readable.
  useEffect(() => {
    document.title = q ? `${q} · Search Engine` : 'Search Engine'
  }, [q])

  const prefix = useDebouncedValue(text.trim(), SUGGEST_DEBOUNCE_MS)
  const suggestions = useSuggestions(prefix)

  // Debug mode: ask the backend to explain each score and show it.
  const [showScoring, setShowScoring] = usePersistentFlag('search-engine:show-scoring')

  const { data, error, isPending, isFetching, isPlaceholderData, refetch } = useSearch({
    q,
    page,
    source,
    explain: showScoring,
  })

  /** Search a value right now, as a new history entry. */
  function searchFor(value: string) {
    setText(value)
    setSearchState({ q: value.trim(), page: 1, source }, 'push')
  }

  function goToPage(next: number) {
    setSearchState({ q, page: next, source }, 'push')
    window.scrollTo({ top: 0, behavior: 'smooth' })
  }

  function changeSource(next: string) {
    setSearchState({ q, page: 1, source: next }, 'push')
  }

  // No query means nothing to search: the request is disabled.
  const isIdle = q === ''
  // e.g. ?page=99 for a query with 2 pages.
  const isPastLastPage = data !== undefined && data.total > 0 && data.results.length === 0

  return (
    <main className={styles.page}>
      <h1 className={styles.visuallyHidden}>Search</h1>
      <SearchBar
        value={text}
        onChange={setText}
        onSubmit={() => searchFor(text)}
        onSelectSuggestion={searchFor}
        suggestions={suggestions}
        isFetching={!isIdle && isFetching}
      />

      <div className={styles.toolbar}>
        <SourceFilter value={source} onChange={changeSource} />
        <label className={styles.toggle}>
          <input type="checkbox" checked={showScoring} onChange={(event) => setShowScoring(event.target.checked)} />
          Show scoring
        </label>
      </div>

      {isIdle && <p className={styles.hint}>Start typing to search your notes, files and sites.</p>}

      {!isIdle && error && (
        <div className={styles.error} role="alert">
          <span>Search failed: {error.message}</span>
          <button className={styles.retry} type="button" onClick={() => refetch()}>
            Try again
          </button>
        </div>
      )}

      {!isIdle && !error && isPending && <p className={styles.hint}>Searching…</p>}

      {!isIdle && !error && isPastLastPage && (
        <p className={styles.hint}>
          There is no page {page} for “{q}”.{' '}
          <button className={styles.inlineButton} type="button" onClick={() => goToPage(1)}>
            Go to the first page
          </button>
        </p>
      )}

      {!isIdle && !error && data && !isPastLastPage && (
        // Previous results stay visible but dimmed while new ones load.
        <div className={isPlaceholderData ? styles.stale : undefined} aria-busy={isPlaceholderData}>
          <ResultList response={data} query={q} onSearchInstead={searchFor} showScoring={showScoring} />
          <Pagination page={page} total={data.total} pageSize={PAGE_SIZE} onPageChange={goToPage} />
        </div>
      )}
    </main>
  )
}
