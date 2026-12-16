# Search Engine

A search engine built from scratch: fuzzy matching, ranking and a web UI.
No Elasticsearch, no search library: the indexing and ranking algorithms are
written by hand.

| Part       | Folder      | Stack                                   | Status                         |
|------------|-------------|-----------------------------------------|--------------------------------|
| Frontend   | `web/`      | React, TypeScript, Vite, TanStack Query | Done (runs on a mock API)      |
| Backend    | `backend/`  | .NET                                    | Next                           |

The two halves talk only through the contract in
[`docs/api-contract.md`](docs/api-contract.md). Until the backend exists,
the frontend runs against a deliberately naive in-browser mock.

## What the UI does

- **Search as you type**, with debouncing and cancelled stale requests
- **Autocomplete** with full keyboard support (accessible combobox)
- **Highlighted matches** in titles and snippets
- **"Did you mean …?"** for misspelled queries
- **Shareable URLs** (`?q=fuzzy&page=2`) with working Back/Forward
- **Pagination**
- **"Show scoring"** debug mode: a breakdown of how each result's score was
  built, the window into the ranking algorithm

Try in the mock: `fuzzy`, `search`, `e` (several pages), `fuzy` (Did you
mean), `!error` (error state).

## Run the frontend

```bash
cd web
npm install
npm run dev
```

Scripts: `npm run dev`, `npm run build`, `npm test`, `npm run lint`,
`npm run typecheck`.

To use the real backend instead of the mock, copy `web/.env.example` to
`web/.env.local` and set `VITE_API_BASE_URL` (e.g. `http://localhost:5000`).

## Project log

See [`PROGRESS.md`](PROGRESS.md) for what has been done, the decisions behind
it, and what comes next.
