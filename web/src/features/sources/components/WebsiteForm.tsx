/**
 * Add a website: the crawler starts at the URL and follows links on the
 * same site, up to a page limit. Crawling itself happens in the backend.
 */
import { useState, type FormEvent } from 'react'
import { useAddWebsite } from '../useSourceMutations'
import styles from './forms.module.css'

const DEFAULT_MAX_PAGES = 100
const MAX_PAGES_LIMIT = 500

/** "learn.microsoft.com" from a URL, or '' while it is not valid yet. */
function hostOf(url: string): string {
  try {
    return new URL(url).host
  } catch {
    return ''
  }
}

export function WebsiteForm() {
  const [url, setUrl] = useState('')
  const [name, setName] = useState('')
  const [maxPages, setMaxPages] = useState(String(DEFAULT_MAX_PAGES))
  const add = useAddWebsite()

  const host = hostOf(url.trim())
  const pages = Number(maxPages)
  const pagesValid = Number.isInteger(pages) && pages >= 1 && pages <= MAX_PAGES_LIMIT

  function handleSubmit(event: FormEvent<HTMLFormElement>) {
    event.preventDefault()
    if (!host || !pagesValid) return
    add.mutate(
      { url: url.trim(), name: name.trim() || host, maxPages: pages },
      {
        onSuccess: () => {
          setUrl('')
          setName('')
          setMaxPages(String(DEFAULT_MAX_PAGES))
        },
      },
    )
  }

  return (
    <form className={styles.form} onSubmit={handleSubmit}>
      <div className={styles.field}>
        <label className={styles.label} htmlFor="site-url">
          Start URL
        </label>
        <input
          id="site-url"
          className={styles.input}
          type="url"
          required
          value={url}
          onChange={(event) => {
            setUrl(event.target.value)
            add.reset()
          }}
          placeholder="https://learn.microsoft.com/en-us/dotnet/csharp/"
          inputMode="url"
          autoComplete="url"
        />
        <p className={styles.help}>
          Only pages on {host ? <strong>{host}</strong> : 'the same site'}, under this path, are crawled. The crawler
          respects robots.txt and waits between requests.
        </p>
      </div>

      <div className={styles.field}>
        <label className={styles.label} htmlFor="site-name">
          Name <span className={styles.optional}>(optional)</span>
        </label>
        <input
          id="site-name"
          className={styles.input}
          value={name}
          onChange={(event) => setName(event.target.value)}
          placeholder={host || 'e.g. .NET docs'}
        />
      </div>

      <div className={styles.field}>
        <label className={styles.label} htmlFor="site-max">
          Max pages
        </label>
        <input
          id="site-max"
          className={`${styles.input} ${styles.small}`}
          type="number"
          min={1}
          max={MAX_PAGES_LIMIT}
          required
          value={maxPages}
          onChange={(event) => setMaxPages(event.target.value)}
        />
        <p className={pagesValid ? styles.help : styles.error}>Between 1 and {MAX_PAGES_LIMIT}.</p>
      </div>

      <div className={styles.row}>
        <button type="submit" className={styles.submit} disabled={!host || !pagesValid || add.isPending}>
          {add.isPending ? 'Adding…' : 'Add website'}
        </button>
        {add.isError && (
          <p className={styles.error} role="alert">
            {add.error.message}
          </p>
        )}
        {add.isSuccess && (
          <p className={styles.success} role="status">
            Added. Crawling has started below.
          </p>
        )}
      </div>
    </form>
  )
}
