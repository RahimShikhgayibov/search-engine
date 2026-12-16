/**
 * "Search in: [All sources ▾]" — limits the search to one source.
 * Only sources that are ready (indexed) can be picked.
 */
import { useId } from 'react'
import { SOURCE_KIND_LABEL } from '../../../shared/sourceLabels'
import { useSources } from '../../sources/useSources'
import styles from './SourceFilter.module.css'

interface SourceFilterProps {
  /** Selected source id; empty string = all sources. */
  value: string
  onChange: (sourceId: string) => void
}

export function SourceFilter({ value, onChange }: SourceFilterProps) {
  const id = useId()
  const { data: sources = [] } = useSources()
  const ready = sources.filter((s) => s.status === 'ready')
  // A link may point at a source that was deleted or is re-indexing:
  // keep it in the list so the select still shows what is applied.
  const selectedMissing = value !== '' && !ready.some((s) => s.id === value)

  return (
    <div className={styles.filter}>
      <label htmlFor={id} className={styles.label}>
        Search in
      </label>
      <select id={id} className={styles.select} value={value} onChange={(event) => onChange(event.target.value)}>
        <option value="">All sources</option>
        {ready.map((source) => (
          <option key={source.id} value={source.id}>
            {source.name} · {SOURCE_KIND_LABEL[source.kind]} ({source.documentCount})
          </option>
        ))}
        {selectedMissing && <option value={value}>Unavailable source</option>}
      </select>
    </div>
  )
}
