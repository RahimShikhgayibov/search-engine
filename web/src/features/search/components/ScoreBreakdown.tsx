/**
 * Debug panel for one result: which factors built its score.
 *
 *   Title matches     ████████████░░░░░░  2   (1 × 2)
 *   Snippet matches   ██████░░░░░░░░░░░░  1   (1 × 1)
 *                                     = 3
 *
 * Each bar is that factor's share of the score. This is where the backend's
 * ranking (TF-IDF, BM25, fuzzy penalties) becomes visible.
 */
import type { ScoreFactor } from '../../../api/types'
import styles from './ScoreBreakdown.module.css'

interface ScoreBreakdownProps {
  score: number
  factors: ScoreFactor[]
}

/** Short numbers: 3, 2.5, 1.39 (never 1.3900000001). */
function formatScore(value: number): string {
  return Number(value.toFixed(2)).toString()
}

export function ScoreBreakdown({ score, factors }: ScoreBreakdownProps) {
  // Bars are relative to the largest factor so small scores still show.
  const largest = Math.max(...factors.map((f) => Math.abs(f.value)), Number.EPSILON)
  const sum = factors.reduce((total, f) => total + f.value, 0)
  // The contract says factors add up to the score; say so if they don't,
  // it usually means a bug in the ranking code.
  const mismatch = Math.abs(sum - score) > 1e-6

  return (
    <div className={styles.panel}>
      <table className={styles.table}>
        <caption className={styles.caption}>How this score was built</caption>
        <tbody>
          {factors.map((factor, index) => (
            <tr key={`${factor.label}-${index}`}>
              <th scope="row" className={styles.label}>
                {factor.label}
              </th>
              <td className={styles.barCell} aria-hidden="true">
                <div
                  className={factor.value < 0 ? `${styles.bar} ${styles.negative}` : styles.bar}
                  style={{ width: `${(Math.abs(factor.value) / largest) * 100}%` }}
                />
              </td>
              <td className={styles.value}>{formatScore(factor.value)}</td>
              <td className={styles.detail}>{factor.detail}</td>
            </tr>
          ))}
        </tbody>
        <tfoot>
          <tr>
            <th scope="row" className={styles.label}>
              Total
            </th>
            <td />
            <td className={`${styles.value} ${styles.total}`}>{formatScore(score)}</td>
            <td className={styles.detail}>{mismatch && <span className={styles.warn}>factors sum to {formatScore(sum)}</span>}</td>
          </tr>
        </tfoot>
      </table>
    </div>
  )
}
