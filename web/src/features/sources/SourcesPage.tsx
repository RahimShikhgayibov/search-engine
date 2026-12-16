/**
 * /sources: what the search engine searches.
 * Add files, an Obsidian vault or a website; watch indexing; remove sources.
 */
import { useEffect } from 'react'
import { AddSourcePanel } from './components/AddSourcePanel'
import { SourceCard } from './components/SourceCard'
import { useSources } from './useSources'
import styles from './SourcesPage.module.css'

export function SourcesPage() {
  const { data: sources, error, isPending, refetch } = useSources()

  useEffect(() => {
    document.title = 'Sources · Search Engine'
  }, [])

  return (
    <main className={styles.page}>
      <h1 className={styles.heading}>Sources</h1>
      <p className={styles.intro}>
        Everything you add here becomes searchable: PDFs, text files, your Obsidian notes and websites.
      </p>

      <AddSourcePanel />

      <h2 className={styles.subheading}>Your sources</h2>

      {isPending && <p className={styles.muted}>Loading…</p>}

      {error && (
        <div className={styles.error} role="alert">
          <span>Could not load sources: {error.message}</span>
          <button type="button" className={styles.retry} onClick={() => refetch()}>
            Try again
          </button>
        </div>
      )}

      {sources && sources.length === 0 && (
        <p className={styles.muted}>No sources yet. Add your first one above.</p>
      )}

      {sources && sources.length > 0 && (
        <ul className={styles.list}>
          {sources.map((source) => (
            <li key={source.id}>
              <SourceCard source={source} />
            </li>
          ))}
        </ul>
      )}
    </main>
  )
}
