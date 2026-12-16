import { describe, expect, it } from 'vitest'
import { documentPath, obsidianUrl, pdfUrl } from './openLinks'

describe('obsidianUrl', () => {
  const vault = { id: 's', name: 'Notes', kind: 'obsidian' as const, vaultName: 'My Study' }

  it('builds an obsidian:// link without the .md extension', () => {
    expect(obsidianUrl(vault, { type: 'markdown', path: 'SQL/Lateral join.md' })).toBe(
      'obsidian://open?vault=My%20Study&file=SQL%2FLateral%20join',
    )
  })

  it('is undefined for other sources or without a vault name', () => {
    expect(obsidianUrl({ ...vault, kind: 'files' }, { type: 'markdown', path: 'a.md' })).toBeUndefined()
    expect(obsidianUrl({ ...vault, vaultName: undefined }, { type: 'markdown', path: 'a.md' })).toBeUndefined()
  })
})

describe('pdfUrl', () => {
  it('adds the page anchor', () => {
    expect(pdfUrl('/api/documents/5/file', 4)).toBe('/api/documents/5/file#page=4')
  })

  it('is undefined without a file', () => {
    expect(pdfUrl(undefined, 4)).toBeUndefined()
  })
})

describe('documentPath', () => {
  it('keeps the query for highlighting', () => {
    expect(documentPath('doc 1', 'şəhər')).toBe('/documents/doc%201?q=%C5%9F%C9%99h%C9%99r')
  })

  it('has no query string without q', () => {
    expect(documentPath('7', '')).toBe('/documents/7')
  })
})
