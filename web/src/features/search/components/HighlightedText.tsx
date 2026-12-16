/**
 * Renders text with some parts marked, e.g. the words that matched a search.
 * Uses <mark>, the HTML element made for exactly this (screen readers know it).
 *
 * Optionally one mark is "active" (the document viewer's current match):
 * it gets `activeClassName`.
 */
import { splitByRanges, type Range } from '../../../shared/highlight'

interface HighlightedTextProps {
  text: string
  ranges: Range[]
  /** Index of the mark to emphasise (0 = first mark). */
  activeIndex?: number
  activeClassName?: string
}

export function HighlightedText({ text, ranges, activeIndex, activeClassName }: HighlightedTextProps) {
  const segments = splitByRanges(text, ranges)

  // Number the marks 0, 1, 2, ... so one of them can be the active one.
  const markNumbers: number[] = []
  let marks = 0
  for (const segment of segments) {
    markNumbers.push(segment.highlighted ? marks++ : -1)
  }

  return (
    <>
      {segments.map((segment, index) =>
        // Index keys are fine here: segments are rebuilt from scratch on
        // every render and never reordered.
        segment.highlighted ? (
          <mark key={index} className={markNumbers[index] === activeIndex ? activeClassName : undefined}>
            {segment.text}
          </mark>
        ) : (
          <span key={index}>{segment.text}</span>
        ),
      )}
    </>
  )
}
