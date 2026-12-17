/** BM25 scores are long decimals: 1.8558097818102193 -> "1.86"; whole numbers stay whole. */
export function formatScore(score: number): string {
  return Number.isInteger(score) ? String(score) : score.toFixed(2)
}
