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
| `explain`  | bool   | no       | `false` | Add `explanation` to results. |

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
  "tookMs": 4,
  "didYouMean": null
}
```

- `score`: higher is more relevant. The scale is up to the backend.
- `highlights`: `[start, end)` character ranges inside `title` or `snippet`.
  The frontend uses them to bold the matched parts. The backend decides
  what counts as a match (exact, fuzzy, stemmed, ...).
- Results are already sorted by relevance. The frontend does not re-sort.
- Highlight ranges may be unsorted or overlap; the frontend merges them.
- `didYouMean`: a corrected query (`"fuzy"` -> `"fuzzy"`), or `null` /
  absent when the query looks fine. The UI shows it as a clickable
  "Did you mean …?" link. How it is computed (Levenshtein distance over the
  index vocabulary, ...) is up to the backend.

### Errors

| Status | When                                   | Body                                 |
|--------|----------------------------------------|--------------------------------------|
| `400`  | `q` missing, or `pageSize` out of range | `{ "error": "human-readable reason" }` |
| `500`  | Unexpected server error                 | `{ "error": "..." }`                 |

### Score explanation (`explain=true`)

With `explain=true`, every result also carries how its score was built.
The frontend shows it in the debug panel ("Show scoring").

```json
{
  "id": "6",
  "title": "Fuzzy search with tries",
  "score": 3.0,
  "highlights": [],
  "explanation": [
    { "label": "BM25: 'fuzzy' in title",   "value": 2.1, "detail": "tf=1, idf=1.79, boost=1.2" },
    { "label": "BM25: 'fuzzy' in snippet", "value": 0.9, "detail": "tf=1, idf=1.79" }
  ]
}
```

- `value`s add up to `score`.
- `label` is short; `detail` (optional) holds the raw numbers.
- Factors are free-form: when the ranking changes (TF-IDF -> BM25 ->
  fuzzy penalties, ...), only the backend changes.

## `GET /api/suggest`

Autocomplete: completions for what the user has typed so far.

### Query parameters

| Name    | Type   | Required | Default | Notes                         |
|---------|--------|----------|---------|-------------------------------|
| `q`     | string | yes      |         | The prefix typed so far.      |
| `limit` | int    | no       | `5`     | Max `10`.                     |

### Response `200 OK`

```json
{ "suggestions": ["fuzzy", "fuzzy logic for ranking"] }
```

- Best suggestion first. The backend decides what "best" means
  (frequency, popularity, a trie walk, ...).
- An empty list is a valid answer.
- Errors: same shape as `/api/search`.

