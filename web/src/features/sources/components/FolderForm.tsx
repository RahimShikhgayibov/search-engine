/**
 * Add a live folder: a folder on the computer the server runs on, read in
 * place and kept in sync (edit a note in Obsidian -> search shows it).
 *
 * A browser can't hand a folder's PATH to a page (only copies of files), so
 * the user pastes the path. A Windows path works too when the server runs
 * in WSL: the form shows which Linux path it becomes, and whether changes
 * there are seen at once or checked every few seconds.
 */
import { useState, type FormEvent } from 'react'
import { formatInterval, isWindowsDrive, normalizeFolderInput } from '../liveFolder'
import { useConfig } from '../useConfig'
import { useAddFolder } from '../useSourceMutations'
import styles from './forms.module.css'

interface Props {
  kind: 'files' | 'obsidian'
}

export function FolderForm({ kind }: Props) {
  const [path, setPath] = useState('')
  const [name, setName] = useState('')
  const add = useAddFolder()
  const config = useConfig()

  const folder = normalizeFolderInput(path)
  const changed = folder !== '' && folder !== path.trim()
  const pollEvery = formatInterval(config.data?.localFolders.pollIntervalMs ?? 3000)
  const placeholder = kind === 'obsidian' ? 'C:\\Users\\you\\Obsidian\\Study  or  /home/you/Study' : '/home/you/Lectures'

  function handleSubmit(event: FormEvent<HTMLFormElement>) {
    event.preventDefault()
    if (!folder) return
    add.mutate(
      { kind, path: folder, name: name.trim() },
      {
        onSuccess: () => {
          setPath('')
          setName('')
        },
      },
    )
  }

  return (
    <form className={styles.form} onSubmit={handleSubmit}>
      <div className={styles.field}>
        <label className={styles.label} htmlFor={`folder-path-${kind}`}>
          {kind === 'obsidian' ? 'Vault folder on this computer' : 'Folder on this computer'}
        </label>
        <input
          id={`folder-path-${kind}`}
          className={styles.input}
          required
          value={path}
          onChange={(event) => {
            setPath(event.target.value)
            add.reset()
          }}
          placeholder={placeholder}
          spellCheck={false}
          autoComplete="off"
        />
        <p className={styles.help} aria-live="polite">
          {changed && (
            <>
              Read as <code>{folder}</code>.{' '}
            </>
          )}
          {folder && isWindowsDrive(folder)
            ? `A Windows drive: the folder is checked ${pollEvery} for changes.`
            : 'Nothing is copied: files are read where they are, and changes show up in search by themselves.'}
        </p>
      </div>

      <div className={styles.field}>
        <label className={styles.label} htmlFor={`folder-name-${kind}`}>
          Name <span className={styles.optional}>(optional)</span>
        </label>
        <input
          id={`folder-name-${kind}`}
          className={styles.input}
          value={name}
          onChange={(event) => setName(event.target.value)}
          placeholder={folder.split('/').pop() || (kind === 'obsidian' ? 'e.g. Study' : 'e.g. AI course')}
        />
      </div>

      <div className={styles.row}>
        <button type="submit" className={styles.submit} disabled={!folder || add.isPending}>
          {add.isPending ? 'Adding…' : 'Watch this folder'}
        </button>
        {add.isError && (
          <p className={styles.error} role="alert">
            {add.error.message}
          </p>
        )}
        {add.isSuccess && (
          <p className={styles.success} role="status">
            Added. Reading has started below.
          </p>
        )}
      </div>
    </form>
  )
}
