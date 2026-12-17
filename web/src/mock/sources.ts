/**
 * Mock source management.
 *
 * Indexing is simulated: a new source starts as "indexing" and becomes
 * "ready" a moment later, just like the real backend works in the background.
 *
 * What the mock really does:
 *   .md / .txt   read in the browser, so their text is truly searchable
 *   .pdf         only the file name is searchable (text extraction = backend)
 *   websites     can't be crawled from a browser (CORS), so a few placeholder
 *                pages are created; crawling is backend work
 *   live folders a browser can't read a folder by its path, so a placeholder
 *                note is created; reading and watching is backend work
 *
 * Dev helper: a website URL containing "fail" ends in the "failed" state.
 */
import { ApiError } from '../api/client'
import type {
  AddFolderRequest,
  AddWebsiteRequest,
  DocumentType,
  Source,
  SourcesResponse,
  UploadSourceRequest,
} from '../api/types'
import { isWindowsDrive, normalizeFolderInput } from '../features/sources/liveFolder'
import { mockDelay } from './delay'
import { findSource, newId, store, type MockDocument } from './store'

const INDEXING_MS = 1500
const CRAWL_MS = 2500
const MAX_FILE_BYTES = 100 * 1024 * 1024
export const MAX_PAGES_LIMIT = 500

function copy(source: Source): Source {
  return { ...source }
}

export async function listSources(signal?: AbortSignal): Promise<SourcesResponse> {
  await mockDelay(150, signal)
  return { sources: store.sources.map(copy) }
}

/** "SQL/Joins.md" -> "md"; no extension -> "". */
function extension(name: string): string {
  const dot = name.lastIndexOf('.')
  return dot === -1 ? '' : name.slice(dot + 1).toLowerCase()
}

const TYPE_BY_EXTENSION: Record<string, DocumentType> = { pdf: 'pdf', txt: 'text', md: 'markdown' }

/** Path of a file inside an uploaded folder, without the folder itself. */
function pathInsideFolder(file: File): string {
  const full = file.webkitRelativePath || file.name
  const slash = full.indexOf('/')
  return slash === -1 ? full : full.slice(slash + 1)
}

/** Files Obsidian keeps for itself, not notes. */
function isObsidianInternal(path: string): boolean {
  return path.startsWith('.obsidian/') || path.startsWith('.trash/') || path.includes('/.obsidian/')
}

function titleFromPath(path: string): string {
  const name = path.split('/').pop() ?? path
  const dot = name.lastIndexOf('.')
  return dot > 0 ? name.slice(0, dot) : name
}

async function toDocument(file: File, sourceId: string, kind: 'files' | 'obsidian'): Promise<MockDocument> {
  const type = TYPE_BY_EXTENSION[extension(file.name)]
  const path = kind === 'obsidian' ? pathInsideFolder(file) : file.name
  const base = { id: newId('doc'), sourceId, title: titleFromPath(path) }

  if (type === 'pdf') {
    return {
      ...base,
      content:
        `PDF file "${file.name}". In the mock, the text inside PDFs is not extracted, ` +
        'so only the file name is searchable. The backend reads the text of every page.',
      location: { type: 'pdf', path, page: 1 },
      file,
    }
  }
  return { ...base, content: await file.text(), location: { type, path } }
}

export async function uploadSource(input: UploadSourceRequest): Promise<Source> {
  await mockDelay(200)

  const accepted = input.files.filter((file) => {
    const ext = extension(file.name)
    if (file.size > MAX_FILE_BYTES) return false
    if (input.kind === 'obsidian') return ext === 'md' && !isObsidianInternal(pathInsideFolder(file))
    return ext in TYPE_BY_EXTENSION
  })
  if (accepted.length === 0) {
    throw new ApiError(
      400,
      input.kind === 'obsidian' ? 'No Markdown notes found in that folder.' : 'No supported files (PDF, TXT, MD).',
    )
  }

  const firstPath = input.files[0]?.webkitRelativePath ?? ''
  const folderName = firstPath.includes('/') ? firstPath.split('/')[0] : undefined

  const source: Source = {
    id: newId('src'),
    name: input.name.trim() || folderName || 'Uploaded files',
    kind: input.kind,
    status: 'indexing',
    documentCount: 0,
    createdAt: new Date().toISOString(),
    vaultName: input.kind === 'obsidian' ? input.vaultName?.trim() || folderName || input.name.trim() : undefined,
  }
  store.sources.unshift(source)

  // "Background indexing": read the files, then flip to ready.
  void Promise.all(accepted.map((file) => toDocument(file, source.id, input.kind))).then(async (documents) => {
    await mockDelay(INDEXING_MS)
    if (!findSource(source.id)) return // deleted while indexing
    store.documents.push(...documents)
    source.documentCount = documents.length
    source.status = 'ready'
  })

  return copy(source)
}

