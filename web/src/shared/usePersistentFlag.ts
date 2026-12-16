/**
 * A true/false setting remembered in this browser (localStorage).
 *
 * localStorage can be missing or throw (private windows, blocked storage),
 * so every access is wrapped: if it fails, the flag still works for this
 * visit, it is just not remembered.
 */
import { useState } from 'react'

function read(key: string, fallback: boolean): boolean {
  try {
    const stored = window.localStorage.getItem(key)
    return stored === null ? fallback : stored === 'true'
  } catch {
    return fallback
  }
}

export function usePersistentFlag(key: string, fallback = false): readonly [boolean, (value: boolean) => void] {
  const [value, setValue] = useState(() => read(key, fallback))

  function update(next: boolean) {
    setValue(next)
    try {
      window.localStorage.setItem(key, String(next))
    } catch {
      // Not remembered, but still on for this visit.
    }
  }

  return [value, update] as const
}
