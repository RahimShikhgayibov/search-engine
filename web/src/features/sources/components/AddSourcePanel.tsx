/**
 * "Add a source" with three modes:
 *
 *   Files           pick or drop PDF / TXT / MD files, or watch a folder
 *   Obsidian vault  watch the vault folder (live), or upload a copy of it
 *   Website         a start URL and a page limit for the crawler
 *
 * Files and vaults can come two ways:
 *   Live folder  the server reads the folder where it is and keeps it in
 *                sync; only when the server runs on this computer
 *   Upload       the browser sends copies; works wherever the server runs
 *
 * Each mode is its own small form. The switches are radio groups, which
 * give keyboard support (arrow keys) and screen-reader labels for free.
 */
import { useState } from 'react'
import { FilesForm } from './FilesForm'
import { FolderForm } from './FolderForm'
import { VaultForm } from './VaultForm'
import { WebsiteForm } from './WebsiteForm'
import { useConfig } from '../useConfig'
import styles from './AddSourcePanel.module.css'

type Mode = 'files' | 'obsidian' | 'website'
type How = 'live' | 'upload'

const MODES: { value: Mode; label: string; hint: string }[] = [
  { value: 'files', label: 'Files', hint: 'PDF, TXT or Markdown files.' },
  { value: 'obsidian', label: 'Obsidian vault', hint: 'Your whole vault; only notes (.md) are read.' },
  { value: 'website', label: 'Website', hint: 'Pages of one site, crawled by the backend.' },
]

const HOWS: { value: How; label: string }[] = [
  { value: 'live', label: 'Live folder' },
  { value: 'upload', label: 'Upload a copy' },
]

export function AddSourcePanel() {
  const [mode, setMode] = useState<Mode>('files')
  // A vault is best watched live; loose files are usually dropped in.
  const [how, setHow] = useState<Record<'files' | 'obsidian', How>>({ files: 'upload', obsidian: 'live' })
  const current = MODES.find((m) => m.value === mode)!
  const config = useConfig()
  const liveAllowed = config.data?.localFolders.enabled ?? false
  const way: How = mode !== 'website' && liveAllowed ? how[mode] : 'upload'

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

      {mode !== 'website' && liveAllowed && (
        <fieldset className={styles.hows}>
          <legend className={styles.visuallyHidden}>How to add it</legend>
          {HOWS.map((h) => (
            <label key={h.value} className={styles.how}>
              <input
                type="radio"
                name={`source-how-${mode}`}
                value={h.value}
                checked={h.value === way}
                onChange={() => setHow((old) => ({ ...old, [mode]: h.value }))}
              />
              {h.label}
              <span className={styles.howHint}>
                {h.value === 'live' ? 'read in place, kept in sync' : 'works when the server runs elsewhere'}
              </span>
            </label>
          ))}
        </fieldset>
      )}

      {/* `key` resets a form's state when switching modes. */}
      {mode === 'files' && (way === 'live' ? <FolderForm key="files-live" kind="files" /> : <FilesForm key="files" />)}
      {mode === 'obsidian' &&
        (way === 'live' ? <FolderForm key="obsidian-live" kind="obsidian" /> : <VaultForm key="obsidian" />)}
      {mode === 'website' && <WebsiteForm key="website" />}
    </section>
  )
}
