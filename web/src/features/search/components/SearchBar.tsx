/**
 * The search input with an autocomplete dropdown.
 *
 * Built as an ARIA "combobox": an input that controls a listbox of options.
 * Screen readers announce the active option, and everything works from the
 * keyboard:
 *   ArrowDown / ArrowUp  move through suggestions
 *   Enter                pick the active suggestion, or search the text
 *   Escape               close the list (a second Escape clears the input)
 *
 * The text and the suggestions live in the parent (SearchPage). This
 * component only keeps UI state: is the list open, which option is active.
 */
import { useId, useState, type FormEvent, type KeyboardEvent } from 'react'
import styles from './SearchBar.module.css'

interface SearchBarProps {
  value: string
  onChange: (value: string) => void
  /** Enter or the button: search the current text now. */
  onSubmit: () => void
  /** A suggestion was picked (click or Enter). */
  onSelectSuggestion: (suggestion: string) => void
  suggestions: string[]
  /** True while a search request is in flight. */
  isFetching: boolean
}

export function SearchBar({
  value,
  onChange,
  onSubmit,
  onSelectSuggestion,
  suggestions,
  isFetching,
}: SearchBarProps) {
  const [isOpen, setIsOpen] = useState(false)
  // -1 means "no option active": Enter then searches the typed text.
  const [activeIndex, setActiveIndex] = useState(-1)
  const listboxId = useId()

  // Don't show a list whose only entry is exactly what is already typed.
  const typed = value.trim().toLowerCase()
  const visible = suggestions.length === 1 && suggestions[0] === typed ? [] : suggestions
  const showList = isOpen && visible.length > 0
  // The list can shrink while an option is active; never point past its end.
  const active = activeIndex < visible.length ? activeIndex : -1

  function optionId(index: number) {
    return `${listboxId}-option-${index}`
  }

  function pick(suggestion: string) {
    setIsOpen(false)
    setActiveIndex(-1)
    onSelectSuggestion(suggestion)
  }

  function handleSubmit(event: FormEvent<HTMLFormElement>) {
    // A <form> reloads the page on submit by default. We don't want that.
    event.preventDefault()
    if (showList && active >= 0) {
      pick(visible[active])
      return
    }
    setIsOpen(false)
    onSubmit()
  }

  function handleKeyDown(event: KeyboardEvent<HTMLInputElement>) {
    switch (event.key) {
      case 'ArrowDown':
        event.preventDefault() // stop the cursor jumping to the end of the text
        if (!isOpen) {
          setIsOpen(true)
          return
        }
        // Wrap around: from the last option back to the first.
        setActiveIndex(visible.length === 0 ? -1 : (active + 1) % visible.length)
        break
      case 'ArrowUp':
        event.preventDefault()
        setActiveIndex(active <= 0 ? visible.length - 1 : active - 1)
        break
      case 'Escape':
        if (showList) {
          // First Escape closes the list; the browser's own "clear the
          // search field" behaviour is blocked for this press.
          event.preventDefault()
          setIsOpen(false)
          setActiveIndex(-1)
        }
        break
    }
  }

  return (
    <form className={styles.form} onSubmit={handleSubmit} role="search">
      <div className={styles.field}>
        <input
          className={styles.input}
          type="search"
          role="combobox"
          aria-label="Search query"
          aria-autocomplete="list"
          aria-expanded={showList}
          aria-controls={listboxId}
          aria-activedescendant={showList && active >= 0 ? optionId(active) : undefined}
          autoComplete="off"
          value={value}
          onChange={(event) => {
            onChange(event.target.value)
            setIsOpen(true)
            setActiveIndex(-1)
          }}
          onKeyDown={handleKeyDown}
          onBlur={() => setIsOpen(false)}
          placeholder="Search, e.g. fuzzy, ranking, trie"
          autoFocus
        />

        {/* Always rendered (hidden when empty) so aria-controls points at a real element. */}
        <ul id={listboxId} role="listbox" aria-label="Suggestions" className={styles.listbox} hidden={!showList}>
          {visible.map((suggestion, index) => (
            <li
              key={suggestion}
              id={optionId(index)}
              role="option"
              aria-selected={index === active}
              className={index === active ? `${styles.option} ${styles.active}` : styles.option}
              // mousedown fires before the input's blur; preventing it keeps
              // the focus in the input so the click below still lands.
              onMouseDown={(event) => event.preventDefault()}
              onClick={() => pick(suggestion)}
              onMouseEnter={() => setActiveIndex(index)}
            >
              <SuggestionText suggestion={suggestion} typed={typed} />
            </li>
          ))}
        </ul>
      </div>

      <button className={styles.button} type="submit" aria-busy={isFetching}>
        {isFetching ? 'Searching…' : 'Search'}
      </button>
    </form>
  )
}

/** Shows the typed part plain and the completion bold, like most search sites. */
function SuggestionText({ suggestion, typed }: { suggestion: string; typed: string }) {
  if (typed === '' || !suggestion.startsWith(typed)) return <>{suggestion}</>
  return (
    <>
      {suggestion.slice(0, typed.length)}
      <strong>{suggestion.slice(typed.length)}</strong>
    </>
  )
}
