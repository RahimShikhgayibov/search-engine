/**
 * Which page buttons to show. With few pages, all of them; with many, the
 * first, the last and a window around the current one, with gaps between:
 *
 *   pageWindow(6, 20) -> [1, 'gap', 5, 6, 7, 'gap', 20]
 */
export type PageItem = number | 'gap'

export function totalPages(total: number, pageSize: number): number {
  return Math.max(1, Math.ceil(total / pageSize))
}

export function pageWindow(current: number, total: number, radius = 1): PageItem[] {
  // Small enough to show every page: 1 2 3 4 5 6 7
  if (total <= 5 + radius * 2) {
    return Array.from({ length: total }, (_, i) => i + 1)
  }

  const start = Math.max(2, current - radius)
  const end = Math.min(total - 1, current + radius)
  const items: PageItem[] = [1]

  if (start > 2) items.push('gap')
  for (let page = start; page <= end; page++) items.push(page)
  if (end < total - 1) items.push('gap')

  items.push(total)
  return items
}
