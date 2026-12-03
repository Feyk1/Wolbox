#!/usr/bin/env bash
# Contract smoke test against a live board. Requires WOLBOX_API_KEY or
# WOLBOX_API_KEY_FILE. It does not write configuration or wake machines.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT}"

python3 -m unittest discover -s tests/contract -v
