/**
 * Waits `ms` milliseconds, like a slow network would.
 *
 * If `signal` is aborted while waiting, the promise rejects straight away,
 * exactly like a real `fetch` does when its request is cancelled.
 */
export function mockDelay(ms: number, signal?: AbortSignal): Promise<void> {
  return new Promise((resolve, reject) => {
    if (signal?.aborted) {
      reject(signal.reason)
      return
    }
    const timer = setTimeout(resolve, ms)
    signal?.addEventListener(
      'abort',
      () => {
        clearTimeout(timer)
        reject(signal.reason)
      },
      { once: true },
    )
  })
}
