import { describe, expect, it } from 'vitest'
import { MAX_FILE_BYTES, folderName, formatBytes, isSupportedFile, vaultNotes } from './fileFilters'

const f = (name: string, path = '', size = 100) => ({ name, size, webkitRelativePath: path })

describe('isSupportedFile', () => {
  it('accepts PDF, TXT and MD in any case', () => {
    expect(isSupportedFile(f('a.pdf'))).toBe(true)
    expect(isSupportedFile(f('b.TXT'))).toBe(true)
    expect(isSupportedFile(f('c.md'))).toBe(true)
  })

  it('rejects other types and files that are too big', () => {
    expect(isSupportedFile(f('photo.png'))).toBe(false)
    expect(isSupportedFile(f('noext'))).toBe(false)
    expect(isSupportedFile(f('big.pdf', '', MAX_FILE_BYTES + 1))).toBe(false)
  })
})

describe('vaultNotes', () => {
  it('keeps notes and drops Obsidian settings, trash and attachments', () => {
    const files = [
      f('Joins.md', 'Study/SQL/Joins.md'),
      f('app.json', 'Study/.obsidian/app.json'),
      f('workspace.md', 'Study/.obsidian/workspace.md'),
      f('old.md', 'Study/.trash/old.md'),
      f('diagram.png', 'Study/SQL/diagram.png'),
    ]
    expect(vaultNotes(files).map((x) => x.webkitRelativePath)).toEqual(['Study/SQL/Joins.md'])
  })
})

describe('folderName', () => {
  it('takes the top folder of the first file', () => {
    expect(folderName([f('Joins.md', 'Study/SQL/Joins.md')])).toBe('Study')
  })

  it('is empty without folder paths', () => {
    expect(folderName([f('a.md')])).toBe('')
    expect(folderName([])).toBe('')
  })
})

describe('formatBytes', () => {
  it('picks a readable unit', () => {
    expect(formatBytes(512)).toBe('512 B')
    expect(formatBytes(1536)).toBe('1.5 KB')
    expect(formatBytes(3 * 1024 * 1024)).toBe('3.0 MB')
  })
})
