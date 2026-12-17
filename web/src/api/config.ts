/** What the server offers (GET /api/config), e.g. whether live folders work. */
import { getJson, usesRealApi } from './client'
import type { ConfigResponse } from './types'

/** The mock pretends to run on your own computer: live folders on. */
const MOCK_CONFIG: ConfigResponse = { localFolders: { enabled: true, watchMode: 'auto', pollIntervalMs: 3000 } }

export function getConfig(signal?: AbortSignal): Promise<ConfigResponse> {
  if (!usesRealApi) return Promise.resolve(MOCK_CONFIG)
  return getJson<ConfigResponse>('/api/config', signal)
}
