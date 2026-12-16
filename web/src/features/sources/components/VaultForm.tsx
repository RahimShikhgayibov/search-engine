/**
 * Add an Obsidian vault: pick the vault's folder.
 *
 * Browsers can pick a whole folder with the non-standard (but universally
 * supported) `webkitdirectory` attribute. Only Markdown notes are sent;
 * Obsidian's settings (.obsidian/), trash and attachments stay behind.
 */
import { useState, type FormEvent } from 'react'
import { folderName, formatBytes, vaultNotes } from '../fileFilters'
import { useUploadSource } from '../useSourceMutations'
import styles from './forms.module.css'

export function VaultForm() {
  const [allFiles, setAllFiles] = useState<File[]>([])
  const [name, setName] = useState('')
  const [vaultName, setVaultName] = useState('')
  const upload = useUploadSource()

  const notes = vaultNotes(allFiles)
  const folder = folderName(allFiles)
  const totalBytes = notes.reduce((sum, file) => sum + file.size, 0)

  function handleSubmit(event: FormEvent<HTMLFormElement>) {
    event.preventDefault()
    if (notes.length === 0) return
    upload.mutate(
      {
        kind: 'obsidian',
        name: name.trim() || folder || 'Obsidian vault',
        vaultName: vaultName.trim() || folder,
        files: notes,
      },
      {
        onSuccess: () => {
          setAllFiles([])
          setName('')
          setVaultName('')
        },
      },
    )
  }

  return (
    <form className={styles.form} onSubmit={handleSubmit}>
      <label className={styles.dropzone}>
        <input
          type="file"
          multiple
          className={styles.fileInput}
          // React has no prop for this attribute, so set it on the element.
          ref={(input) => {
            input?.setAttribute('webkitdirectory', '')
          }}
          onChange={(event) => {
            setAllFiles(Array.from(event.target.files ?? []))
            upload.reset()
          }}
        />
        <span>
          <span className={styles.pickLink}>Choose your vault folder</span>
        </span>
        <span className={styles.help}>The folder that contains your notes (and the hidden .obsidian folder)</span>
      </label>

      {allFiles.length > 0 && (
        <p className={notes.length > 0 ? styles.help : styles.error} role="status">
          {notes.length > 0
            ? `“${folder}”: ${notes.length} note${notes.length === 1 ? '' : 's'} (${formatBytes(totalBytes)}) will be sent; ${allFiles.length - notes.length} other file${allFiles.length - notes.length === 1 ? '' : 's'} skipped.`
            : `No Markdown notes found in “${folder}”.`}
        </p>
      )}

      <div className={styles.field}>
        <label className={styles.label} htmlFor="vault-name">
          Name <span className={styles.optional}>(optional)</span>
        </label>
        <input
          id="vault-name"
          className={styles.input}
          value={name}
          onChange={(event) => setName(event.target.value)}
          placeholder={folder || 'e.g. Study notes'}
        />
      </div>

      <div className={styles.field}>
        <label className={styles.label} htmlFor="vault-obsidian-name">
          Vault name in Obsidian <span className={styles.optional}>(optional)</span>
        </label>
        <input
          id="vault-obsidian-name"
          className={styles.input}
          value={vaultName}
          onChange={(event) => setVaultName(event.target.value)}
          placeholder={folder || 'Same as the folder'}
        />
        <p className={styles.help}>Used for “Open in Obsidian” links. Usually the folder name.</p>
      </div>

      <div className={styles.row}>
        <button type="submit" className={styles.submit} disabled={notes.length === 0 || upload.isPending}>
          {upload.isPending ? 'Uploading…' : 'Add vault'}
        </button>
        {upload.isError && (
          <p className={styles.error} role="alert">
            {upload.error.message}
          </p>
        )}
        {upload.isSuccess && (
          <p className={styles.success} role="status">
            Added. Indexing has started below.
          </p>
        )}
      </div>
    </form>
  )
}
