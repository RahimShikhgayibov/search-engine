/** The server's settings; they don't change while it runs, so fetch once. */
import { useQuery } from '@tanstack/react-query'
import { getConfig } from '../../api/config'

export function useConfig() {
  return useQuery({ queryKey: ['config'], queryFn: ({ signal }) => getConfig(signal), staleTime: Infinity })
}
