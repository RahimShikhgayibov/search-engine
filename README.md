# Search Engine

A personal search engine built from scratch: search your own PDFs, text
files, Obsidian notes and chosen websites in one place.
No Elasticsearch, no search library: tokenizing, indexing, BM25 ranking,
typo-tolerant matching, autocomplete and crawling are written from scratch
in C++20.

| Part       | Folder      | Stack                                                  | Status |
|------------|-------------|--------------------------------------------------------|--------|
| Frontend   | `web/`      | React, TypeScript, Vite, TanStack Query, React Router  | Done   |
| Backend    | `backend/`  | C++20, CMake, GoogleTest; utf8proc, Poppler, libcurl, gumbo, cpp-httplib, nlohmann/json | Done |

The two halves talk only through the contract in
[`docs/api-contract.md`](docs/api-contract.md). The frontend can also run on
its own against a small in-browser mock.

## Run the whole product

Linux (or WSL on Windows), with Node.js 22+:

```bash
sudo apt install g++ cmake pkg-config libutf8proc-dev libgtest-dev \
  libpoppler-cpp-dev nlohmann-json3-dev libcpp-httplib-dev libcurl4-openssl-dev libgumbo-dev
./scripts/run-local.sh          # builds both halves, then serves everything
```

Open http://127.0.0.1:5000, go to **Sources**, add files, a vault folder or
a website, then search. Data is kept in `./data` between runs
(`PORT=8080 DATA=~/search-data ./scripts/run-local.sh` to change either).

## What it does

- **Your own sources**: PDF/TXT/MD files (drag & drop), an Obsidian vault
  folder, or a website to crawl (robots.txt respected); live indexing status,
  re-index / re-crawl, delete
- **Ranked search** (BM25) across all sources or one; each result shows where
  it comes from (PDF and page, note path, or web page)
- **Azerbaijani-aware**: `seher` finds `Şəhər`, `ILDIZ` finds `ıldız`
- **Typo tolerance** and **"Did you mean …?"**: `binarry serch` finds
  "binary search"
- **Autocomplete** of the word being typed, most common words first
- **Document viewer**: full text with matches marked and Previous/Next;
  open the original page, the PDF at the right page, or the note in Obsidian
- **"Show scoring"**: how each result's score was built, term by term
- Search as you type, shareable URLs, pagination, keyboard support

## Develop

Backend (tests run under AddressSanitizer + UBSan):

```bash
cd backend
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DSEARCH_SANITIZE=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/search-server --port 5000 --data ./data     # the API alone
```

Frontend:

```bash
cd web
npm install
npm run dev                                   # with the in-browser mock
echo "VITE_API_BASE_URL=/" > .env.local       # ...or with the C++ server on :5000
npm run dev
```

Scripts: `npm run dev`, `npm run build`, `npm test`, `npm run lint`,
`npm run typecheck`. CI (GitHub Actions) runs the backend tests in three
builds (sanitizers, ThreadSanitizer, release) and the web checks on every
pull request.

## Project log

See [`PROGRESS.md`](PROGRESS.md) for every step, the decisions behind it and
what could come next.
