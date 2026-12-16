import { describe, expect, it } from 'vitest'
import { formatSearchState, parseSearchState } from './useUrlSearchState'

describe('parseSearchState', () => {
  it('reads q, page and source', () => {
    expect(parseSearchState('?q=fuzzy&page=2&source=src-notes')).toEqual({ q: 'fuzzy', page: 2, source: 'src-notes' })
  })

  it('defaults to an empty query on page 1 in all sources', () => {
    expect(parseSearchState('')).toEqual({ q: '', page: 1, source: '' })
  })

  it('falls back to page 1 for nonsense pages', () => {
    expect(parseSearchState('?q=a&page=abc').page).toBe(1)
    expect(parseSearchState('?q=a&page=0').page).toBe(1)
    expect(parseSearchState('?q=a&page=-3').page).toBe(1)
  })

  it('decodes and trims the query', () => {
    expect(parseSearchState('?q=%20binary%20search%20').q).toBe('binary search')
  })

  it('accepts URLSearchParams too', () => {
    expect(parseSearchState(new URLSearchParams('q=trie')).q).toBe('trie')
  })
})

describe('formatSearchState', () => {
  it('leaves defaults out of the URL', () => {
    expect(formatSearchState({ q: 'trie', page: 1, source: '' }).toString()).toBe('q=trie')
  })

  it('keeps page and source when set', () => {
    expect(formatSearchState({ q: 'trie', page: 3, source: 'src-pdfs' }).toString()).toBe('q=trie&page=3&source=src-pdfs')
  })

  it('round-trips through parse', () => {
    const state = { q: 'şəhər', page: 2, source: 'src-site' }
    expect(parseSearchState(formatSearchState(state))).toEqual(state)
  })
})
