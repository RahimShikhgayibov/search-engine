# Search Engine

A personal search engine built from scratch: search your own PDFs, text
files, Obsidian notes and chosen websites in one place.
No Elasticsearch, no search library: indexing, ranking, fuzzy matching and
crawling are written from scratch in C++20.

| Part       | Folder      | Stack                                   | Status                         |
|------------|-------------|-----------------------------------------|--------------------------------|
| Frontend   | `web/`      | React, TypeScript, Vite, TanStack Query, React Router | Done (runs on a mock API) |
| Backend    | `backend/`  | C++20, CMake, GoogleTest                | In progress (step 1: tokenizer) |

The two halves talk only through the contract in
[`docs/api-contract.md`](docs/api-contract.md). Until the backend exists,
the frontend runs against a deliberately naive in-browser mock.

## What the UI does

- **Add your own sources**: PDF/TXT/MD files (drag & drop), an Obsidian
  vault folder, or a website to crawl; live indexing status
- **Search across sources**: every result shows where it comes from (PDF
  and page, note path, or web page) and can be limited to one source
- **Document viewer**: full text with matches marked and Previous/Next;
  open the original page, the PDF at the right page, or the note in Obsidian
- **Search as you type**, with debouncing and cancelled stale requests
- **Autocomplete** with full keyboard support (accessible combobox)
- **Highlighted matches** in titles and snippets
- **"Did you mean …?"** for misspelled queries
- **Shareable URLs** (`?q=fuzzy&page=2`) with working Back/Forward
- **Pagination**
- **"Show scoring"** debug mode: a breakdown of how each result's score was
  built, the window into the ranking algorithm

Try in the mock: `fuzzy`, `search`, `e` (several pages), `fuzy` (Did you
mean), `!error` (error state). The mock starts with three demo sources: an
Obsidian vault, course PDFs and a website. Uploaded `.md`/`.txt` files are
really searchable in the mock; uploads are forgotten on page reload.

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

## Build and test the backend

Linux (or WSL on Windows):

```bash
sudo apt install g++ cmake pkg-config libutf8proc-dev libgtest-dev \
  libpoppler-cpp-dev nlohmann-json3-dev libcpp-httplib-dev libcurl4-openssl-dev libgumbo-dev
cd backend
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DSEARCH_SANITIZE=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Run the server (API on http://127.0.0.1:5000, data kept in `./data`):

```bash
./build/search-server --port 5000 --data ./data
```

## Project log

See [`PROGRESS.md`](PROGRESS.md) for what has been done, the decisions behind
it, and what comes next.
