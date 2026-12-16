import { describe, expect, it } from 'vitest'
import { normalizeRanges, splitByRanges } from './highlight'

describe('splitByRanges', () => {
  it('returns the whole text when there are no ranges', () => {
    expect(splitByRanges('hello', [])).toEqual([{ text: 'hello', highlighted: false }])
  })

  it('highlights a range in the middle', () => {
    expect(splitByRanges('Binary search explained', [{ start: 7, end: 13 }])).toEqual([
      { text: 'Binary ', highlighted: false },
      { text: 'search', highlighted: true },
      { text: ' explained', highlighted: false },
    ])
  })

  it('highlights ranges at the very start and end', () => {
    expect(splitByRanges('abc', [{ start: 0, end: 1 }, { start: 2, end: 3 }])).toEqual([
      { text: 'a', highlighted: true },
      { text: 'b', highlighted: false },
      { text: 'c', highlighted: true },
    ])
  })

  it('handles unsorted and overlapping ranges', () => {
    expect(splitByRanges('abcdef', [{ start: 3, end: 5 }, { start: 1, end: 4 }])).toEqual([
      { text: 'a', highlighted: false },
      { text: 'bcde', highlighted: true },
      { text: 'f', highlighted: false },
    ])
  })

  it('survives ranges outside the text', () => {
    expect(splitByRanges('abc', [{ start: 2, end: 99 }, { start: -5, end: 0 }])).toEqual([
      { text: 'ab', highlighted: false },
      { text: 'c', highlighted: true },
    ])
  })

  it('handles an empty text', () => {
    expect(splitByRanges('', [{ start: 0, end: 3 }])).toEqual([])
  })
})

describe('normalizeRanges', () => {
  it('merges touching ranges and drops empty ones', () => {
    expect(
      normalizeRanges(
        [
          { start: 0, end: 2 },
          { start: 2, end: 4 },
          { start: 5, end: 5 },
        ],
        10,
      ),
    ).toEqual([{ start: 0, end: 4 }])
  })
})
