/**
 * API contract between the frontend (web/) and the backend (backend/).
 *
 * This file mirrors docs/api-contract.md. If the contract changes,
 * update both places in the same commit.
 *
 *   GET    /api/search?q=&page=&pageSize=&explain=&source=
 *   GET    /api/suggest?q=&limit=
 *   GET    /api/sources
 *   POST   /api/sources/upload            (multipart: files, Obsidian vault)
 *   POST   /api/sources/website           (JSON: a site to crawl)
 *   POST   /api/sources/{id}/reindex
 *   DELETE /api/sources/{id}
 *   GET    /api/documents/{id}?q=
 *   GET    /api/documents/{id}/file       (the original PDF)
 */

// ─── Sources: where documents come from ────────────────────────────────────

/**
 * files    uploaded PDF / TXT / Markdown files
 * obsidian an Obsidian vault (a folder of Markdown notes)
 * website  pages crawled from one site
 */
export type SourceKind = 'files' | 'obsidian' | 'website'

/** indexing: being read/crawled now. ready: searchable. failed: see `error`. */
export type SourceStatus = 'indexing' | 'ready' | 'failed'

export interface Source {
  id: string
  name: string
  kind: SourceKind
  status: SourceStatus
  /** Documents (files, notes, pages) indexed so far. */
  documentCount: number
  /** ISO 8601, e.g. "2026-12-16T10:00:00Z". */
  createdAt: string
  /** Why indexing failed. Only when status is "failed". */
  error?: string
  /**
   * Ready, but worth knowing: files that could not be read, or PDFs with
   * (almost) no text, e.g. scanned pages. Only when status is "ready".
   */
  warning?: string
  /** website only: where the crawl starts. */
  url?: string
  /** website only: crawl stops after this many pages. */
  maxPages?: number
  /** obsidian only: the vault's name, used for obsidian:// links. */
  vaultName?: string
  /**
   * Live folders only: read in place from this folder on the server's
   * computer and kept up to date while it changes.
   */
  folder?: string
  /** Live folders: "inotify" = changes seen at once; "poll" = looked at every few seconds. */
  watching?: 'inotify' | 'poll'
  /** Live folders: last time a change was picked up (ISO 8601). */
  syncedAt?: string
}

/** The few source fields repeated on every search result. */
export interface SourceRef {
  id: string
  name: string
  kind: SourceKind
  vaultName?: string
}

export interface SourcesResponse {
  sources: Source[]
}

/** Body of POST /api/sources/website. */
export interface AddWebsiteRequest {
  name: string
  /** Start page. Only pages on the same host are crawled. */
  url: string
  /** 1..500 */
  maxPages: number
}

/** Body of POST /api/sources/folder: a live folder on the server's computer. */
export interface AddFolderRequest {
  kind: 'files' | 'obsidian'
  /** Full path; a Windows path (C:\Users\...) is read as its WSL path. */
  path: string
  /** Optional; defaults to the folder's name. */
  name: string
}

/** GET /api/config: what this server offers. */
export interface ConfigResponse {
  localFolders: {
    /** Off when the server can be reached from other computers. */
    enabled: boolean
    watchMode: 'auto' | 'inotify' | 'poll'
    /** How often polled folders are looked at. */
    pollIntervalMs: number
  }
}

/** Fields of POST /api/sources/upload (sent as multipart/form-data). */
export interface UploadSourceRequest {
  name: string
  kind: 'files' | 'obsidian'
  /** For obsidian: the vault name (defaults to the folder name). */
  vaultName?: string
  files: File[]
}

// ─── Documents ─────────────────────────────────────────────────────────────

export type DocumentType = 'pdf' | 'text' | 'markdown' | 'web'

/** Where a document lives, so the UI can open it. */
export interface DocumentLocation {
  type: DocumentType
  /** web: the page address. */
  url?: string
  /** files/obsidian: the path inside the source, e.g. "SQL/Joins.md". */
  path?: string
  /** pdf: the page where the best match is (1-based). */
  page?: number
}

/** A [start, end) character range. */
export interface TextRange {
  start: number
  end: number
}

/** Body of GET /api/documents/{id}?q= : the full text, for the viewer. */
export interface DocumentResponse {
  id: string
  title: string
  source: SourceRef
  location: DocumentLocation
  /** Plain text of the document (Markdown stays as written). */
  content: string
  /** Matches of `q` inside `content`. Empty when no q was sent. */
  highlights: TextRange[]
  /** pdf only: link to the original file, e.g. "/api/documents/7/file". */
  fileUrl?: string
}

// ─── Search ────────────────────────────────────────────────────────────────

/** A [start, end) character range inside a result's title or snippet. */
export interface HighlightRange extends TextRange {
  /** Which text field the range points into. */
  field: 'title' | 'snippet'
}

/** One named part of a score, for the debug panel. */
export interface ScoreFactor {
  /** Short name, e.g. "BM25: 'fuzzy' in title". */
  label: string
  /** How much this factor adds to the score. Factors add up to `score`. */
  value: number
  /** Optional numbers behind it, e.g. "tf=2, idf=1.39". */
  detail?: string
}

/** One document returned by a search. */
export interface SearchResult {
  /** Document id: use it with GET /api/documents/{id}. */
  id: string
  title: string
  /** A short piece of the document around the best match. */
  snippet: string
  /** Relevance score from the ranking algorithm. Higher is better. */
  score: number
  highlights: HighlightRange[]
  source: SourceRef
  location: DocumentLocation
  /** How the score was built. Only present when the request had explain=true. */
  explanation?: ScoreFactor[]
}

/** Query parameters the frontend sends. */
export interface SearchRequest {
  q: string
  /** 1-based page number. */
  page: number
  pageSize: number
  /** Ask the backend to explain each score (debug panel). */
  explain?: boolean
  /** Only search this source. Absent = all sources. */
  source?: string
}

/** Body the backend returns. */
export interface SearchResponse {
  results: SearchResult[]
  /** Total number of matches across all pages. */
  total: number
  page: number
  pageSize: number
  /** How long the search took on the server, in milliseconds. */
  tookMs: number
  /**
   * A better spelling of the query, when the backend thinks there is one
   * ("fuzy" -> "fuzzy"). null or absent when the query looks fine.
   */
  didYouMean?: string | null
}

/** Body of GET /api/suggest: completions for what the user is typing. */
export interface SuggestResponse {
  /** Best first. At most `limit` items. */
  suggestions: string[]
}
