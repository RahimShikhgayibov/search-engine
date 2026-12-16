import { describe, expect, it } from 'vitest'
import { describeLocation } from '../shared/sourceLabels'
import { findAll, makeSnippet, stripMarkdown, words } from './text'

describe('findAll', () => {
  it('finds every match, ignoring case', () => {
    expect(findAll('Search and SEARCH', 'search')).toEqual([
      { start: 0, end: 6 },
      { start: 11, end: 17 },
    ])
  })

  it('finds nothing for an empty needle', () => {
    expect(findAll('abc', '')).toEqual([])
  })
})

describe('makeSnippet', () => {
  const long = `${'intro words here '.repeat(10)}the needle is here ${'outro words '.repeat(20)}`

  it('returns short text as it is', () => {
    expect(makeSnippet('short text', 'text')).toBe('short text')
  })

  it('centres on the match and marks cut text with …', () => {
    const snippet = makeSnippet(long, 'needle')
    expect(snippet.startsWith('…')).toBe(true)
    expect(snippet.endsWith('…')).toBe(true)
    expect(snippet).toContain('needle')
    expect(snippet.length).toBeLessThanOrEqual(182)
  })

  it('starts at the beginning when there is no match', () => {
    expect(makeSnippet(long, 'missing').startsWith('intro')).toBe(true)
  })
})

describe('words', () => {
  it('keeps Azerbaijani letters', () => {
    expect(words('Şəhər və ölkə')).toEqual(['şəhər', 'ölkə'])
  })
})

describe('describeLocation', () => {
  it('shows host and path for web pages', () => {
    expect(describeLocation({ type: 'web', url: 'https://a.example.org/docs/x' })).toBe('a.example.org/docs/x')
  })

  it('adds the page for PDFs', () => {
    expect(describeLocation({ type: 'pdf', path: 'lecture.pdf', page: 4 })).toBe('lecture.pdf · page 4')
  })

  it('shows the path for notes', () => {
    expect(describeLocation({ type: 'markdown', path: 'SQL/Joins.md' })).toBe('SQL/Joins.md')
  })
})

describe('stripMarkdown', () => {
  it('removes headings, emphasis and turns wiki links into text', () => {
    expect(stripMarkdown('# Title\n\nSee **bold** and [[Joins|SQL joins]] or [[Index]].')).toBe(
      'Title\n\nSee bold and SQL joins or Index.',
    )
  })

  it('drops YAML front matter', () => {
    expect(stripMarkdown('---\ntags: [sql]\n---\nBody')).toBe('Body')
  })
})
