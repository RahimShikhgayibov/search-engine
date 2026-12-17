# API contract

The single source of truth for how `web/` (frontend) and `backend/` talk.
The TypeScript mirror lives in `web/src/api/types.ts`.
Change both in the same commit.

| Method   | Path                            | Purpose                                  |
|----------|---------------------------------|------------------------------------------|
| `GET`    | `/api/search`                   | Search all (or one) sources              |
| `GET`    | `/api/suggest`                  | Autocomplete                             |
| `GET`    | `/api/sources`                  | List sources and their indexing status   |
| `POST`   | `/api/sources/upload`           | Add files (PDF/TXT/MD) or an Obsidian vault |
| `POST`   | `/api/sources/website`          | Add a website to crawl                   |
| `POST`   | `/api/sources/{id}/reindex`     | Re-read files / re-crawl a site          |
| `DELETE` | `/api/sources/{id}`             | Remove a source and its documents        |
| `GET`    | `/api/documents/{id}`           | One document's full text (viewer)        |
| `GET`    | `/api/documents/{id}/file`      | The original file (PDFs)                 |

**Errors** from every endpoint use one shape: `{ "error": "human-readable reason" }`
with a fitting status (`400` bad input, `404` unknown id, `413` file too
large, `500` unexpected).

**CORS:** in development the frontend runs on another port, so the backend
must allow its origin (e.g. `http://localhost:5173`).

---

## Concepts

- A **source** is where documents come from. Three kinds:
  - `files`: uploaded PDF, TXT and Markdown files
  - `obsidian`: an Obsidian vault (a folder of Markdown notes)
  - `website`: pages crawled from one site
- A **document** is one searchable unit: one file, one note or one web page.
- Indexing runs **in the background**. A new source starts as `indexing`,
  then becomes `ready` (searchable) or `failed`.

---

## `GET /api/search`

### Query parameters

| Name       | Type   | Required | Default | Notes                                  |
|------------|--------|----------|---------|----------------------------------------|
| `q`        | string | yes      |         | The raw text the user typed.           |
| `page`     | int    | no       | `1`     | 1-based.                               |
| `pageSize` | int    | no       | `10`    | Max `50`.                              |
| `explain`  | bool   | no       | `false` | Add `explanation` to each result.      |
| `source`   | string | no       |         | Only search this source id.            |

**Forms of a word.** Words are also matched by their stem, ranked below
the typed form: English with the Snowball/Porter2 stemmer (`indexing` finds
`indexes`), Azerbaijani with a light stemmer (`şəhər` finds `şəhərdə`,
`şəhərlər`, `şəhərdir`; `alma`, `gəlin` stay whole). Highlights mark each
form as it is written. Phrases, typo tolerance and autocomplete use exact
words only.

**Phrases.** Words in double quotes (`"`, `“ ”` or `« »`) must appear next to
each other, in that order: `"binary search" trie` finds documents with the
phrase "binary search", ranked by all three words. Quoted words are not
typo-corrected (quotes mean "exactly this"); `didYouMean` still suggests a
fix and keeps the quotes. An unclosed quote is ignored (plain words).

### Response `200 OK`

```json
{
  "results": [
    {
      "id": "5",
      "title": "TF-IDF ranking",
      "snippet": "TF-IDF scores a term higher when it is frequent in a document…",
      "score": 3.0,
      "highlights": [{ "field": "title", "start": 0, "end": 6 }],
      "source": { "id": "src-pdfs", "name": "Course PDFs", "kind": "files" },
      "location": { "type": "pdf", "path": "IR-lecture-03.pdf", "page": 4 }
    }
  ],
  "total": 1,
  "page": 1,
  "pageSize": 10,
  "tookMs": 4,
  "didYouMean": null
}
```

- `id` is the **document** id (use it with `/api/documents/{id}`).
- `snippet`: plain text around the best match, at most ~200 characters.
  No Markdown syntax (`#`, `**`, `[[...]]`): the backend strips it.
- `score`: higher is more relevant. The scale is up to the backend.
  Results are already sorted; the frontend does not re-sort.
