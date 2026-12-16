/**
 * "Add a source" with three modes:
 *
 *   Files           pick or drop PDF / TXT / MD files
 *   Obsidian vault  pick the vault folder (only .md notes are sent)
 *   Website         a start URL and a page limit for the crawler
 *
 * Each mode is its own small form. The mode switch is a radio group, which
 * gives keyboard support (arrow keys) and screen-reader labels for free.
 */
import { useState } from 'react'
import { FilesForm } from './FilesForm'
import { VaultForm } from './VaultForm'
import { WebsiteForm } from './WebsiteForm'
import styles from './AddSourcePanel.module.css'

type Mode = 'files' | 'obsidian' | 'website'

const MODES: { value: Mode; label: string; hint: string }[] = [
  { value: 'files', label: 'Files', hint: 'PDF, TXT or Markdown files.' },
  { value: 'obsidian', label: 'Obsidian vault', hint: 'Your whole vault folder; only notes (.md) are sent.' },
  { value: 'website', label: 'Website', hint: 'Pages of one site, crawled by the backend.' },
]

export function AddSourcePanel() {
  const [mode, setMode] = useState<Mode>('files')
  const current = MODES.find((m) => m.value === mode)!

  return (
    <section className={styles.panel} aria-labelledby="add-source-heading">
      <h2 id="add-source-heading" className={styles.heading}>
        Add a source
      </h2>

      <fieldset className={styles.modes}>
        <legend className={styles.visuallyHidden}>Source type</legend>
        {MODES.map((m) => (
          <label key={m.value} className={m.value === mode ? `${styles.mode} ${styles.modeActive}` : styles.mode}>
            <input
              type="radio"
              name="source-mode"
              value={m.value}
              checked={m.value === mode}
              onChange={() => setMode(m.value)}
              className={styles.visuallyHidden}
            />
            {m.label}
          </label>
        ))}
      </fieldset>
      <p className={styles.hint}>{current.hint}</p>

      {/* `key` resets a form's state when switching modes. */}
      {mode === 'files' && <FilesForm key="files" />}
      {mode === 'obsidian' && <VaultForm key="obsidian" />}
      {mode === 'website' && <WebsiteForm key="website" />}
    </section>
  )
}
