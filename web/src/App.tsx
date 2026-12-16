/**
 * Routes of the app. Every page is rendered inside <Layout> (top bar + nav).
 *
 *   /           search
 *   /sources    add and manage what gets searched
 *   /documents/:id?q=   read one document, matches marked
 *   *           anything else: "page not found"
 */
import { BrowserRouter, Route, Routes } from 'react-router'
import { Layout } from './app/Layout'
import { NotFoundPage } from './app/NotFoundPage'
import { DocumentPage } from './features/documents/DocumentPage'
import { SearchPage } from './features/search/SearchPage'
import { SourcesPage } from './features/sources/SourcesPage'

function App() {
  return (
    <BrowserRouter>
      <Routes>
        <Route element={<Layout />}>
          <Route index element={<SearchPage />} />
          <Route path="sources" element={<SourcesPage />} />
          <Route path="documents/:id" element={<DocumentPage />} />
          <Route path="*" element={<NotFoundPage />} />
        </Route>
      </Routes>
    </BrowserRouter>
  )
}

export default App
