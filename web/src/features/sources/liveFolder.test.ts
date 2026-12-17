import { describe, expect, it } from 'vitest'
import type { Source } from '../../api/types'
import { formatInterval, isWindowsDrive, normalizeFolderInput, watchingLabel } from './liveFolder'

describe('normalizeFolderInput', () => {
  it('turns Windows paths into WSL paths', () => {
    expect(normalizeFolderInput('C:\\Users\\Rahim\\Obsidian\\Study')).toBe('/mnt/c/Users/Rahim/Obsidian/Study')
    expect(normalizeFolderInput('d:/Notes')).toBe('/mnt/d/Notes')
    expect(normalizeFolderInput('C:\\')).toBe('/mnt/c')
    expect(normalizeFolderInput('E:')).toBe('/mnt/e')
  })

  it('drops quotes, spaces and trailing slashes', () => {
    expect(normalizeFolderInput('  "C:\\My Notes\\"  ')).toBe('/mnt/c/My Notes')
    expect(normalizeFolderInput('/home/rahim/Notes/')).toBe('/home/rahim/Notes')
    expect(normalizeFolderInput('/')).toBe('/')
    expect(normalizeFolderInput('   ')).toBe('')
  })

  it('keeps Linux paths as they are', () => {
    expect(normalizeFolderInput('/home/rahim/Şəhər')).toBe('/home/rahim/Şəhər')
  })
})

describe('isWindowsDrive', () => {
  it('knows where WSL mounts Windows drives', () => {
    expect(isWindowsDrive('/mnt/c/Users/Rahim')).toBe(true)
    expect(isWindowsDrive('/mnt')).toBe(true)
    expect(isWindowsDrive('/home/rahim')).toBe(false)
    expect(isWindowsDrive('/mntx')).toBe(false)
  })
})

describe('watchingLabel', () => {
  const live = (patch: Partial<Source>): Source => ({
    id: 's1',
    name: 'Study',
    kind: 'obsidian',
    status: 'ready',
    documentCount: 3,
    createdAt: '2026-12-17T10:00:00Z',
    folder: '/home/rahim/Study',
    ...patch,
  })

  it('says how changes are noticed', () => {
    expect(watchingLabel(live({ watching: 'inotify' }), 3000)).toBe('changes show up at once')
    expect(watchingLabel(live({ watching: 'poll' }), 3000)).toBe('checked every 3 s')
    expect(watchingLabel(live({ watching: 'poll' }), 500)).toBe('checked every 0.5 s')
    expect(watchingLabel(live({ folder: undefined }), 3000)).toBe('')
  })

  it('formats intervals', () => {
    expect(formatInterval(120000)).toBe('every 2 min')
    expect(formatInterval(90000)).toBe('every 90 s')
  })
})
