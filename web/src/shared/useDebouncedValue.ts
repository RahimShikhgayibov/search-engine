/**
 * Debounce: wait until the value stops changing for `delayMs`, then use it.
 *
 * Typing "fuzzy" fires 5 changes (f, fu, fuz, fuzz, fuzzy). Without debounce
 * that is 5 API calls; with a 300 ms debounce it is 1, sent 300 ms after the
 * last key press.
 *
 * Returns the debounced value and a `flush` function that skips the wait
 * (used when the user presses Enter: they clearly want results now).
 * `flush(next)` applies a specific value at once, e.g. a picked suggestion.
 */
import { useCallback, useEffect, useState } from 'react'

export function useDebouncedValue<T>(value: T, delayMs: number): readonly [T, (next?: T) => void] {
  const [debounced, setDebounced] = useState(value)

  useEffect(() => {
    const timer = setTimeout(() => setDebounced(value), delayMs)
    // Cleanup runs before the next effect: every new key press cancels the
    // previous timer, so only the last one survives.
    return () => clearTimeout(timer)
  }, [value, delayMs])

  const flush = useCallback(
    (...args: [next?: T]) => setDebounced(args.length > 0 ? (args[0] as T) : value),
    [value],
  )

  return [debounced, flush] as const
}
