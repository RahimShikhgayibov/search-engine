/**
 * Live folders, the small rules the UI needs before and after adding one.
 *
 * normalizeFolderInput mirrors the backend (watch/folder_scan.cpp), so the
 * form can show which path the server will read before it is sent.
 */
import type { Source } from '../../api/types'

/**
 * What a user pastes -> the Linux path the server reads:
 *   C:\Users\Rahim\Notes      -> /mnt/c/Users/Rahim/Notes   (Windows path, seen from WSL)
 *   "C:\My Notes"             -> /mnt/c/My Notes            (Explorer's "Copy as path" adds quotes)
 *   /home/rahim/Notes/        -> /home/rahim/Notes
 */
export function normalizeFolderInput(input: string): string {
  let text = input.trim()
  if (text.length >= 2 && text.startsWith('"') && text.endsWith('"')) text = text.slice(1, -1).trim()

  const windows = /^([A-Za-z]):([\\/].*)?$/.exec(text)
  if (windows) {
    const rest = (windows[2] ?? '').replaceAll('\\', '/')
    text = `/mnt/${windows[1].toLowerCase()}${rest}`
  }
  while (text.length > 1 && text.endsWith('/')) text = text.slice(0, -1)
  return text
}

/** Under WSL2, Windows drives are /mnt/c, /mnt/d...: watched by polling. */
export function isWindowsDrive(path: string): boolean {
  return path === '/mnt' || path.startsWith('/mnt/')
}

/** "every 3 s", "every 0.5 s", "every 2 min". */
export function formatInterval(ms: number): string {
  const seconds = ms / 1000
  if (seconds >= 60 && seconds % 60 === 0) return `every ${seconds / 60} min`
  return `every ${Number(seconds.toFixed(1))} s`
}

/** How a live folder notices changes, in words for its card. */
export function watchingLabel(source: Source, pollIntervalMs: number): string {
  if (!source.folder) return ''
  return source.watching === 'poll'
    ? `checked ${formatInterval(pollIntervalMs)}`
    : 'changes show up at once'
}
