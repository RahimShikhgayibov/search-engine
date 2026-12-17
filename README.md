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

### Live Obsidian vault (WSL2 too)

On **Sources → Obsidian vault → Live folder**, paste the vault's path. A
Windows path such as `C:\Users\you\Obsidian\Study` works under WSL2 (it is
read as `/mnt/c/Users/you/Obsidian/Study`). Edits in Obsidian show up in
search within seconds:

- on a Linux disk, inotify reports changes at once;
- on a Windows drive (`/mnt/c/...`) inotify sees nothing under WSL2, so the
  folder is checked every 3 seconds instead (`--poll-interval 1` for faster,
  `--watch-mode poll|inotify` to force a method).

Live folders are only allowed while the server listens on this computer
(the default `127.0.0.1`). With `--host 0.0.0.0` they are off unless you
name the folders it may read: `--allow-folder /home/you/Notes`. Extra
options go through the script: `./scripts/run-local.sh --poll-interval 1`.

## What it does

- **Your own sources**: PDF/TXT/MD files (drag & drop), an Obsidian vault
  folder, or a website to crawl (robots.txt respected); live indexing status,
  re-index / re-crawl, delete
- **Live folders**: a vault or folder read in place and kept in sync as you
  edit (inotify, or polling on WSL2's Windows drives)
- **Forms of a word** (stemming): `indexing` also finds `indexes`
  (Snowball/Porter2, checked against its official 42,649 test words), and
  `şəhər` finds `şəhərdə`, `şəhərlər`, `şəhərdir` (a careful Azerbaijani
  stemmer with its own test set; `alma`, `gəlin` stay whole)
- **Phrase search** (`"binary search"`), titles count extra, a swap of two
  letters is one typo, and scanned PDFs are reported instead of silently
  "Ready"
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
