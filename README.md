# Search Engine

A search engine built from scratch: fuzzy matching, ranking and a web UI.

| Part       | Folder      | Stack                       | Status                 |
|------------|-------------|-----------------------------|------------------------|
| Frontend   | `web/`      | React, TypeScript, Vite     | In progress (mock API) |
| Backend    | `backend/`  | .NET (planned)              | Not started            |

The two halves talk only through the contract in
[`docs/api-contract.md`](docs/api-contract.md). Until the backend exists,
the frontend runs against a deliberately naive mock.

## Run the frontend

```bash
cd web
npm install
npm run dev
```

Other scripts: `npm run build`, `npm run lint`, `npm run typecheck`.

## Project log

See [`PROGRESS.md`](PROGRESS.md) for what has been done, the decisions behind
it, and what comes next.
