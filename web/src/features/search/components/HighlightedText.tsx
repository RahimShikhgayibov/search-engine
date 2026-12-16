/**
 * Renders text with some parts marked, e.g. the words that matched a search.
 * Uses <mark>, the HTML element made for exactly this (screen readers know it).
 */
import { splitByRanges, type Range } from '../../../shared/highlight'

interface HighlightedTextProps {
  text: string
  ranges: Range[]
}

export function HighlightedText({ text, ranges }: HighlightedTextProps) {
  return (
    <>
      {splitByRanges(text, ranges).map((segment, index) =>
        // Index keys are fine here: segments are rebuilt from scratch on
        // every render and never reordered.
        segment.highlighted ? <mark key={index}>{segment.text}</mark> : <span key={index}>{segment.text}</span>,
      )}
    </>
  )
}
