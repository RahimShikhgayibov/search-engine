/**
 * Demo data so the app is not empty on first run: three sources, one of
 * each kind, with a few documents each.
 */
import type { Source } from '../api/types'
import type { MockDocument } from './store'

const created = '2026-12-16T10:00:00Z'

export const seedSources: Source[] = [
  {
    id: 'src-notes',
    name: 'Study notes (demo vault)',
    kind: 'obsidian',
    status: 'ready',
    documentCount: 4,
    createdAt: created,
    vaultName: 'Study',
  },
  {
    id: 'src-pdfs',
    name: 'Course PDFs (demo)',
    kind: 'files',
    status: 'ready',
    documentCount: 4,
    createdAt: created,
    warning:
      '1 PDF has (almost) no text to search (scanned pages? Text recognition is not supported yet): Scanned handout.pdf.',
  },
  {
    id: 'src-site',
    name: 'Search wiki (demo site)',
    kind: 'website',
    status: 'ready',
    documentCount: 4,
    createdAt: created,
    url: 'https://search-wiki.example.org/',
    maxPages: 50,
  },
]

const note = (id: string, path: string, title: string, content: string): MockDocument => ({
  id,
  sourceId: 'src-notes',
  title,
  content,
  location: { type: 'markdown', path },
})

const pdf = (id: string, path: string, page: number, title: string, content: string): MockDocument => ({
  id,
  sourceId: 'src-pdfs',
  title,
  content,
  location: { type: 'pdf', path, page },
})

const page = (id: string, slug: string, title: string, content: string): MockDocument => ({
  id,
  sourceId: 'src-site',
  title,
  content,
  location: { type: 'web', url: `https://search-wiki.example.org/${slug}` },
})

export const seedDocuments: MockDocument[] = [
  note('1', 'Algorithms/Binary search.md', 'Binary search explained',
    '# Binary search\n\nBinary search finds an item in a sorted array by halving the search range each step.\n\nTime: O(log n). Needs the array to be sorted first. See also [[Inverted index basics]].'),
  note('2', 'Algorithms/Levenshtein distance.md', 'Levenshtein distance',
    '# Levenshtein distance\n\nThe minimum number of single-character edits (insert, delete, replace) needed to turn one word into another.\n\nClassic dynamic programming: a (n+1) x (m+1) table. kitten -> sitting = 3.'),
  note('3', 'Search/Inverted index basics.md', 'Inverted index basics',
    '# Inverted index\n\nAn inverted index maps each term to the list of documents that contain it, often with positions.\n\nIt is the core data structure of every search engine.'),
  note('4', 'Search/Stop words.md', 'Stop words',
    '# Stop words\n\nVery common words such as "the" and "a" are often ignored when building a search index, because they appear everywhere and carry little meaning.'),
  pdf('5', 'IR-lecture-03.pdf', 4, 'TF-IDF ranking',
    'TF-IDF scores a term higher when it is frequent in a document but rare across the corpus. tf counts occurrences in the document; idf = log(N / df) rewards rare terms.'),
  pdf('6', 'IR-lecture-04.pdf', 2, 'BM25 in practice',
    'BM25 improves on TF-IDF with term saturation and document length normalization. Parameters k1 (about 1.2) and b (about 0.75) control both effects.'),
  pdf('7', 'IR-lecture-05.pdf', 7, 'Fuzzy search with tries',
    'A trie lets fuzzy search prune whole branches that are already too many edits away. Walking the trie with a Levenshtein row per node avoids comparing against every word.'),
  pdf('8', 'Fuzzy-systems.pdf', 12, 'Fuzzy logic for ranking',
    'Fuzzy logic combines partial signals like freshness and relevance into one score, using membership functions instead of hard thresholds.'),
  page('9', 'pagerank', 'PageRank intuition',
    'PageRank treats links as votes, where votes from important pages count for more. It is computed by repeatedly passing rank along links until the values settle.'),
  page('10', 'tokenization', 'Tokenization and stemming',
    'Search engines split text into tokens and reduce words like "searching" to "search". Azerbaijani needs care: "kitablarımızdan" should still match "kitab".'),
  page('11', 'autocomplete', 'Autocomplete with prefix trees',
    'Prefix trees return every word that starts with what the user has typed so far. Store a frequency on each node to suggest the most common completions first.'),
  page('12', 'did-you-mean', 'Did you mean? Spelling correction',
    'Spelling correction suggests the closest known word when a search returns few results, for example "seher" -> "şəhər" or "fuzy" -> "fuzzy".'),
]
