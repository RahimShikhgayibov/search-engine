/**
 * The search input and its button.
 *
 * Since Phase 2 the text lives in the parent (SearchPage), because the
 * parent needs it for search-as-you-type. This component only shows the
 * text and reports changes: a "controlled component".
 */
import type { FormEvent } from 'react'
import styles from './SearchBar.module.css'

interface SearchBarProps {
  value: string
  onChange: (value: string) => void
  /** Enter or the button: search now, without waiting for the debounce. */
  onSubmit: () => void
  /** True while a request is in flight; shows a small indicator. */
  isFetching: boolean
}

export function SearchBar({ value, onChange, onSubmit, isFetching }: SearchBarProps) {
  function handleSubmit(event: FormEvent<HTMLFormElement>) {
    // A <form> reloads the page on submit by default. We don't want that.
    event.preventDefault()
    onSubmit()
  }

  return (
    <form className={styles.form} onSubmit={handleSubmit} role="search">
      <input
        className={styles.input}
        type="search"
        value={value}
        onChange={(event) => onChange(event.target.value)}
        placeholder="Search, e.g. fuzzy, ranking, trie"
        aria-label="Search query"
        autoFocus
      />
      <button className={styles.button} type="submit" aria-busy={isFetching}>
        {isFetching ? 'Searching…' : 'Search'}
      </button>
    </form>
  )
}
