/**
 * Add PDF / TXT / MD files: pick them, or drag them onto the drop zone.
 * Unsupported files are listed as skipped, so nothing disappears silently.
 */
import { useState, type DragEvent, type FormEvent } from 'react'
import { FILE_ACCEPT, formatBytes, isSupportedFile } from '../fileFilters'
import { useUploadSource } from '../useSourceMutations'
import styles from './forms.module.css'

export function FilesForm() {
  const [name, setName] = useState('')
  const [files, setFiles] = useState<File[]>([])
  const [isDragging, setIsDragging] = useState(false)
  const upload = useUploadSource()

  const accepted = files.filter(isSupportedFile)
  const skipped = files.filter((file) => !isSupportedFile(file))

  function addFiles(list: FileList | null) {
    if (!list) return
    // Add to what is already picked, without duplicates (same name + size).
    setFiles((current) => {
      const seen = new Set(current.map((file) => `${file.name}:${file.size}`))
      return [...current, ...Array.from(list).filter((file) => !seen.has(`${file.name}:${file.size}`))]
    })
    upload.reset()
  }

  function handleDrop(event: DragEvent<HTMLLabelElement>) {
    event.preventDefault() // otherwise the browser opens the dropped file
    setIsDragging(false)
    addFiles(event.dataTransfer.files)
  }

  function handleSubmit(event: FormEvent<HTMLFormElement>) {
    event.preventDefault()
    if (accepted.length === 0) return
    upload.mutate(
      { kind: 'files', name: name.trim() || defaultName(accepted), files: accepted },
      {
        onSuccess: () => {
          setFiles([])
          setName('')
        },
      },
    )
  }

  return (
    <form className={styles.form} onSubmit={handleSubmit}>
      <label
        className={isDragging ? `${styles.dropzone} ${styles.dragging}` : styles.dropzone}
        onDragOver={(event) => {
          event.preventDefault()
          setIsDragging(true)
        }}
        onDragLeave={() => setIsDragging(false)}
        onDrop={handleDrop}
      >
        <input
          type="file"
          multiple
          accept={FILE_ACCEPT}
          className={styles.fileInput}
          onChange={(event) => {
            addFiles(event.target.files)
            event.target.value = '' // allow picking the same file again
          }}
        />
        <span>
          Drop files here or <span className={styles.pickLink}>choose files</span>
        </span>
        <span className={styles.help}>PDF, TXT, MD · up to 100 MB each</span>
      </label>

      {files.length > 0 && (
        <>
          <ul className={styles.selection} aria-label="Selected files">
            {accepted.map((file) => (
              <li key={`${file.name}:${file.size}`}>
                {file.name} · {formatBytes(file.size)}
              </li>
            ))}
            {skipped.map((file) => (
              <li key={`${file.name}:${file.size}`}>
                {file.name}: skipped (not PDF/TXT/MD, or over 100 MB)
              </li>
            ))}
          </ul>
          <button type="button" className={styles.textButton} onClick={() => setFiles([])}>
            Clear selection
          </button>
        </>
      )}

      <div className={styles.field}>
        <label className={styles.label} htmlFor="files-name">
          Name <span className={styles.optional}>(optional)</span>
        </label>
        <input
          id="files-name"
          className={styles.input}
          value={name}
          onChange={(event) => setName(event.target.value)}
          placeholder={accepted.length > 0 ? defaultName(accepted) : 'e.g. AI course lectures'}
        />
      </div>

      <div className={styles.row}>
        <button type="submit" className={styles.submit} disabled={accepted.length === 0 || upload.isPending}>
          {upload.isPending ? 'Uploading…' : `Add ${accepted.length || ''} file${accepted.length === 1 ? '' : 's'}`}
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

/** One file: its name; several: "3 files". */
function defaultName(files: File[]): string {
  return files.length === 1 ? files[0].name : `${files.length} files`
}
