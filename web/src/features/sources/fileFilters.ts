/**
 * Which picked files are worth sending. The backend checks again; filtering
 * here keeps uploads small (a vault folder can hold images, PDFs, settings).
 */

/** Same limit as the backend: big enough for textbooks full of pictures. */
export const MAX_FILE_BYTES = 100 * 1024 * 1024
export const FILE_ACCEPT = '.pdf,.txt,.md'

/** Anything with a name and, for folder picks, a path inside the folder. */
export interface PickedFile {
  name: string
  size: number
  webkitRelativePath?: string
}

function extension(name: string): string {
  const dot = name.lastIndexOf('.')
  return dot === -1 ? '' : name.slice(dot + 1).toLowerCase()
}

export function isSupportedFile(file: PickedFile): boolean {
  return ['pdf', 'txt', 'md'].includes(extension(file.name)) && file.size <= MAX_FILE_BYTES
}

/** "Study/.obsidian/app.json" -> true: Obsidian's own files, not notes. */
function isObsidianInternal(path: string): boolean {
  return path.split('/').some((part) => part === '.obsidian' || part === '.trash')
}

/** Markdown notes of a picked vault folder, without Obsidian's own files. */
export function vaultNotes<T extends PickedFile>(files: T[]): T[] {
  return files.filter(
    (file) =>
      extension(file.name) === 'md' &&
      file.size <= MAX_FILE_BYTES &&
      !isObsidianInternal(file.webkitRelativePath || file.name),
  )
}

/** The picked folder's name: "Study/SQL/Joins.md" -> "Study". */
export function folderName(files: PickedFile[]): string {
  const path = files[0]?.webkitRelativePath ?? ''
  return path.includes('/') ? path.split('/')[0] : ''
}

/** 1536 -> "1.5 KB" */
export function formatBytes(bytes: number): string {
  if (bytes < 1024) return `${bytes} B`
  if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KB`
  return `${(bytes / 1024 / 1024).toFixed(1)} MB`
}