- `highlights`: `[start, end)` character ranges inside `title` or `snippet`.
  The backend decides what counts as a match (exact, fuzzy, stemmed, ...).
  Ranges may be unsorted or overlap; the frontend merges them.
  **Offsets count UTF-16 code units** (JavaScript string indexes): `ş`, `ə`
  count as 1, an emoji as 2. The C++ backend works in UTF-8 bytes
  internally and converts before answering.
- `source`: `{ id, name, kind }`, plus `vaultName` for Obsidian sources.
- `location` says where the document lives, so the UI can open it:

  | `type`     | Fields                 | Example                                     |
  |------------|------------------------|---------------------------------------------|
  | `pdf`      | `path`, `page`         | `IR-lecture-03.pdf`, page `4` (best match)  |
  | `text`     | `path`                 | `notes.txt`                                 |
  | `markdown` | `path`                 | `SQL/Joins.md` (path inside the vault)      |
  | `web`      | `url`                  | `https://learn.microsoft.com/...`           |

- `didYouMean`: a corrected query (`"fuzy"` -> `"fuzzy"`), or `null` /
  absent when the query looks fine.

### Score explanation (`explain=true`)

Every result also carries how its score was built (the "Show scoring" panel):

```json
"explanation": [
  { "label": "BM25: 'fuzzy'",          "value": 0.9,  "detail": "tf=1, idf=1.79" },
  { "label": "BM25: 'fuzzy' in title", "value": 1.79, "detail": "tf=1, idf=1.79, boost=1.0" }
]
```

- One `BM25: '<word>'` line per query word the document contains.
- One extra `... in title` line when the word is also in the title: the
  title boost, `boost × idf` (× weight for typo matches).
- `BM25: '<word> (any form)'`: other forms of the word, found by its stem
  ("indexing" also finds "indexes"), with weight 0.7 so the typed form ranks
  first. Left out when the document only has the typed form.

