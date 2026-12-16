/**
 * The search input and its button.
 *
 * This component does NOT search by itself. It only collects the text and
 * tells its parent "the user wants to search for X" through `onSearch`.
 * Keeping it "dumb" means it can be reused and tested on its own.
 */
import { useState, type FormEvent } from 'react'
import styles from './SearchBar.module.css'

interface SearchBarProps {
  /** Called with the typed text when the user presses Enter or the button. */
  onSearch: (query: string) => void
  /** While true, the button is disabled so the user cannot spam searches. */
  isSearching: boolean
}

export function SearchBar({ onSearch, isSearching }: SearchBarProps) {
  // The text currently in the input. This is a "controlled input":
  // React state is the single source of truth for what the input shows.
  const [text, setText] = useState('')

  function handleSubmit(event: FormEvent<HTMLFormElement>) {
    // A <form> reloads the page on submit by default. We don't want that.
    event.preventDefault()
    onSearch(text)
  }

  return (
    // Using a <form> gives us "Enter to search" for free, plus correct
    // behaviour for screen readers and mobile keyboards.
    <form className={styles.form} onSubmit={handleSubmit} role="search">
      <input
        className={styles.input}
        type="search"
        value={text}
        onChange={(event) => setText(event.target.value)}
        placeholder="Search, e.g. fuzzy, ranking, trie"
        aria-label="Search query"
        autoFocus
      />
      <button className={styles.button} type="submit" disabled={isSearching}>
        {isSearching ? 'Searching…' : 'Search'}
      </button>
    </form>
  )
}
