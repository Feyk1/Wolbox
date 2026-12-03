#!/usr/bin/env bash
# Builds the shared UI and copies it to the Worker with relay mode enabled.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
UI="${ROOT}/ui"
PUBLIC="${ROOT}/worker/public"

if ! command -v npm >/dev/null 2>&1; then
    echo "npm not found; install Node.js >= 22 to build the UI." >&2
    exit 2
fi

cd "${UI}"
if [ ! -d node_modules ]; then
    npm ci
fi
npm run build

mkdir -p "${PUBLIC}"
find "${PUBLIC}" -mindepth 1 -maxdepth 1 ! -name ".gitkeep" -exec rm -rf {} +
cp -a "${UI}/dist/." "${PUBLIC}/"

python3 - "${PUBLIC}/index.html" <<'PY'
from pathlib import Path
import sys

path = Path(sys.argv[1])
text = path.read_text(encoding="utf-8")
flag = "<script>window.__WOLBOX_RELAY__=true;</script>"
if flag not in text:
    text = text.replace("</head>", f"  {flag}\n  </head>", 1)
path.write_text(text, encoding="utf-8")
PY
echo "UI copied to worker/public (relay mode)"
