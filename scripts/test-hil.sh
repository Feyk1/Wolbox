#!/usr/bin/env bash
# HIL smoke test against a live board. Requires WOLBOX_API_KEY or
# WOLBOX_API_KEY_FILE. Flashing, reset, LED and real wake remain manual.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT}"

python3 -m unittest discover -s tests/hil -v
