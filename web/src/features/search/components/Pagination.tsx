/**
 * Page buttons: « Previous  1 … 5 [6] 7 … 20  Next »
 * Renders nothing when everything fits on one page.
 */
import { pageWindow, totalPages } from '../../../shared/pagination'
import styles from './Pagination.module.css'

interface PaginationProps {
  page: number
  total: number
  pageSize: number
  onPageChange: (page: number) => void
}

export function Pagination({ page, total, pageSize, onPageChange }: PaginationProps) {
  const pages = totalPages(total, pageSize)
  if (pages <= 1) return null

  return (
    <nav className={styles.nav} aria-label="Pagination">
      <button
        type="button"
        className={styles.button}
        disabled={page <= 1}
        onClick={() => onPageChange(page - 1)}
      >
        ‹ Previous
      </button>

      <ol className={styles.pages}>
        {pageWindow(page, pages).map((item, index) =>
          item === 'gap' ? (
            <li key={`gap-${index}`} className={styles.gap} aria-hidden="true">
              …
            </li>
          ) : (
            <li key={item}>
              <button
                type="button"
                className={item === page ? `${styles.button} ${styles.current}` : styles.button}
                // Screen readers announce which page is the current one.
                aria-current={item === page ? 'page' : undefined}
                aria-label={`Page ${item}`}
                onClick={() => onPageChange(item)}
              >
                {item}
              </button>
            </li>
          ),
        )}
      </ol>

      <button
        type="button"
        className={styles.button}
        disabled={page >= pages}
        onClick={() => onPageChange(page + 1)}
      >
        Next ›
      </button>
    </nav>
  )
}
