import { describe, expect, it } from 'vitest'
import { parseSearchState } from './useUrlSearchState'

describe('parseSearchState', () => {
  it('reads q and page', () => {
    expect(parseSearchState('?q=fuzzy&page=2')).toEqual({ q: 'fuzzy', page: 2 })
  })

  it('defaults to an empty query on page 1', () => {
    expect(parseSearchState('')).toEqual({ q: '', page: 1 })
  })

  it('falls back to page 1 for nonsense pages', () => {
    expect(parseSearchState('?q=a&page=abc').page).toBe(1)
    expect(parseSearchState('?q=a&page=0').page).toBe(1)
    expect(parseSearchState('?q=a&page=-3').page).toBe(1)
  })

  it('decodes and trims the query', () => {
    expect(parseSearchState('?q=%20binary%20search%20').q).toBe('binary search')
  })
})
