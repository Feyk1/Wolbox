#!/usr/bin/env bash
# Project-specific gate. Called by scripts/check.sh.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT}"

FAIL=0

section() { printf '\n== %s ==\n' "$1"; }
pass() { printf 'PASS  %s\n' "$1"; }
fail() { printf 'FAIL  %s\n' "$1"; FAIL=$((FAIL + 1)); }
skip() { printf 'SKIP  %s\n' "$1"; }

section "Host tests"
if [ -x scripts/test-host.sh ]; then
    if scripts/test-host.sh; then pass "host tests"; else fail "host tests"; fi
else
    skip "scripts/test-host.sh not executable"
fi

section "Python tools syntax"
if command -v python3 >/dev/null 2>&1; then
    if python3 -m compileall -q tools; then pass "compileall tools"; else fail "compileall tools"; fi
else
    skip "python3 not installed"
fi

section "Tool scripts"
if [ -x scripts/test-tools.sh ]; then
    if scripts/test-tools.sh; then pass "tool scripts"; else fail "tool scripts"; fi
else
    skip "scripts/test-tools.sh not executable"
fi

section "Documentation links"
if command -v python3 >/dev/null 2>&1 && [ -f scripts/check_links.py ]; then
    if python3 scripts/check_links.py README.md CONTRIBUTING.md CHANGELOG.md docs; then
        pass "internal links"
    else
        fail "internal links"
    fi
else
    skip "link checker not available"
fi

section "Worker"
if [ -d worker/node_modules ]; then
    if (cd worker && npm test && npm run typecheck); then pass "worker tests"; else fail "worker tests"; fi
else
    skip "worker dependencies not installed"
fi

section "UI"
if [ -d ui/node_modules ]; then
    if (cd ui && npm test && npm run check && npm run build); then pass "ui tests"; else fail "ui tests"; fi
else
    skip "ui dependencies not installed"
fi

section "Documentation build"
if [ -x scripts/docs.sh ]; then
    if scripts/docs.sh build; then pass "docs build"; else fail "docs build"; fi
else
    skip "scripts/docs.sh not executable"
fi

section "Firmware build"
if command -v idf.py >/dev/null 2>&1 || command -v docker >/dev/null 2>&1; then
    skip "firmware build is opt-in (run scripts/build-firmware.sh)"
else
    skip "ESP-IDF/Docker not available"
fi

printf '\n== Project summary ==\n'
printf 'Failures: %d\n' "${FAIL}"
if [ "${FAIL}" -gt 0 ]; then
    exit 1
fi
exit 0
