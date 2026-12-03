#!/usr/bin/env bash
# Behavior tests for tools that do not need a board, network or Cloudflare.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "${TMP}"' EXIT

FAIL=0
OUT="${TMP}/output"

pass() { printf 'PASS  %s\n' "$1"; }
fail() { printf 'FAIL  %s\n' "$1"; FAIL=$((FAIL + 1)); }

expect_status() {
    local expected="$1"
    local label="$2"
    shift 2
    local status=0
    set +e
    "$@" </dev/null >"${OUT}" 2>&1
    status=$?
    set -e
    if [ "${status}" -ne "${expected}" ]; then
        printf 'FAIL  %s (exit %s, expected %s)\n' "${label}" "${status}" "${expected}"
        sed -n '1,5p' "${OUT}"
        FAIL=$((FAIL + 1))
        return 1
    fi
    pass "${label}"
    return 0
}

expect_text() {
    local needle="$1"
    local label="$2"
    if grep -qF -- "${needle}" "${OUT}"; then
        pass "${label}"
    else
        printf 'FAIL  %s (missing: %s)\n' "${label}" "${needle}"
        sed -n '1,5p' "${OUT}"
        FAIL=$((FAIL + 1))
    fi
}

cd "${ROOT}" || exit 2

if bash -n scripts/deploy-worker.sh; then
    pass "deploy-worker.sh syntax"
else
    fail "deploy-worker.sh syntax"
fi

if python3 -m py_compile tools/telegram_setup.py tools/provision_wifi.py tools/soak.py tools/wol_probe.py; then
    pass "tools Python syntax"
else
    fail "tools Python syntax"
fi

if expect_status 2 "deploy: missing API key exits 2" \
    env CLOUDFLARE_API_TOKEN=test RELAY_PASSWORD=123456789012 \
    WOLBOX_API_KEY= WOLBOX_API_KEY_FILE=/nonexistent \
    ./scripts/deploy-worker.sh; then
    expect_text "Board API key not found" "deploy: missing API key message"
fi

if expect_status 2 "deploy: missing relay password exits 2" \
    env CLOUDFLARE_API_TOKEN=test WOLBOX_API_KEY=test \
    WOLBOX_API_KEY_FILE=/nonexistent ./scripts/deploy-worker.sh; then
    expect_text "RELAY_PASSWORD is required" "deploy: missing relay message"
fi

if expect_status 2 "telegram: missing API key exits 2" \
    env TELEGRAM_BOT_TOKEN=123:abc WOLBOX_API_KEY= \
    WOLBOX_API_KEY_FILE=/nonexistent python3 tools/telegram_setup.py; then
    expect_text "Board API key not found" "telegram: missing API key message"
fi

if expect_status 0 "wol probe: dry-run exits 0" \
    python3 tools/wol_probe.py --mac 00:11:22:33:44:55 --dry-run; then
    expect_text "packet: 102 bytes" "wol probe: packet size"
fi

if expect_status 0 "wol probe: target alias exits 0" \
    python3 tools/wol_probe.py --mac 00:11:22:33:44:55 \
    --target 192.0.2.10 --dry-run; then
    expect_text "target: 192.0.2.10:9" "wol probe: target alias"
fi

if expect_status 2 "wol probe: invalid MAC exits 2" \
    python3 tools/wol_probe.py --mac nope --dry-run; then
    expect_text "invalid MAC" "wol probe: invalid MAC message"
fi

if expect_status 2 "wol probe: wait needs ping host" \
    python3 tools/wol_probe.py --mac 00:11:22:33:44:55 --wait 1 --dry-run; then
    expect_text "--wait requires --ping-host" "wol probe: wait message"
fi

printf '\nFailures: %d\n' "${FAIL}"
if [ "${FAIL}" -gt 0 ]; then
    exit 1
fi
