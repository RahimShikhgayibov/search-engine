import { describe, expect, it } from 'vitest'
import type { Source } from '../../api/types'
import { sourceNotice, statusLabel } from './sourceNotice'

const source = (patch: Partial<Source>): Source => ({
  id: 's1',
  name: 'Course',
  kind: 'files',
  status: 'ready',
  documentCount: 2,
  createdAt: '2026-12-17T10:00:00Z',
  ...patch,
})

describe('sourceNotice', () => {
  it('shows nothing for a source without problems', () => {
    expect(sourceNotice(source({}))).toBeNull()
    expect(sourceNotice(source({ status: 'indexing' }))).toBeNull()
  })

  it('shows the error of a failed source', () => {
    expect(sourceNotice(source({ status: 'failed', error: 'No text found to search.' }))).toEqual({
      tone: 'error',
      text: 'No text found to search.',
    })
  })

  it('shows the warning of a ready source', () => {
    expect(sourceNotice(source({ warning: '1 PDF has (almost) no text to search' }))).toEqual({
      tone: 'warning',
      text: '1 PDF has (almost) no text to search',
    })
  })

  it('ignores an old warning while the source is indexing again', () => {
    expect(sourceNotice(source({ status: 'indexing', warning: 'old' }))).toBeNull()
  })
})

describe('statusLabel', () => {
  it('says when a ready source has warnings', () => {
    expect(statusLabel(source({}))).toBe('Ready')
    expect(statusLabel(source({ warning: 'x' }))).toBe('Ready, with warnings')
    expect(statusLabel(source({ status: 'indexing', warning: 'x' }))).toBe('Indexing…')
    expect(statusLabel(source({ status: 'failed' }))).toBe('Failed')
  })
})