function placeholderPages(source: Source): MockDocument[] {
  const start = new URL(source.url!)
  const host = start.host
  const pages = [
    { slug: '', title: `${host} · Home` },
    { slug: 'about', title: `${host} · About` },
    { slug: 'docs', title: `${host} · Docs` },
  ].slice(0, Math.max(1, Math.min(source.maxPages ?? 3, 3)))

  return pages.map(({ slug, title }) => ({
    id: newId('doc'),
    sourceId: source.id,
    title,
    content:
      `Placeholder page of ${host}. A browser cannot crawl other sites, so the mock ` +
      'only creates these pages. The backend crawler downloads real pages, follows ' +
      'links on the same host and indexes their text.',
    location: { type: 'web', url: new URL(slug, start).toString() },
  }))
}

function crawl(source: Source) {
  void mockDelay(CRAWL_MS).then(() => {
    if (!findSource(source.id)) return
    store.documents = store.documents.filter((d) => d.sourceId !== source.id)
    if (source.url?.includes('fail')) {
      source.status = 'failed'
      source.error = 'Could not reach the site (simulated by the mock).'
      source.documentCount = 0
      return
    }
    const pages = placeholderPages(source)
    store.documents.push(...pages)
    source.documentCount = pages.length
    source.status = 'ready'
    source.error = undefined
  })
}

export async function addWebsite(input: AddWebsiteRequest): Promise<Source> {
  await mockDelay(200)

  let url: URL
  try {
    url = new URL(input.url.trim())
  } catch {
    throw new ApiError(400, 'That is not a valid URL.')
  }
  if (url.protocol !== 'http:' && url.protocol !== 'https:') {
    throw new ApiError(400, 'Only http:// and https:// sites can be crawled.')
  }
  if (!Number.isInteger(input.maxPages) || input.maxPages < 1 || input.maxPages > MAX_PAGES_LIMIT) {
    throw new ApiError(400, `Max pages must be between 1 and ${MAX_PAGES_LIMIT}.`)
  }

  const source: Source = {
    id: newId('src'),
    name: input.name.trim() || url.host,
    kind: 'website',
    status: 'indexing',
    documentCount: 0,
    createdAt: new Date().toISOString(),
    url: url.toString(),
    maxPages: input.maxPages,
  }
  store.sources.unshift(source)
  crawl(source)
  return copy(source)
}

export async function addFolder(input: AddFolderRequest): Promise<Source> {
  await mockDelay(200)
  const folder = normalizeFolderInput(input.path)
  if (!folder.startsWith('/')) {
    throw new ApiError(400, 'Use the folder\'s full path, e.g. /home/you/Notes or C:\\Users\\you\\Notes.')
  }
  const existing = store.sources.find((s) => s.folder === folder)
  if (existing) throw new ApiError(409, `This folder is already a source: ${existing.name}.`)

  const folderName = folder.split('/').pop() || folder
  const source: Source = {
    id: newId('src'),
    name: input.name.trim() || folderName,
    kind: input.kind,
    status: 'indexing',
    documentCount: 0,
    createdAt: new Date().toISOString(),
    vaultName: input.kind === 'obsidian' ? folderName : undefined,
    folder,
    watching: isWindowsDrive(folder) ? 'poll' : 'inotify',
  }
  store.sources.unshift(source)
  void mockDelay(INDEXING_MS).then(() => {
    if (!findSource(source.id)) return
    store.documents.push({
      id: newId('doc'),
      sourceId: source.id,
      title: 'Welcome',
      content:
        `Placeholder note for the live folder ${folder}. A browser cannot read a folder by its path, ` +
        'so the mock only creates this note. The backend reads every note in place and keeps them in sync.',
      location: { type: 'markdown', path: 'Welcome.md' },
    })
    source.documentCount = 1
    source.status = 'ready'
    source.syncedAt = new Date().toISOString()
  })
  return copy(source)
}

export async function reindexSource(id: string): Promise<Source> {
  await mockDelay(150)
  const source = findSource(id)
  if (!source) throw new ApiError(404, 'Source not found')
  source.status = 'indexing'
  source.error = undefined
  if (source.kind === 'website') {
    crawl(source)
  } else {
    // Files are already read; just pretend to rebuild the index.
    void mockDelay(INDEXING_MS).then(() => {
      if (findSource(id)) source.status = 'ready'
    })
  }
  return copy(source)
}

export async function deleteSource(id: string): Promise<void> {
  await mockDelay(150)
  if (!findSource(id)) throw new ApiError(404, 'Source not found')
  store.sources = store.sources.filter((s) => s.id !== id)
  store.documents = store.documents.filter((d) => d.sourceId !== id)
}
