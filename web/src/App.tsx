/**
 * Routes of the app. Every page is rendered inside <Layout> (top bar + nav).
 *
 *   /           search
 *   *           anything else: "page not found"
 */
import { BrowserRouter, Route, Routes } from 'react-router'
import { Layout } from './app/Layout'
import { NotFoundPage } from './app/NotFoundPage'
import { SearchPage } from './features/search/SearchPage'

function App() {
  return (
    <BrowserRouter>
      <Routes>
        <Route element={<Layout />}>
          <Route index element={<SearchPage />} />
          <Route path="*" element={<NotFoundPage />} />
        </Route>
      </Routes>
    </BrowserRouter>
  )
}

export default App
