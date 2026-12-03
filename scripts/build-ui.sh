#!/usr/bin/env bash
# Builds the Svelte UI and copies the static bundle into firmware/data.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
UI="${ROOT}/ui"
DATA="${ROOT}/firmware/data"

if ! command -v npm >/dev/null 2>&1; then
    echo "npm not found; install Node.js >= 22 to build the UI." >&2
    exit 2
fi

cd "${UI}"
if [ ! -d node_modules ]; then
    npm ci
fi
npm run build

mkdir -p "${DATA}"
find "${DATA}" -mindepth 1 -maxdepth 1 ! -name ".gitkeep" -exec rm -rf {} +
cp -a "${UI}/dist/." "${DATA}/"
echo "UI copied to firmware/data"
