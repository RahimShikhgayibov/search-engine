/**
 * Root component.
 *
 * Phase 0: only proves the app runs. The real search page arrives in Phase 1,
 * built from components in src/features/search/components.
 */
function App() {
  return (
    <main style={{ maxWidth: 720, margin: '0 auto', padding: '48px 16px' }}>
      <h1>Search Engine</h1>
      <p style={{ color: 'var(--muted)' }}>
        Frontend skeleton is ready. The search box comes in Phase 1.
      </p>
    </main>
  )
}

export default App