- `value`s add up to `score` (the UI warns when they don't).
- `label` is short; `detail` (optional) holds the raw numbers.

---

## `GET /api/suggest`

| Name    | Type   | Required | Default | Notes                    |
|---------|--------|----------|---------|--------------------------|
| `q`     | string | yes      |         | The prefix typed so far. |
| `limit` | int    | no       | `5`     | Max `10`.                |

```json
{ "suggestions": ["fuzzy", "fuzzy logic for ranking"] }
```

Best suggestion first; an empty list is a valid answer.

---

## `GET /api/sources`

```json
{
  "sources": [
    {
      "id": "src-notes",
      "name": "Study notes",
      "kind": "obsidian",
      "status": "ready",
      "documentCount": 214,
      "createdAt": "2026-12-16T10:00:00Z",
      "vaultName": "Study"
    },
    {
      "id": "src-dotnet",
      "name": ".NET docs",
      "kind": "website",
      "status": "indexing",
      "documentCount": 37,
      "createdAt": "2026-12-16T11:20:00Z",
      "url": "https://learn.microsoft.com/en-us/dotnet/csharp/",
      "maxPages": 200
    }
  ]
}
```

- `status`: `indexing` | `ready` | `failed`. When `failed`, `error` says why.
- `warning` (optional, only when `ready`): something worth knowing, so
  "Ready" is never silent about a problem. Files that could not be read, and
  PDFs with (almost) no text (fewer than 3 words per page: likely scanned;
  text recognition is not supported). If every file has no text, the source
  is `failed` instead.
- Live folders (see `POST /api/sources/folder`) also have `folder` (the
  path on the server's computer), `watching` (`inotify`: changes are seen
  at once; `poll`: the folder is looked at every few seconds) and
  `syncedAt` (last time a change was picked up).
- `documentCount` may grow while `indexing` (pages crawled so far).
- The UI polls this endpoint every 2 s while any source is `indexing`.
- Only `ready` sources are searched.

## `POST /api/sources/upload`

`multipart/form-data` with:

| Field       | Notes                                                              |
|-------------|--------------------------------------------------------------------|
| `name`      | Display name.                                                      |
| `kind`      | `files` or `obsidian`.                                             |
| `vaultName` | Optional, `obsidian` only. Defaults to the folder name.            |
| `files`     | One part per file. The part's filename keeps folders for vaults (`Study/SQL/Joins.md`). |

- `files`: accept `.pdf`, `.txt`, `.md`; skip anything else.
- `obsidian`: accept `.md` only; skip `.obsidian/` and `.trash/` folders.
  Store each note's path **without** the vault folder (`SQL/Joins.md`).
  Parse front matter and turn `[[links]]` into plain text for indexing.
- Max 100 MB per file (`413` above that).
- `400` when no supported file was sent.
- Responds `202 Accepted` with the new `Source` (status `indexing`).

## `POST /api/sources/folder`

A **live folder**: read in place from a folder on the server's computer
(nothing is copied) and kept up to date. Notes added, edited, renamed or
deleted show up in search within seconds. The upload above stays for when
the server runs elsewhere (for example in the cloud).

```json
{ "kind": "obsidian", "path": "/mnt/c/Users/Rahim/Obsidian/Study", "name": "" }
```

- `kind`: `obsidian` (Markdown notes; `.obsidian/`, `.trash/` and other
  hidden folders skipped) or `files` (`.pdf`, `.txt`, `.md`).
- `path`: a full path. A Windows path (`C:\Users\...`, with or without the
  quotes Explorer's "Copy as path" adds) is read as its WSL path
  (`/mnt/c/Users/...`).
- `name`: optional, defaults to the folder's name (also the vault name).
- How changes are noticed (server option `--watch-mode`, default `auto`):
  inotify (instant) on Linux disks, polling every `--poll-interval` seconds
  (default 3) under `/mnt/` (WSL2's Windows drives) and on network disks,
  where inotify sees nothing. inotify folders are also checked every 60 s.
- If the folder disappears the source turns `failed` ("Folder not found")
  and comes back by itself when the folder does. An empty folder is
  `failed` until a file appears.
- `400`: no such folder, or not a full path. `403`: live folders are off
  (the server listens on a non-local address; see `--allow-folder`) or the
  folder is outside the allowed ones. `409`: this folder is already a
  source.
- Responds `202 Accepted` with the new `Source` (status `indexing`).

## `GET /api/config`

What this server offers, so the UI can show only what works:

```json
{ "localFolders": { "enabled": true, "watchMode": "auto", "pollIntervalMs": 3000 } }
```

## `POST /api/sources/website`

```json
{ "name": ".NET docs", "url": "https://learn.microsoft.com/en-us/dotnet/csharp/", "maxPages": 200 }
```

The crawler:
- starts at `url` and follows links **on the same host** only;
- stays under the start path when there is one (`/en-us/dotnet/csharp/...`);
- respects `robots.txt` and waits between requests (be polite);
- stops after `maxPages` pages (`1`..`500`);
- indexes each page's title and main text, with its URL as `location.url`.

`400` for a bad URL (`http`/`https` only) or `maxPages` out of range.
Responds `202 Accepted` with the new `Source` (status `indexing`).

## `POST /api/sources/{id}/reindex`

Files and vaults: rebuild their index. Live folders: read every file again
(and watch the folder afresh). Websites: crawl again (pages may have
changed). Responds `202 Accepted` with the `Source` (status `indexing`).

## `DELETE /api/sources/{id}`

Removes the source, its documents and their index entries (a live folder
stops being watched; its files are never touched). `204 No Content`.

---

## `GET /api/documents/{id}?q=`

The full text of one document, for the viewer.

```json
{
  "id": "1",
  "title": "Binary search explained",
  "source": { "id": "src-notes", "name": "Study notes", "kind": "obsidian", "vaultName": "Study" },
  "location": { "type": "markdown", "path": "Algorithms/Binary search.md" },
  "content": "# Binary search\n\nBinary search finds an item...",
  "highlights": [{ "start": 2, "end": 8 }],
  "fileUrl": null
}
```

- `content`: the document's text. Markdown is returned as written;
  PDFs return their extracted text.
- `highlights`: `[start, end)` matches of `q` inside `content` (empty
  without `q`), in UTF-16 code units like the search highlights.
- `fileUrl`: PDFs only, e.g. `/api/documents/5/file`; the UI opens it at
  `#page=N`.

## `GET /api/documents/{id}/file`

Streams the original uploaded file (`Content-Type: application/pdf`, ...).
