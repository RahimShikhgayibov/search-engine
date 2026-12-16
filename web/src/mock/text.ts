/**
 * Tiny text helpers for the mock. Deliberately simple (substring matching):
 * real tokenizing and matching is backend work.
 */
import type { TextRange } from '../api/types'

/** Every [start, end) position where `needle` occurs in `text` (case-insensitive). */
export function findAll(text: string, needle: string): TextRange[] {
  const ranges: TextRange[] = []
  if (needle === '') return ranges
  const haystack = text.toLowerCase()
  const lowerNeedle = needle.toLowerCase()
  let from = 0
  while (true) {
    const index = haystack.indexOf(lowerNeedle, from)
    if (index === -1) break
    ranges.push({ start: index, end: index + lowerNeedle.length })
    from = index + lowerNeedle.length
  }
  return ranges
}

/**
 * Markdown -> plain text for snippets: drops heading marks, emphasis and
 * code ticks, and turns Obsidian [[links|labels]] into their text.
 * The backend does the same, so snippets never show raw Markdown.
 */
export function stripMarkdown(markdown: string): string {
  return markdown
    .replace(/^---\n[\s\S]*?\n---\n/, '') // YAML front matter
    .replace(/!?\[\[([^\]|]+)\|([^\]]+)\]\]/g, '$2') // [[note|label]] -> label
    .replace(/!?\[\[([^\]]+)\]\]/g, '$1') // [[note]] -> note
    .replace(/\[([^\]]+)\]\([^)]+\)/g, '$1') // [text](url) -> text
    .replace(/^#{1,6}\s+/gm, '') // # headings
    .replace(/(\*\*|__|\*|`)/g, '') // emphasis, code
}

const SNIPPET_LENGTH = 180
const CONTEXT_BEFORE = 60

/**
 * A short piece of `content` around the first match of `needle`, cut at
 * word boundaries, with "…" where text was dropped.
 */
export function makeSnippet(content: string, needle: string): string {
  const text = content.replace(/\s+/g, ' ').trim()
  if (text.length <= SNIPPET_LENGTH) return text

  const hit = needle ? text.toLowerCase().indexOf(needle.toLowerCase()) : -1
  let start = hit > CONTEXT_BEFORE ? hit - CONTEXT_BEFORE : 0
  // Move forward to the start of a word, so the snippet doesn't begin mid-word.
  if (start > 0) {
    const space = text.indexOf(' ', start)
    if (space !== -1 && space < hit) start = space + 1
  }
  let end = Math.min(text.length, start + SNIPPET_LENGTH)
  if (end < text.length) {
    const space = text.lastIndexOf(' ', end)
    if (space > start) end = space
  }
  return `${start > 0 ? '…' : ''}${text.slice(start, end)}${end < text.length ? '…' : ''}`
}

/** Every distinct lowercase word of 3+ letters (Latin or Azerbaijani letters). */
export function words(text: string): string[] {
  return text.toLowerCase().match(/[a-zəğıöşüç][a-zəğıöşüç-]{2,}/g)?.filter((w) => !w.endsWith('-')) ?? []
}
