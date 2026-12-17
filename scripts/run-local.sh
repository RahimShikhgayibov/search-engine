#!/usr/bin/env bash
# Builds the C++ backend and the web app, then runs the whole product as one
# program: http://127.0.0.1:${PORT:-5000}  (data kept in ./data)
#
# Needs: the apt packages from README.md, Node.js 22+, npm.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
port="${PORT:-5000}"
data="${DATA:-$root/data}"

echo "==> Building the backend (Release)"
cmake -S "$root/backend" -B "$root/backend/build/release" -DCMAKE_BUILD_TYPE=Release -DSEARCH_BUILD_TESTS=OFF
cmake --build "$root/backend/build/release" -j

echo "==> Building the web app for the real API"
(cd "$root/web" && npm ci && VITE_API_BASE_URL=/ npm run build)

echo "==> Starting: http://127.0.0.1:$port"
# Extra arguments go to the server, e.g. --poll-interval 1 or --watch-mode poll.
exec "$root/backend/build/release/search-server" --port "$port" --data "$data" --web "$root/web/dist" "$@"
