import { describe, expect, it } from 'vitest'
import { pageWindow, totalPages } from './pagination'

describe('totalPages', () => {
  it('rounds up', () => {
    expect(totalPages(11, 5)).toBe(3)
    expect(totalPages(10, 5)).toBe(2)
  })

  it('is at least 1, even with no results', () => {
    expect(totalPages(0, 5)).toBe(1)
  })
})

describe('pageWindow', () => {
  it('shows every page when there are few', () => {
    expect(pageWindow(1, 3)).toEqual([1, 2, 3])
    expect(pageWindow(4, 7)).toEqual([1, 2, 3, 4, 5, 6, 7])
  })

  it('shows a window with gaps in the middle', () => {
    expect(pageWindow(6, 20)).toEqual([1, 'gap', 5, 6, 7, 'gap', 20])
  })

  it('has no gap next to the first page', () => {
    expect(pageWindow(2, 20)).toEqual([1, 2, 3, 'gap', 20])
  })

  it('has no gap next to the last page', () => {
    expect(pageWindow(19, 20)).toEqual([1, 'gap', 18, 19, 20])
  })
})
