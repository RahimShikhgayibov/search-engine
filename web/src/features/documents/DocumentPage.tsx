/**
 * /documents/:id?q=...  — read one document with the search matches marked.
 *
 *   ← Back to results
 *   [MD] Study notes › SQL/Lateral.md
 *   Lateral join                                  [Open in Obsidian]
 *   3 matches for “lateral”   [‹ Previous] [Next ›]   (match 1 of 3)
 *   ───────────────────────────────────────────
 *   full text, matches highlighted, scrolled to the first one
 */
import { useQuery } from '@tanstack/react-query'
import { useEffect, useRef, useState } from 'react'
import { Link, useParams, useSearchParams } from 'react-router'
import { getDocument } from '../../api/documents'
import { ApiError, apiUrl } from '../../api/client'
import { normalizeRanges } from '../../shared/highlight'
import { obsidianUrl, pdfUrl } from '../../shared/openLinks'
import { DOCUMENT_TYPE_BADGE, describeLocation } from '../../shared/sourceLabels'
import { HighlightedText } from '../search/components/HighlightedText'
import styles from './DocumentPage.module.css'

export function DocumentPage() {
  const { id = '' } = useParams()
  const [params] = useSearchParams()
  const q = (params.get('q') ?? '').trim()

  const { data: doc, error, isPending } = useQuery({
    queryKey: ['document', id, q],
    queryFn: ({ signal }) => getDocument(id, q, signal),
    retry: (count, err) => !(err instanceof ApiError && err.status === 404) && count < 1,
  })

  const ranges = doc ? normalizeRanges(doc.highlights, doc.content.length) : []
  const contentRef = useRef<HTMLDivElement>(null)
  const [current, setCurrent] = useState(0)

  // Another document or query: start again from the first match.
  const viewKey = `${id}?${q}`
  const [lastViewKey, setLastViewKey] = useState(viewKey)
  if (viewKey !== lastViewKey) {
    setLastViewKey(viewKey)
    setCurrent(0)
  }

  // Scroll the current match into view (the first one without animation).
  useEffect(() => {
    const marks = contentRef.current?.querySelectorAll('mark')
    marks?.[current]?.scrollIntoView({ block: 'center', behavior: current === 0 ? 'auto' : 'smooth' })
  }, [current, doc])

  useEffect(() => {
    if (doc) document.title = `${doc.title} · Search Engine`
  }, [doc])

  const backTo = q ? `/?q=${encodeURIComponent(q)}` : '/'

  if (isPending) {
    return (
      <main className={styles.page}>
        <p className={styles.muted}>Loading…</p>
      </main>
    )
  }

  if (error || !doc) {
    const notFound = error instanceof ApiError && error.status === 404
    return (
      <main className={styles.page}>
        <h1 className={styles.title}>{notFound ? 'Document not found' : 'Could not open the document'}</h1>
        <p className={styles.muted}>
          {notFound ? 'Its source may have been deleted or re-indexed.' : error?.message}
        </p>
        <Link to={backTo}>← Back to search</Link>
      </main>
    )
  }

  const obsidian = obsidianUrl(doc.source, doc.location)
  // fileUrl is a backend path ("/api/documents/7/file"): it must point at the API server.
  const pdf = doc.location.type === 'pdf' ? pdfUrl(doc.fileUrl && apiUrl(doc.fileUrl), doc.location.page) : undefined
  const web = doc.location.type === 'web' ? doc.location.url : undefined

  return (
    <main className={styles.page}>
      <Link to={backTo} className={styles.back}>
        ← Back to results
      </Link>

      <p className={styles.origin}>
        <span className={styles.badge}>{DOCUMENT_TYPE_BADGE[doc.location.type]}</span>
        <span>{doc.source.name}</span>
        <span className={styles.location}>› {describeLocation(doc.location)}</span>
      </p>

      <div className={styles.headerRow}>
        <h1 className={styles.title}>{doc.title}</h1>
        <div className={styles.actions}>
          {web && (
            <a className={styles.action} href={web} target="_blank" rel="noopener noreferrer">
              Open page ↗
            </a>
          )}
          {pdf && (
            <a className={styles.action} href={pdf} target="_blank" rel="noopener noreferrer">
              Open PDF{doc.location.page ? ` at page ${doc.location.page}` : ''} ↗
            </a>
          )}
          {obsidian && (
            <a className={styles.action} href={obsidian}>
              Open in Obsidian
            </a>
          )}
        </div>
      </div>

      {doc.location.type === 'pdf' && !pdf && (
        <p className={styles.note}>
          Showing the text extracted from the PDF{doc.location.page ? `; the best match is on page ${doc.location.page}` : ''}.
        </p>
      )}

      {q && (
        <div className={styles.matchBar}>
          <span aria-live="polite">
            {ranges.length === 0
              ? `No exact matches for “${q}” in this text.`
              : `Match ${current + 1} of ${ranges.length} for “${q}”`}
          </span>
          {ranges.length > 1 && (
            <span className={styles.matchButtons}>
              <button
                type="button"
                className={styles.action}
                onClick={() => setCurrent((i) => (i - 1 + ranges.length) % ranges.length)}
              >
                ‹ Previous
              </button>
              <button type="button" className={styles.action} onClick={() => setCurrent((i) => (i + 1) % ranges.length)}>
                Next ›
              </button>
            </span>
          )}
        </div>
      )}

      <div
        ref={contentRef}
        className={doc.location.type === 'markdown' || doc.location.type === 'text' ? `${styles.content} ${styles.mono}` : styles.content}
      >
        <HighlightedText text={doc.content} ranges={ranges} activeIndex={current} activeClassName={styles.currentMark} />
      </div>
    </main>
  )
}
