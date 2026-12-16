/**
 * The search page: owns the search state and connects the pieces.
 *
 *   SearchBar  --(onSearch)-->  SearchPage  --(response)-->  ResultList
 *
 * Data flows down through props, events flow up through callbacks.
 * Only this component knows that a mock API exists.
 *
 * Phase 1 keeps this deliberately simple (plain useState + async/await).
 * It has a known weakness, a race condition when searches overlap, which
 * Phase 2 fixes with TanStack Query. See PROGRESS.md.
 */
import { useState } from 'react'
import { mockSearch } from './api/mockSearch'
import { ResultList } from './components/ResultList'
import { SearchBar } from './components/SearchBar'
import type { SearchResponse } from './types'
import styles from './SearchPage.module.css'

const PAGE_SIZE = 10

export function SearchPage() {
  // The query of the last search the user asked for.
  const [query, setQuery] = useState('')
  // The last answer from the API. null = no search done yet.
  const [response, setResponse] = useState<SearchResponse | null>(null)
  const [isSearching, setIsSearching] = useState(false)
  const [error, setError] = useState<string | null>(null)

  async function handleSearch(text: string) {
    const trimmed = text.trim()

    // An empty search clears the page instead of calling the API.
    if (trimmed === '') {
      setQuery('')
      setResponse(null)
      setError(null)
      return
    }

    setQuery(trimmed)
    setIsSearching(true)
    setError(null)

    try {
      const result = await mockSearch({ q: trimmed, page: 1, pageSize: PAGE_SIZE })
      setResponse(result)
    } catch {
      // Show something human. The real error goes to the console for us.
      setError('Something went wrong. Please try again.')
      setResponse(null)
    } finally {
      // `finally` runs on success AND on error, so the button never stays stuck.
      setIsSearching(false)
    }
  }

  return (
    <main className={styles.page}>
      <h1 className={styles.heading}>Search Engine</h1>
      <SearchBar onSearch={handleSearch} isSearching={isSearching} />

      {error && (
        <p className={styles.error} role="alert">
          {error}
        </p>
      )}

      {response && !error && <ResultList response={response} query={query} />}

      {!response && !error && !isSearching && (
        <p className={styles.hint}>Type a word and press Enter.</p>
      )}
    </main>
  )
}
