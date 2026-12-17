/**
 * Managing sources: list, add (upload files / a vault, a live folder, or a
 * website), re-index and delete.
 */
import * as mock from '../mock/sources'
import { request, getJson, sendJson, usesRealApi } from './client'
import type { AddFolderRequest, AddWebsiteRequest, Source, SourcesResponse, UploadSourceRequest } from './types'

export function listSources(signal?: AbortSignal): Promise<SourcesResponse> {
  if (!usesRealApi) return mock.listSources(signal)
  return getJson<SourcesResponse>('/api/sources', signal)
}

export function uploadSource(input: UploadSourceRequest): Promise<Source> {
  if (!usesRealApi) return mock.uploadSource(input)
  // Files go as multipart/form-data. No Content-Type header here: the
  // browser sets it itself, including the multipart boundary.
  const form = new FormData()
  form.set('name', input.name)
  form.set('kind', input.kind)
  if (input.vaultName) form.set('vaultName', input.vaultName)
  for (const file of input.files) {
    // webkitRelativePath keeps folders ("SQL/Joins.md") for vault uploads.
    form.append('files', file, file.webkitRelativePath || file.name)
  }
  return request<Source>('/api/sources/upload', { method: 'POST', body: form })
}

/** A live folder: read in place on the server's computer and kept in sync. */
export function addFolder(input: AddFolderRequest): Promise<Source> {
  if (!usesRealApi) return mock.addFolder(input)
  return sendJson<Source>('POST', '/api/sources/folder', input)
}

export function addWebsite(input: AddWebsiteRequest): Promise<Source> {
  if (!usesRealApi) return mock.addWebsite(input)
  return sendJson<Source>('POST', '/api/sources/website', input)
}

export function reindexSource(id: string): Promise<Source> {
  if (!usesRealApi) return mock.reindexSource(id)
  return sendJson<Source>('POST', `/api/sources/${encodeURIComponent(id)}/reindex`)
}

export function deleteSource(id: string): Promise<void> {
  if (!usesRealApi) return mock.deleteSource(id)
  return sendJson<void>('DELETE', `/api/sources/${encodeURIComponent(id)}`)
}
