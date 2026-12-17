# Progress

Shared log for every working session (any chat or tool). Read this first,
update it last.

**Goal:** a personal search engine over your own material: PDFs, text files,
an Obsidian vault and chosen websites, with indexing and ranking written
from scratch.

**Working agreement:**
- Frontend: written by Claude, one PR per phase, merged by Claude. Rahim
  reviews it when he chooses to (ask in the chat).
- Backend (from 2026-12-16): written by Claude in **C++20**, one PR per
  step. Rahim must understand the business reason and the logic of the
  code: Claude explains each step in the chat (and each new C++ idea the
  first time it appears), Rahim reviews the PR, and **the PR is merged only
  after Rahim approves it**.

## Roadmap

| Phase | Goal                                                         | Status  |
|-------|--------------------------------------------------------------|---------|
| 0     | Setup: Vite + React + TS, folder structure, API contract     | Done    |
| 1     | Search box and result list against the mock API              | Done    |
| 2     | Debounce, loading/error states, TanStack Query, race conditions | Done    |
| 3     | Autocomplete with keyboard navigation and accessibility      | Done    |
| 4     | Match highlighting and "Did you mean?"                       | Done    |
| 5     | Query in the URL and pagination                              | Done    |
| 6     | Debug panel showing each result's score breakdown            | Done    |
| 8     | Sources in the contract; source labels and filter on results | Done    |
| 9     | Sources page: upload files / vault, add websites, status     | Done    |
| 10    | Document viewer: open notes, PDFs at the right page, sites   | Done    |
| 7     | Switch from the mock to the real C++ backend, end-to-end test | Done    |

## Backend plan (Rahim, by hand, in `backend/`)

Each step builds on the previous one. The contract in
`docs/api-contract.md` says exactly what the API must return.

