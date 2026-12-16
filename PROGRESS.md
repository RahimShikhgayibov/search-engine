# Progress

Shared log for every working session (any chat or tool). Read this first,
update it last.

**Working agreement:** backend is written by Rahim by hand. Frontend is
written by Claude, one pull request per phase, and merged by Claude.
Rahim reviews the frontend when he chooses to (ask in the chat).
After the frontend is finished, the backend starts.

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
| 7     | Switch from the mock to the real .NET backend                | Waits for backend |

## Backend plan (Rahim, by hand, in `backend/`)

Each step builds on the previous one. The contract in
`docs/api-contract.md` says exactly what the API must return.

| Step | Build                                              | Feeds this UI feature            |
|------|----------------------------------------------------|----------------------------------|
| 1    | Tokenizer: text -> lowercase words                 | everything                       |
| 2    | Inverted index: word -> documents (+ positions)    | `/api/search`, `highlights`      |
| 3    | Ranking: TF-IDF first, then BM25                   | `score`, sort order              |
| 4    | Fuzzy matching: Levenshtein distance               | typo-tolerant search             |
| 5    | Trie over the vocabulary                           | `/api/suggest`                   |
| 6    | Closest vocabulary word for a query                | `didYouMean`                     |
| 7    | Score explanation per result                       | "Show scoring" panel             |
| 8    | ASP.NET Core API matching the contract (+ CORS)    | Phase 7: switch off the mock     |

**Open decision:** what the engine searches (the corpus). Leading idea:
Azerbaijani text (e.g. Wikipedia articles), so fuzzy search has a real
problem to solve: people type `seher` for `şəhər`, `olke` for `ölkə`.
Alternatives: programming docs, job postings.

## Decisions

- **Monorepo** (`web/` + `backend/`): one repo shows the whole product.
- **Contract first**: `docs/api-contract.md` is the source of truth;
  `web/src/features/search/types.ts` mirrors it.
- **Mock stays dumb**: substring match only, so the real search algorithms
  remain backend work.
- **Feature folders**: code is grouped by feature (`src/features/search/`),
  not by file type, so everything about search lives in one place.
- **oxlint** instead of ESLint: it is the Vite template's current default
  and is much faster. Rules live in `web/.oxlintrc.json`.
- **TypeScript strict mode** is on explicitly in `web/tsconfig.app.json`.
- **CSS Modules** for styling (`*.module.css` next to each component): class
  names are scoped per component, no extra library needed. Tailwind may come
  later if styling grows.
- **Smart parent, dumb children**: `SearchPage` owns state and talks to the
  API; `SearchBar`, `ResultList` and `ResultItem` only receive props.
- **Search as you type** with a 300 ms debounce (Phase 2). Enter skips the
  wait.
- **The URL is the source of truth for the search** (Phase 5): `?q=&page=`.
  Typing *replaces* the history entry, Enter/suggestions/page changes *push*
  one, so Back steps between real searches, not letters. Plain History API,
  no router library (one page only).
- **Page size 5** while the mock has 12 documents; 10 with a real corpus.
- **TanStack Query** for server data: per-query cache keys fix the race
  condition, outdated requests are cancelled with `AbortSignal`, previous
  results stay visible (dimmed) while the next ones load.
- **One API module** (`api/searchApi.ts`): mock when `VITE_API_BASE_URL` is
  empty, real backend when it is set. Switching is config, not code.
- **Autocomplete as an ARIA combobox** (Phase 3): input `role="combobox"` +
  `role="listbox"`, `aria-activedescendant` for the active option; full
  keyboard support. Suggestions debounce at 150 ms (search at 300 ms).
- **Highlighting trusts nothing** (Phase 4): `shared/highlight.ts` clamps,
  sorts and merges whatever ranges the backend sends, and is unit-tested.
- **Score explanation is opt-in** (Phase 6): `explain=true` on the request,
  `explanation` factors on each result. The "Show scoring" switch is
  remembered in localStorage.
- **Vitest** for unit tests (`npm test`), the Vite-native test runner.
- **Mock dev helpers**: searching `!error` makes the mock fail, to see the
  error state; a few hard-coded typos (`fuzy`, `serch`, `rankng`, ...)
  return a "Did you mean?" answer.

## Session log

### 2026-11-04 · Phase 0
- Scaffolded `web/` with Vite (React + TS), removed the template demo.
- Added the search contract (`docs/api-contract.md`, `types.ts`).
- Added the mock API (`mockSearch.ts`, `mockData.ts`).
- Next: Phase 1, the search page.

### 2026-12-16 · Phase 1
- Added `SearchPage` (state + mock API call) and the components
  `SearchBar`, `ResultList`, `ResultItem`.
- Handles: empty input (clears the page), no results, API error,
  "Searching…" button state.
- Known weakness, left on purpose for Phase 2: two overlapping searches can
  finish in the wrong order and show stale results (race condition).
- Next: Phase 2, debounce + TanStack Query + fixing that race condition.

### 2026-12-16 · Phase 2
- Search as you type: `useDebouncedValue` (300 ms), Enter flushes it.
- `useSearch` hook on TanStack Query; `QueryClient` in `main.tsx`
  (30 s stale time, 1 retry).
- Fixed the Phase 1 race condition: answers are stored per query key and
  stale requests are aborted.
- `searchApi.ts` switches between mock and real API via `.env`
  (`web/.env.example`).
- Error state with a "Try again" button; dimmed old results while loading.

### 2026-12-16 · Phase 3
- New endpoint in the contract: `GET /api/suggest?q=&limit=`.
- Naive mock (`mockSuggest.ts`): words that start with the prefix. The real
  one (trie + ranking) is backend work.
- `SearchBar` is now a combobox: ArrowUp/Down, Enter, Escape, mouse; the
  completion part of each suggestion is bold.

### 2026-12-16 · Phase 4
- Matched words are highlighted with `<mark>` (`HighlightedText`), using the
  `highlights` ranges from the API.
- Contract: optional `didYouMean` on the search response; shown as a
  clickable "Did you mean …?" that searches the correction.
- Added Vitest and 7 tests for the range-splitting logic.

### 2026-12-16 · Phase 5
- `useUrlSearchState`: q and page live in the URL; Back/Forward work and
  the input follows them; tab title shows the query.
- `Pagination` component with a page window (`1 … 5 6 7 … 20`), keyboard
  and screen-reader friendly (`aria-current`).
- Out-of-range pages (`?page=99`) show a "go to first page" link; bad
  values (`?page=abc`) fall back to page 1.
- 10 more unit tests (17 total).

### 2026-12-16 · Phase 6
- Contract: `explain=true` adds `explanation` (factors that sum to `score`).
- "Show scoring" switch (remembered per browser) shows each result's rank
  and a bar breakdown of its score; warns if factors don't add up.
- README rewritten for the finished frontend; backend plan added above.
- **Frontend done.** Next: backend step 1 (tokenizer), then Phase 7.
