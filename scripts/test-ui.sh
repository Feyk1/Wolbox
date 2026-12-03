#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

if [ ! -d "${ROOT}/ui/node_modules" ]; then
    echo "SKIP ui: run 'cd ui && npm ci' first."
    exit 0
fi

cd "${ROOT}/ui"
npm test
npm run check
