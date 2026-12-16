/**
 * One source in the list: what it is, its indexing status, and actions.
 *
 *   Study notes                                   ● Ready
 *   Obsidian vault · vault "Study" · 214 notes · added 16 Dec 2026
 *   [Search this source]  [Re-index]  [Delete]
 */
import { useState } from 'react'
import { Link } from 'react-router'
import type { Source } from '../../../api/types'
import { SOURCE_KIND_LABEL } from '../../../shared/sourceLabels'
import { useDeleteSource, useReindexSource } from '../useSourceMutations'
import styles from './SourceCard.module.css'

const dateFormat = new Intl.DateTimeFormat(undefined, { day: 'numeric', month: 'short', year: 'numeric' })

/** "1 note", "214 notes", "37 pages", "3 files". */
function countLabel(source: Source): string {
  const noun = source.kind === 'obsidian' ? 'note' : source.kind === 'website' ? 'page' : 'file'
  return `${source.documentCount} ${noun}${source.documentCount === 1 ? '' : 's'}`
}

const STATUS_LABEL: Record<Source['status'], string> = {
  indexing: 'Indexing…',
  ready: 'Ready',
  failed: 'Failed',
}

export function SourceCard({ source }: { source: Source }) {
  const reindex = useReindexSource()
  const remove = useDeleteSource()
  // Deleting asks once, inline, instead of a browser pop-up.
  const [confirmingDelete, setConfirmingDelete] = useState(false)

  const isBusy = source.status === 'indexing' || reindex.isPending || remove.isPending
  const actionError = reindex.error ?? remove.error

  return (
    <article className={styles.card} aria-busy={source.status === 'indexing'}>
      <div className={styles.top}>
        <h3 className={styles.name}>{source.name}</h3>
        {/* role="status": screen readers announce when indexing finishes. */}
        <span className={`${styles.status} ${styles[source.status]}`} role="status">
          {STATUS_LABEL[source.status]}
        </span>
      </div>

      <p className={styles.meta}>
        <span>{SOURCE_KIND_LABEL[source.kind]}</span>
        {source.kind === 'obsidian' && source.vaultName && <span>vault “{source.vaultName}”</span>}
        {source.kind === 'website' && source.url && (
          <a href={source.url} target="_blank" rel="noopener noreferrer" className={styles.url}>
            {source.url}
          </a>
        )}
        {source.kind === 'website' && source.maxPages && <span>up to {source.maxPages} pages</span>}
        <span>{countLabel(source)}</span>
        <span>added {dateFormat.format(new Date(source.createdAt))}</span>
      </p>

      {source.status === 'failed' && source.error && <p className={styles.failure}>{source.error}</p>}
      {actionError && (
        <p className={styles.failure} role="alert">
          {actionError.message}
        </p>
      )}

      <div className={styles.actions}>
        {source.status === 'ready' && (
          <Link to={`/?source=${encodeURIComponent(source.id)}`} className={styles.button}>
            Search this source
          </Link>
        )}
        <button
          type="button"
          className={styles.button}
          disabled={isBusy}
          onClick={() => reindex.mutate(source.id)}
        >
          {source.kind === 'website' ? 'Re-crawl' : 'Re-index'}
        </button>

        {!confirmingDelete ? (
          <button
            type="button"
            className={`${styles.button} ${styles.danger}`}
            disabled={remove.isPending}
            onClick={() => setConfirmingDelete(true)}
          >
            Delete
          </button>
        ) : (
          <span className={styles.confirm}>
            Delete “{source.name}”?
            <button
              type="button"
              className={`${styles.button} ${styles.dangerSolid}`}
              disabled={remove.isPending}
              onClick={() => remove.mutate(source.id, { onSettled: () => setConfirmingDelete(false) })}
            >
              {remove.isPending ? 'Deleting…' : 'Yes, delete'}
            </button>
            <button type="button" className={styles.button} onClick={() => setConfirmingDelete(false)}>
              Cancel
            </button>
          </span>
        )}
      </div>
    </article>
  )
}
