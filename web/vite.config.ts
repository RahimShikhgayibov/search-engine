import react from '@vitejs/plugin-react'
import { defineConfig } from 'vite'

// https://vite.dev/config/
export default defineConfig({
  plugins: [react()],
  server: {
    // With VITE_API_BASE_URL=/ the app calls /api/... on its own address;
    // during `npm run dev` those calls are forwarded to the C++ server.
    // (Unused with the mock.) Change the target if the server runs elsewhere.
    proxy: {
      '/api': 'http://127.0.0.1:5000',
    },
  },
})
