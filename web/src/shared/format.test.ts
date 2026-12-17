import { describe, expect, it } from 'vitest'
import { formatScore } from './format'

describe('formatScore', () => {
  it('rounds real BM25 scores to two decimals', () => {
    expect(formatScore(1.8558097818102193)).toBe('1.86')
    expect(formatScore(0.5)).toBe('0.50')
  })

  it('keeps whole numbers (the mock) as they are', () => {
    expect(formatScore(3)).toBe('3')
  })
})
