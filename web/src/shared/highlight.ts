/**
 * Turns a text and a list of [start, end) ranges into pieces to render:
 *
 *   splitByRanges("Fuzzy search", [{ start: 0, end: 5 }])
 *   -> [{ text: "Fuzzy", highlighted: true }, { text: " search", highlighted: false }]
 *
 * The backend decides the ranges, so this function must survive anything it
 * sends: unsorted ranges, overlapping ranges, empty ranges and ranges that
 * run past the end of the text are all handled.
 */
export interface Range {
  start: number
  end: number
}

export interface Segment {
  text: string
  highlighted: boolean
}

/** Clamps ranges to the text, drops empty ones, sorts and merges overlaps. */
export function normalizeRanges(ranges: Range[], textLength: number): Range[] {
  const clamped = ranges
    .map((r) => ({
      start: Math.max(0, Math.min(r.start, textLength)),
      end: Math.max(0, Math.min(r.end, textLength)),
    }))
    .filter((r) => r.end > r.start)
    .sort((a, b) => a.start - b.start)

  const merged: Range[] = []
  for (const range of clamped) {
    const last = merged.at(-1)
    // Touching or overlapping: extend the previous range instead of adding.
    if (last && range.start <= last.end) {
      last.end = Math.max(last.end, range.end)
    } else {
      merged.push({ ...range })
    }
  }
  return merged
}

export function splitByRanges(text: string, ranges: Range[]): Segment[] {
  const segments: Segment[] = []
  let cursor = 0
  for (const { start, end } of normalizeRanges(ranges, text.length)) {
    if (start > cursor) segments.push({ text: text.slice(cursor, start), highlighted: false })
    segments.push({ text: text.slice(start, end), highlighted: true })
    cursor = end
  }
  if (cursor < text.length) segments.push({ text: text.slice(cursor), highlighted: false })
  return segments
}