| Step | Build                                                      | Feeds this UI feature            |
|------|------------------------------------------------------------|----------------------------------|
| 1    | Tokenizer: text -> folded words (Azerbaijani-aware) — **done** | everything                       |
| 2    | Inverted index: word -> documents (+ positions), AND/OR matching — **done** | `/api/search`, `highlights`      |
| 3    | Ranking: BM25 (TF-IDF's successor), per-term score breakdown — **done** | `score`, sort order, `explanation` |
| 4    | Ingestion: TXT, Markdown/Obsidian (front matter, `[[links]]`), PDF text per page with Poppler (a library is fine: parsing is not the algorithm) — **done** | `/api/sources/upload` |
| 5    | Engine: sources, storage on disk, background indexing, results with snippets/highlights/explanations — **done** | Sources page, polling, search results, viewer |
| 6    | Fuzzy matching: Levenshtein distance over the trie — **done** | typo-tolerant search             |
| 7    | Trie over the vocabulary — **done**                        | `/api/suggest`                   |
| 8    | Closest vocabulary word for a query — **done**             | `didYouMean`                     |
| 9    | Crawler: BFS over links, same host, `robots.txt`, rate limit, `maxPages`, HTML -> text (libcurl + gumbo, in the same C++ process) — **done** | `/api/sources/website` |
| 10   | Score explanation per result (part of step 5) — **done**   | "Show scoring" panel             |
| 11   | HTTP API matching the contract (cpp-httplib + nlohmann/json, CORS, UTF-8 -> UTF-16 offsets) — **done** | Phase 7: switch off the mock     |

**All steps are done** (step 10 was folded into step 5).

## Daily-use roadmap (from 2026-12-17)

Rahim's order, to turn the project into a product he uses every day
(Azerbaijani notes, Obsidian, university PDFs). One PR per item, merged
when CI is green.

| Stage | Item                                                            | Status  |
|-------|-----------------------------------------------------------------|---------|
| 1     | Title boost: a query word in the title adds `boost × idf`       | Done    |
| 1     | Phrase search: `"binary search"` checks word positions          | Done    |
| 1     | Damerau-Levenshtein: a swap of two letters is one typo          | Done    |
| 1     | PDFs: 100 MB limit, warning for PDFs with no text (scanned)     | Done    |
| 2     | Obsidian live sync: watch a local folder with `inotify`         | Done    |
| 3     | Stemming: English (Snowball/Porter) first, then Azerbaijani with its own test set | Done    |

## What could come next

- **RAG** ("ask a question" over your sources): the search engine is the
  retrieval half; an LLM writes the answer from the top results and cites
  them.
- **Stemming** for Azerbaijani and English (`şəhərdir` -> `şəhər`).
- **Posting-list compression** (delta + varint) and an on-disk index
  (`mmap`) for very large collections.
- **Docker image** for one-command deployment.

## Decisions

- **Monorepo** (`web/` + `backend/`): one repo shows the whole product.
- **Contract first**: `docs/api-contract.md` is the source of truth;
  `web/src/api/types.ts` mirrors it.
- **Sources** (Phase 8): what gets searched is the user's own material.
  Three kinds: `files` (PDF/TXT/MD), `obsidian` (a vault), `website`
  (a crawled site). Indexing is asynchronous (`indexing` -> `ready`/`failed`).
- **Mock stays dumb**: substring match only, so the real search algorithms
  remain backend work. It lives in `web/src/mock/` with an in-memory store
  (resets on reload). It does read uploaded `.md`/`.txt` for real, so
  uploads are searchable; PDF text and crawling are backend-only.
- **API layer** (`web/src/api/`): one module per area (`search`, `sources`,
  `documents`) over a shared `client.ts`. Mock when `VITE_API_BASE_URL` is
  empty, real backend when it is set. Switching is config, not code.
- **Feature folders**: `src/features/search/`, `src/features/sources/`;
  shared pieces in `src/shared/`, app shell in `src/app/`.
- **React Router** (Phase 8, now that there is more than one page).
  `useUrlSearchState` sits on its `useSearchParams`.
- **oxlint** instead of ESLint: it is the Vite template's current default
  and is much faster. Rules live in `web/.oxlintrc.json`.
- **TypeScript strict mode** is on explicitly in `web/tsconfig.app.json`.
- **CSS Modules** for styling (`*.module.css` next to each component).
- **Smart parent, dumb children**: pages own state and talk to the API;
  components only receive props.
- **Search as you type** with a 300 ms debounce. Enter skips the wait.
- **The URL is the source of truth for the search**: `?q=&page=&source=`.
  Typing *replaces* the history entry, Enter/suggestions/page/source changes
  *push* one, so Back steps between real searches, not letters.
- **Page size 5** while the mock is tiny; 10 with a real corpus.
- **TanStack Query** for server data: per-query cache keys fix race
  conditions, outdated requests are cancelled with `AbortSignal`, previous
  results stay visible (dimmed) while the next ones load.
- **Autocomplete as an ARIA combobox**: full keyboard support; suggestions
  debounce at 150 ms.
- **Highlighting trusts nothing**: `shared/highlight.ts` clamps, sorts and
  merges whatever ranges the backend sends.
- **Score explanation is opt-in**: `explain=true`; "Show scoring" switch
  remembered in localStorage.
- **Sources page** (Phase 9): three add modes (files with drag & drop,
  Obsidian vault via a folder picker, website). The browser filters what it
  sends (vault: `.md` only, no `.obsidian/`/`.trash/`); the backend checks
  again. Status polls every 2 s while indexing; when what is searchable
  changes, cached searches and suggestions are refetched.
- **Inline delete confirmation** instead of a browser pop-up.
- **Every result opens in the viewer** (Phase 10), which shows the full text
  with matches marked and buttons to open the original: the web page, the
  PDF at the matching page (`#page=N`), or the note in Obsidian
  (`obsidian://open?vault=...&file=...`). Web results also get a direct ↗.
- **Vitest** for unit tests (`npm test`).
- **Backend language: C++20** (decided 2026-12-16, after first trying C#).
  Why: the goal is an *optimal* engine with full control over data
  structures and memory (posting lists, compression, mmap), and it builds on
  Rahim's C++ track (competitive programming, mini-STL, memory management).
  Rust was the runner-up (memory safety from the compiler); C# stays for
  other projects. Safety net: modern C++ (RAII, smart pointers,
  `string_view`, no manual new/delete), `-Werror` with strict warnings, and
  every test run under AddressSanitizer + UndefinedBehaviorSanitizer in CI.
- **Backend stack**: CMake, GoogleTest, utf8proc (Unicode); later Poppler
  (PDF), libcurl + gumbo (crawler), cpp-httplib + nlohmann/json (API).
  All from the system package manager (Ubuntu / WSL on Windows).
- **Backend layout**: `include/search/...` public headers, `src/...`
  implementation, `tests/...` GoogleTest. One library, `search_core`; the
  API will be a separate executable linking it.
- **Folding** (step 1): every word is stored and searched in a plain form:
  lowercase, accents dropped, `ə`->`e`, `ı`->`i` (`Şəhər` -> `seher`).
  A query typed without Azerbaijani letters finds text written with them.
- **Offsets**: tokens keep byte offsets into the original UTF-8 text; the API
  converts them to UTF-16 indexes for the frontend (contract updated).
- **Inverted index** (step 2): `term -> sorted list of {doc, positions}`.
  Internal 4-byte `DocId`s (0, 1, 2, ...), never reused; documents are
  added with increasing ids, so posting lists stay sorted for free.
  Positions are kept for highlights and phrase search; the term frequency
  is `positions.size()`. Stop words are **kept**: ranking (IDF) gives
  common words little weight anyway, and dropping them would break phrase
  search. Removal touches only the document's own terms. AND = two-pointer
  intersection of sorted lists, rarest word first; OR = sorted merge.
  Compression of posting lists (delta + varint) is a later optimization.
- **Ranking: BM25** (step 3), defaults k1 = 1.2, b = 0.75, with Lucene's
  always-positive idf `ln(1 + (N - df + 0.5) / (df + 0.5))`. OR matching:
  any query word matches, more words score higher. Term-at-a-time scoring
  over posting lists; `partial_sort` for top-k; ties by doc id (stable
  order). Each result keeps per-term contributions (tf, idf, value) that
  sum to the score: this feeds the "Show scoring" panel.
- **Ingestion** (step 4): every document keeps two texts. `content` is
  what the viewer shows (Markdown as written); `plain` is what is indexed
  and cut into snippets (Markdown syntax, front matter and `[[link]]`
  brackets removed). PDFs: Poppler, one text with page start offsets so a
  match can say "page 4". All text is sanitized to valid UTF-8 (broken
  bytes -> U+FFFD, CRLF -> LF, BOM dropped), because JSON requires it.
- **Engine** (step 5): one `Engine` object owns sources, documents, the
  index and storage. Thread safety with a `shared_mutex` (many searches
  at once, one writer). Slow work (reading files, crawling) runs on one
  background thread (`Worker`), outside the lock; a per-source
  "generation" number lets an outdated job (source deleted or re-indexed
  meanwhile) throw its result away. Only `ready` sources are searched.
- **Storage**: `data_dir/state.json` (sources, id counters),
  `data_dir/sources/<id>.json` (documents), `data_dir/files/` (original
  uploads, needed for Re-index and for opening PDFs). Written atomically
  (temp file + rename). The index is rebuilt from these on start; a
  source caught mid-indexing by a restart becomes `failed` ("use
  Re-index").
- **Indexed text** = title + plain text, so title words are found too.
- **Snippets and highlights** are built from the final snippet string, and
  byte offsets are converted to UTF-16 there, so they always line up with
  what the frontend shows.
- **Typo tolerance** (steps 6–8): words that appear nowhere are replaced
  by up to 3 known words within N edits (N by length, like
  Elasticsearch AUTO: 1–2 letters 0, 3–5 letters 1, longer 2), scored
  with weight 1/(1+edits) so exact matches always win. Known words are
  never "corrected". Search over the vocabulary trie shares one DP row
  per trie node and skips branches whose best value already exceeds N.
  Since stage 1: Damerau-Levenshtein (optimal string alignment), so a
  swap of two neighbouring letters costs 1.
- **Vocabulary trie** is rebuilt lazily: only when a search or suggestion
  needs it and the index has changed (an `index_version` counter).
- **Display forms**: the index remembers how each term was first written
  (lowercased, not folded), so suggestions and "Did you mean" show
  `şəhər`, not `seher`.
- **Suggestions** complete only the last word, most common words first,
  and return the whole query (`binary se` -> `binary search`).
- **Crawler** (step 9): breadth-first, one host and the start page's
  folder only (`https://a.org/docs/` -> `/docs/...`), never the same URL
  twice, robots.txt respected (own group or `*`, longest rule wins,
  `*` and `$` patterns, Crawl-delay up to 10 s), 500 ms pause between
  requests, HTML only, `noindex` pages not indexed, `nofollow` pages'
  links not followed, menu (`<nav>`) text skipped but its links used.
  Kept in the same C++ process (decided at step 9): one service is
  simpler to run; it is isolated behind `CrawlFunction` if it ever needs
  to move out.
- **Tested against a real local website**: the crawler tests start a
  small cpp-httplib server, so the whole crawl (robots.txt, redirects,
  404s, non-HTML) runs for real without the internet.
- **HTTP API** (step 11): `search_api` only translates HTTP <-> engine
  calls; all decisions stay in the engine. `EngineError` carries the
  status; any other exception becomes a bare 500. CORS headers on every
  answer, OPTIONS preflight answered. The same server can also serve the
  built frontend (`--web web/dist`), with `index.html` for the app's own
  routes, so the whole product runs as one program.
- **`search-server`** options: `--host` (127.0.0.1), `--port` (5000),
  `--data` (./data), `--web`, `--cors` (*), or env `SEARCH_*`.
- **The crawler is plugged in** (`CrawlFunction`), so engine tests use a
  fake one and need no network.
- **One program** (Phase 7): `search-server --web web/dist` serves the API
  and the app; the app is built with `VITE_API_BASE_URL=/` (same address).
  During `npm run dev`, Vite forwards `/api` to the server instead.
  `scripts/run-local.sh` builds both and starts it.
- **Control characters** (e.g. the form feed Poppler puts between PDF
  pages) are turned into spaces when text comes in, so they never show
  as "" boxes in snippets.
- **CI**: GitHub Actions runs backend tests (ASan/UBSan build,
  ThreadSanitizer build, release build) and web tests/lint/build on every PR.
- **Mock dev helpers**: `!error` makes search fail; typos like `fuzy`,
  `serch`, `seher` return "Did you mean?"; a website URL containing `fail`
  ends in the `failed` state.

## Session log

### 2026-11-04 · Phase 0
- Scaffolded `web/` with Vite (React + TS), removed the template demo.
- Added the search contract and a mock API.

### 2026-12-16 · Phases 1–6
- 1: search page (`SearchPage`, `SearchBar`, `ResultList`, `ResultItem`).
- 2: search as you type, TanStack Query, race condition fixed, error/retry.
- 3: `/api/suggest` + accessible autocomplete combobox.
- 4: `<mark>` highlighting, `didYouMean`, Vitest.
- 5: q/page in the URL, Back/Forward, pagination.
- 6: `explain=true` + "Show scoring" breakdown panel.

### 2026-12-16 · Phase 8
- Direction change: search the user's own material (PDF, TXT, Obsidian,
  chosen websites). Contract rewritten: sources, upload, website crawl,
  reindex/delete, documents; search results carry `source` and `location`.
- Code moved: `src/api/` (contract types + clients), `src/mock/` (store,
  seed data with one source of each kind, search, sources, documents).
- React Router + app layout (top bar).
- Results show a type badge (PDF/MD/TXT/WEB), the source and the location
  (path, PDF page, or URL); web results open the page. "Search in" filter
  (`?source=`).
- 32 unit tests.
- Next: Phase 9, the Sources page.

### 2026-12-16 · Phase 9
- `/sources` page with nav link: add files (drag & drop, skipped files
  listed), an Obsidian vault (folder picker, notes counted before upload,
  vault name for obsidian:// links) or a website (start URL, max pages).
- Source cards: kind, details, document count, live status (Indexing… /
  Ready / Failed + reason), "Search this source", Re-index / Re-crawl,
  Delete with inline confirm.
- Search results and suggestions refresh when sources change.
- 38 unit tests.
- Next: Phase 10, the document viewer.

### 2026-12-16 · Phase 10
- `/documents/:id?q=` viewer: source and location, full text with matches,
  "Match 2 of 5" bar with Previous/Next (sticky, scrolls to each match),
  "Open page ↗", "Open PDF at page N ↗", "Open in Obsidian".
- Result titles link to the viewer, keeping the query; ↗ for live pages.
- Not-found state for deleted documents.
- 44 unit tests.
- **Frontend for personal sources done.** Next: backend (see plan above),
  then Phase 7.

### 2026-12-16 · Backend step 1: tokenizer in C++ (merged, PR #11)
- Language decision: C++20 (see Decisions). The first C# attempt (PR #10)
  was closed unmerged.
- `search::text::tokenize(text)`: words = runs of letters/digits (+ their
  combining accents); each `Token` has `term` (folded), `position`, and
  `start`/`length` in bytes of the original text. Invalid UTF-8 bytes are
  skipped.
- `search::text::fold(word)`: NFD decomposition (utf8proc) -> drop combining
  marks -> `ə`/`ı` mapping -> lowercase. Throws on invalid UTF-8.
- 16 GoogleTest tests; clean under ASan + UBSan and `-Werror`.
- Contract: highlight offsets are UTF-16 code units.

### 2026-12-17 · Backend step 2: inverted index (merged, PR #12)
- `search::index::InvertedIndex`: `add_document(text)` -> `DocId`,
  `remove_document(id)`, `postings(term)`, `match_all(query)` (AND),
  `match_any(query)` (OR), `document_length(id)`, counts.
- Lookups by `string_view` without copying (transparent hash).
- 17 new tests (33 total), clean under ASan + UBSan and `-Werror`.

### 2026-12-17 · Backend step 3: BM25 ranking (merged, PR #13)
- `search::ranking::Bm25Ranker(index).rank(query, limit)` -> scored
  documents, best first, with per-term contributions.
- Index additions: `average_document_length()`, `document_frequency(term)`.
- 13 new tests (46 total): exact numbers checked by hand, plus one test per
  BM25 idea (rare words, repetitions with saturation, short vs long texts).

### 2026-12-17 · Backend step 4: ingestion
- Rahim gave full permission to finish the backend and merge each step
  once CI is green, with a full step-by-step explanation at the end.
- `search::ingest::extract(path, bytes)`: TXT, Markdown/Obsidian (front
  matter `title:`, wiki links, embeds, tags, lists, code fences), PDF via
  Poppler with page offsets.
- `search::text::sanitize_utf8`, `utf16_length`, `align_to_char_start`.
- 21 new tests (67 total); PDFs are generated in memory by a test helper.

### 2026-12-17 · Backend step 5: engine
- `search::engine::Engine`: add_upload / add_website / reindex / remove /
  list_sources / search / document / document_file, with `EngineError`
  carrying the HTTP status (400, 404, 413, 501).
- Ranker takes weighted terms (`QueryTerm`) for the coming fuzzy search.
- AddressSanitizer caught a use-after-free while loading saved documents
  (looping over a temporary JSON object); fixed, with a comment.
- ThreadSanitizer added to CI. 28 new tests (95 total).

### 2026-12-17 · Backend steps 6–8: typo tolerance
- `search::fuzzy::levenshtein`, `max_typos_for_length`, `Vocabulary`
  (trie: `complete`, `within`).
- Engine: fuzzy expansion in search and in the viewer's highlights,
  `didYouMean`, `suggest(prefix, limit)`.
- Index: `for_each_term`, `display_form`.
- 20 new tests (115 total), including a check that the trie search finds
  exactly what brute-force Levenshtein finds.

### 2026-12-17 · Backend step 9: crawler
- `search::crawl`: `parse_url`/`resolve_url`/`directory_of` (libcurl URL
  API), `RobotsRules`, `parse_html` (gumbo), `fetch` (libcurl),
  `Crawler::crawl`.
- The tests found 3 bugs before merge: robots.txt was fetched without
  the port (so its rules were ignored on non-default ports), host names
  were compared case-sensitively, and blocks produced extra blank lines.
- 21 new tests (136 total).

### 2026-12-17 · Backend step 11: HTTP API
- `search::api::configure(server, engine, options)`: every endpoint of
  the contract, JSON in the contract's shape, errors as `{error}`.
- `search-server` program with clean shutdown on Ctrl+C.
- API tests start a real server on a free port and call it like the
  frontend (multipart uploads, PDFs, CORS, errors, app routes).
- 10 new tests (146 total).

### 2026-12-17 · Phase 7: the real backend, end to end
- Frontend: `VITE_API_BASE_URL=/` means "same server"; Vite dev proxy;
  PDF links point at the API; 10 results per page with the real backend;
  scores shown with two decimals.
- Tested in a browser against the real server: files (drag & drop,
  Azerbaijani file names), an Obsidian vault, a local website crawl
  (robots.txt respected), a failing website, folding, typo correction,
  autocomplete, scoring, source filter, PDF opened at its page, Obsidian
  link, re-crawl, delete, and a server restart (everything persisted).
- Two bugs found this way and fixed: form-feed boxes in PDF snippets and
  long unrounded scores.
- `scripts/run-local.sh`: build everything and run the product.

### 2026-12-17 · Stage 1: title boost
- The index puts the title's words first and remembers how many there are
  (`title_length`); a term is in the title when its first position is
  below that. No second index needed. One position is skipped between
  title and body, so a phrase never spans both.
- BM25 adds `title_boost × idf` (default 1, × weight for typo matches) and
  shows it as its own `... in title` line in the scoring panel.

### 2026-12-17 · Stage 1: phrase search
- `split_query` cuts the query at quotes (" “ ” « »); an unclosed quote is
  plain words, so typing `"binary se` does not empty the results.
- `InvertedIndex::match_phrase`: AND of the words first, then for each
  position p of the first word, word i must be at p + i (binary search in
  the sorted positions).
- Phrase words are scored like other words but never typo-guessed;
  did-you-mean keeps the quotes. The snippet starts at the phrase.

### 2026-12-17 · Stage 1: Damerau-Levenshtein
- `damerau_levenshtein` (optimal string alignment): a swap of two
  neighbouring letters is one edit (`sehre` -> `seher` = 1). Three DP rows
  instead of one: a swap looks two rows back.
- The trie search does the same: each frame also carries its parent's row
  and its last letter. Pruning stays valid (a swap costs at least the row
  above's minimum).
- A randomized test (300 words, 200 queries, distances 0–2) checks that the
  trie finds exactly what comparing every word finds, with the same
  distances.

### 2026-12-17 · Stage 1: PDF limit and warnings
- 100 MB per file (backend, frontend filter, mock, contract).
- New `Source.warning` (saved in state.json, sent only when `ready`):
  PDFs with fewer than 3 words per page ("(almost) no text", likely
  scanned) and files that could not be read are named, at most 3 then
  "and N more". All PDFs without text -> `failed`. Empty Markdown notes
  are normal in a vault and never flagged. Words are counted while reading,
  outside the lock.
- Sources page: amber "Ready, with warnings" badge and the warning text.

### 2026-12-17 · Stage 2, part A: the watch module
- `folder_scan`: a snapshot of a folder = path -> (last write time, size),
  hidden folders and linked folders skipped; `diff` walks two sorted
  snapshots side by side -> added / modified / removed.
  `normalize_folder_input` turns `C:\Users\...` into `/mnt/c/Users/...`.
- `FolderWatcher`: one thread, `poll()` on an inotify fd and an eventfd
  (to wake it). inotify notifications are debounced (300 ms quiet, at most
  2 s); new subfolders get watches too; inotify folders also get a safety
  look every 60 s. Poll mode looks every 3 s.
- `auto` mode polls when inotify can't see the changes: paths under
  `/mnt/` (WSL2 Windows drives) and 9p/NFS/SMB/FUSE filesystems
  (`statfs`). A missing folder or the inotify limit also falls back to
  polling.
- The watcher only says WHEN to look; the diff says WHAT changed, so a
  lost notification is caught by the next look.

### 2026-12-17 · Stage 2, part B: live folders in the engine and the API
- `Engine::add_folder(name, kind, path)`: read in place, watched. The
  engine keeps per folder: the last snapshot, path -> document id (an
  edited file keeps its id) and the files that could not be read.
- Sync job: look (stat only) -> diff -> read only added/modified files
  outside the lock -> swap in under the lock. Nothing changed (the usual
  poll): no write lock, nothing saved.
- Restart: stamps are saved with each document, so the first sync after a
  start finds what changed while the server was off.
- Folder gone -> `failed` ("Folder not found"), documents kept; the watcher
  polls a vanished root, so the source is back when the folder is. Empty
  folder -> `failed` until a file appears.
- Safety: live folders only while the server listens on 127.0.0.1, or for
  folders named with `--allow-folder`; canonical paths, so `..` can't step
  out. Same folder twice -> 409.
- API: `POST /api/sources/folder`, `GET /api/config`; server flags
  `--watch-mode`, `--poll-interval`, `--allow-folder`.
- Destruction order: the watcher is declared after the worker, so it stops
  first (its callback queues jobs); jobs never touch the watcher.

### 2026-12-17 · Stage 2, part C: live folders in the UI
- Files and Obsidian vault get a "Live folder / Upload a copy" choice, shown
  only when `GET /api/config` says live folders are on (vault defaults to
  live, files to upload).
- The folder form shows which Linux path a Windows path becomes and whether
  that folder is watched instantly or checked every N s.
- Cards of live folders: "Live" tag, the path, how changes are noticed,
  last sync time; "Read again" instead of "Re-index".
- The sources list refreshes every 5 s while a live folder exists, and
  `syncedAt` is part of its fingerprint, so open search results refresh by
  themselves after an edit (seen in the browser: ~4 s, no reload).

### 2026-12-17 · Stage 3, part 1: English stemming
- `stem_english`: the Snowball English (Porter2) algorithm written from
  `algorithms/english.sbl`; all 42,649 words of the official test list
  (`tests/data/snowball-english.tsv`, BSD) give the official stem.
- The index keeps exact words AND, separately, stems (`stem_postings`,
  same positions; stems add no document length). Phrases, typo tolerance,
  autocomplete and did-you-mean still use exact words only.
- Query: each word outside quotes is also looked up by stem at weight 0.7
  ("indexing (any form)"), so the typed form ranks first. Skipped when the
  stem has no other forms (no double counting). A word found only in another
  form is not a typo.
- Highlights (`Marks`) mark every matching form as written; stored text
  is never changed.
- `word_stems` decides per word: a-z words -> English stem; digits/codes
  and words with Azerbaijani letters -> none (Azerbaijani stemmer next).
- Snowball conflates some pairs by design (range/rang -> "rang"); an old
  test used that pair as "a typo" and now uses binary/binry.

### 2026-12-17 · Stage 3, part 2: Azerbaijani stemming
- `stem_azerbaijani` (folded input): endings removed right to left, one per
  slot, in the order Azerbaijani builds nouns: "is" (-dır) -> case
  (-da, -dan, -dakı, -nın, -ın, -a, -ya, -nı) -> possessive (-ımız, -sı,
  -ım, -ı...) -> plural (-lar). Each ending: letters that must stay, what
  may come before it (vowel / consonant), sure or unsure.
- Unsure endings (could be part of the word, or folding made two readings
  look the same: Azərbaycan+ın vs ...ca+nın) keep EVERY reading; queries do
  the same, so forms of one word always share a stem. A word's stems are
  merged into one "any form" term, so it counts once.
- Kept whole: a list of lookalikes (meydan, qayda, ifadə, müdir, dəniz,
  pronouns like onda/onlar) and the user's examples (alma, gəlin, ana...).
- Language: words with ə ı ğ ş ç ö ü -> Azerbaijani stems; plain a-z words
  in an Azerbaijani text (>= 1 word in 10 with those letters) -> both;
  English text -> English only ("garden" is not gar + -dən). Query words
  without those letters get both, so "seherler" finds "şəhərlərdə".
- Test set found real mistakes before merge: qanun -> "qa" (genitive after
  a vowel left 2 letters), gəlində -> "geli" (-ndə swallowed gəlin+də),
  Azərbaycanın -> "azerbayca", siyasi -> "siya" (folding lookalikes).
- Known limits: short roots meet only through clear endings (ev/evlər yes,
  ev/evin no); unsure endings add extra stems (more index, a little noise);
  no verb forms, no derivation (-lıq, -çı).

