import { Link } from 'react-router'

export function NotFoundPage() {
  return (
    <main style={{ maxWidth: 720, margin: '0 auto', padding: '48px 16px' }}>
      <h1>Page not found</h1>
      <p>
        <Link to="/">Back to search</Link>
      </p>
    </main>
  )
}
