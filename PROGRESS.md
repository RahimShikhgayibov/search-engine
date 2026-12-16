# Progress

Shared log for every working session (any chat or tool). Read this first,
update it last.

**Working agreement:** backend is written by Rahim by hand. Frontend is
written by Claude, reviewed line by line by Rahim through pull requests.
Every few sessions Rahim writes one small frontend piece himself.

## Roadmap

| Phase | Goal                                                         | Status  |
|-------|--------------------------------------------------------------|---------|
| 0     | Setup: Vite + React + TS, folder structure, API contract     | Done    |
| 1     | Search box and result list against the mock API              | In review |
| 2     | Debounce, loading/error states, TanStack Query, race conditions | Next    |
| 3     | Autocomplete with keyboard navigation and accessibility      | Planned |
| 4     | Match highlighting and "Did you mean?"                       | Planned |
| 5     | Query in the URL and pagination                              | Planned |
| 6     | Debug panel showing each result's score breakdown            | Planned |
| 7     | Switch from the mock to the real .NET backend                | Planned |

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
- **Search on submit** (Enter or button) in Phase 1. Search-as-you-type needs
  debounce and is part of Phase 2.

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
