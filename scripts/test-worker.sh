#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

if [ ! -d "${ROOT}/worker/node_modules" ]; then
    echo "SKIP worker: run 'cd worker && npm ci' first."
    exit 0
fi

cd "${ROOT}/worker"
npm test
npm run typecheck
