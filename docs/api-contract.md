# API contract

The single source of truth for how `web/` (frontend) and `backend/` talk.
The TypeScript mirror lives in `web/src/features/search/types.ts`.
Change both in the same commit.

## `GET /api/search`

### Query parameters

| Name       | Type   | Required | Default | Notes                         |
|------------|--------|----------|---------|-------------------------------|
| `q`        | string | yes      |         | The raw text the user typed.  |
| `page`     | int    | no       | `1`     | 1-based.                      |
| `pageSize` | int    | no       | `10`    | Max `50`.                     |

### Response `200 OK`

```json
{
  "results": [
    {
      "id": "4",
      "title": "TF-IDF ranking",
      "snippet": "TF-IDF scores a term higher when it is frequent ...",
      "score": 3.0,
      "highlights": [
        { "field": "title", "start": 0, "end": 6 }
      ]
    }
  ],
  "total": 1,
  "page": 1,
  "pageSize": 10,
  "tookMs": 4
}
```

- `score`: higher is more relevant. The scale is up to the backend.
- `highlights`: `[start, end)` character ranges inside `title` or `snippet`.
  The frontend uses them to bold the matched parts. The backend decides
  what counts as a match (exact, fuzzy, stemmed, ...).
- Results are already sorted by relevance. The frontend does not re-sort.

### Errors

| Status | When                                   | Body                                 |
|--------|----------------------------------------|--------------------------------------|
| `400`  | `q` missing, or `pageSize` out of range | `{ "error": "human-readable reason" }` |
| `500`  | Unexpected server error                 | `{ "error": "..." }`                 |

## Planned (not yet implemented)

- `GET /api/suggest?q=` for autocomplete (Phase 3)
- `didYouMean` field on the search response (Phase 4)
- Score breakdown for the debug panel (Phase 6)
