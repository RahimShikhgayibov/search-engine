/**
 * One source in the list: what it is, its indexing status, and actions.
 *
 *   Study notes                                   ● Ready
 *   Obsidian vault · vault "Study" · 214 notes · added 16 Dec 2026
 *   Live: /mnt/c/Users/.../Study · checked every 3 s · synced 14:05   (live folders)
 *   (an error in red, or a warning in amber, when there is one)
 *   [Search this source]  [Re-index]  [Delete]
 */
import { useState } from 'react'
import { Link } from 'react-router'
import type { Source } from '../../../api/types'
import { SOURCE_KIND_LABEL } from '../../../shared/sourceLabels'
import { watchingLabel } from '../liveFolder'
import { sourceNotice, statusLabel } from '../sourceNotice'
import { useConfig } from '../useConfig'
import { useDeleteSource, useReindexSource } from '../useSourceMutations'
import styles from './SourceCard.module.css'

const dateFormat = new Intl.DateTimeFormat(undefined, { day: 'numeric', month: 'short', year: 'numeric' })
const timeFormat = new Intl.DateTimeFormat(undefined, { hour: '2-digit', minute: '2-digit' })

/** "1 note", "214 notes", "37 pages", "3 files". */
function countLabel(source: Source): string {
  const noun = source.kind === 'obsidian' ? 'note' : source.kind === 'website' ? 'page' : 'file'
  return `${source.documentCount} ${noun}${source.documentCount === 1 ? '' : 's'}`
}

export function SourceCard({ source }: { source: Source }) {
  const reindex = useReindexSource()
  const remove = useDeleteSource()
  // Deleting asks once, inline, instead of a browser pop-up.
  const [confirmingDelete, setConfirmingDelete] = useState(false)

  const isBusy = source.status === 'indexing' || reindex.isPending || remove.isPending
  const actionError = reindex.error ?? remove.error
  const notice = sourceNotice(source)
  const statusClass = source.status === 'ready' && source.warning ? styles.warning : styles[source.status]
  const config = useConfig()
  const pollIntervalMs = config.data?.localFolders.pollIntervalMs ?? 3000

  return (
    <article className={styles.card} aria-busy={source.status === 'indexing'}>
      <div className={styles.top}>
        <h3 className={styles.name}>{source.name}</h3>
        {/* role="status": screen readers announce when indexing finishes. */}
        <span className={`${styles.status} ${statusClass}`} role="status">
          {statusLabel(source)}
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
      {source.folder && (
        <p className={styles.meta}>
          <span className={styles.live}>Live</span>
          <code className={styles.folder} title={source.folder}>
            {source.folder}
          </code>
          <span>{watchingLabel(source, pollIntervalMs)}</span>
          {source.syncedAt && <span>synced {timeFormat.format(new Date(source.syncedAt))}</span>}
        </p>
      )}

      {notice?.tone === 'error' && <p className={styles.failure}>{notice.text}</p>}
      {notice?.tone === 'warning' && (
        <p className={styles.notice}>
          <span aria-hidden="true">⚠ </span>
          {notice.text}
        </p>
      )}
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
          {source.kind === 'website' ? 'Re-crawl' : source.folder ? 'Read again' : 'Re-index'}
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
