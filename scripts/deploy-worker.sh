#!/usr/bin/env bash
# Deploys the Worker, sets its secrets and points the board at it.
#
# Required:
#   Cloudflare authentication: either CLOUDFLARE_API_TOKEN (Workers
#   Scripts:Edit, Durable Objects:Edit) or an existing `npx wrangler login`.
#   RELAY_PASSWORD        password for the remote UI (chosen by the user)
# Optional:
#   CLOUDFLARE_ACCOUNT_ID account id when the token can see several accounts
#   WOLBOX_BOARD          default http://wolbox.local
#   WOLBOX_API_KEY        board API key (not written to disk)
#   WOLBOX_API_KEY_FILE   default ~/.wolbox/api_key
#
# Missing secrets are prompted with hidden input. Prompted values are kept in
# memory and are not saved.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORKER="${ROOT}/worker"
BOARD="${WOLBOX_BOARD:-http://wolbox.local}"
KEY_FILE="${WOLBOX_API_KEY_FILE:-$HOME/.wolbox/api_key}"
WORKER_NAME="wolbox-relay"

if [ -z "${CLOUDFLARE_API_TOKEN:-}" ]; then
    echo "CLOUDFLARE_API_TOKEN not set; using the existing wrangler login." >&2
fi
if [ -z "${RELAY_PASSWORD:-}" ]; then
    if [ ! -t 0 ]; then
        echo "RELAY_PASSWORD is required when stdin is not interactive." >&2
        echo "Set RELAY_PASSWORD in the environment for automation." >&2
        exit 2
    fi
    printf 'Relay password (min 12 chars, input hidden): ' >&2
    read -r -s RELAY_PASSWORD
    printf '\n' >&2
    printf 'Repeat relay password: ' >&2
    read -r -s RELAY_PASSWORD_CONFIRM
    printf '\n' >&2
    if [ "${RELAY_PASSWORD}" != "${RELAY_PASSWORD_CONFIRM}" ]; then
        echo "Relay passwords do not match" >&2
        exit 2
    fi
    unset RELAY_PASSWORD_CONFIRM
    echo "Relay password: prompt (not saved)" >&2
else
    echo "Relay password: environment" >&2
fi
if [ "${#RELAY_PASSWORD}" -lt 12 ]; then
    echo "RELAY_PASSWORD must have at least 12 characters" >&2
    exit 2
fi

BOARD_API_KEY="${WOLBOX_API_KEY:-}"
KEY_SOURCE="WOLBOX_API_KEY environment variable"
if [ -z "${BOARD_API_KEY}" ] && [ -f "${KEY_FILE}" ]; then
    BOARD_API_KEY="$(tr -d '\r\n' < "${KEY_FILE}")"
    KEY_SOURCE="file ${KEY_FILE}"
    MODE="$(stat -c '%a' "${KEY_FILE}" 2>/dev/null || true)"
    if [ -n "${MODE}" ] && [ "${MODE}" != "600" ]; then
        echo "warning: ${KEY_FILE} has mode ${MODE}; use 0600" >&2
    fi
fi
if [ -z "${BOARD_API_KEY}" ]; then
    if [ ! -t 0 ]; then
        echo "Board API key not found." >&2
        echo "Set WOLBOX_API_KEY or WOLBOX_API_KEY_FILE, or run interactively." >&2
        exit 2
    fi
    printf 'Board API key (input hidden, not saved): ' >&2
    read -r -s BOARD_API_KEY
    printf '\n' >&2
    KEY_SOURCE="prompt (not saved)"
fi
if [ -z "${BOARD_API_KEY}" ]; then
    echo "Board API key is empty" >&2
    exit 2
fi
echo "Board API key: ${KEY_SOURCE}" >&2

cd "${WORKER}"
if [ ! -d node_modules ]; then
    npm ci
fi
if [ ! -d public/assets ]; then
    echo "worker/public is empty; run scripts/build-worker-ui.sh first" >&2
    exit 2
fi

if [ -n "${CLOUDFLARE_API_TOKEN:-}" ]; then
    export CLOUDFLARE_API_TOKEN
fi
if [ -z "${CLOUDFLARE_ACCOUNT_ID:-}" ]; then
    WHOAMI="$(./node_modules/.bin/wrangler whoami 2>&1 || true)"
    CLOUDFLARE_ACCOUNT_ID="$(printf '%s\n' "${WHOAMI}" | grep -oE '[0-9a-f]{32}' | head -1 || true)"
fi
if [ -z "${CLOUDFLARE_ACCOUNT_ID:-}" ]; then
    echo "Could not determine CLOUDFLARE_ACCOUNT_ID." >&2
    echo "Run npx wrangler login, set CLOUDFLARE_API_TOKEN, or pass the account id." >&2
    exit 2
fi
export CLOUDFLARE_ACCOUNT_ID

DEVICE_ID="$(WOLBOX_BOARD_API_KEY="${BOARD_API_KEY}" python3 - "${BOARD}" <<'PY'
import json, os, sys, urllib.request
board = sys.argv[1]
key = os.environ["WOLBOX_BOARD_API_KEY"]
request = urllib.request.Request(board.rstrip("/") + "/api/v1/status")
request.add_header("Authorization", "Bearer " + key)
with urllib.request.urlopen(request, timeout=10) as response:
    print(json.loads(response.read())["device_id"])
PY
)"
DEVICE_TOKEN="$(python3 -c 'import secrets; print(secrets.token_hex(32))')"
SESSION_SECRET="$(python3 -c 'import secrets; print(secrets.token_hex(32))')"

echo "Deploying ${WORKER_NAME} to account ${CLOUDFLARE_ACCOUNT_ID}..."
DEPLOY_LOG="$(mktemp)"
trap 'rm -f "${DEPLOY_LOG}"' EXIT
if ! ./node_modules/.bin/wrangler deploy >"${DEPLOY_LOG}" 2>&1; then
    cat "${DEPLOY_LOG}" >&2
    exit 1
fi
URL="$(grep -oE 'https://[A-Za-z0-9._-]+\.workers\.dev' "${DEPLOY_LOG}" | head -1 || true)"
if [ -z "${URL}" ]; then
    echo "Could not find the deployed workers.dev URL:" >&2
    cat "${DEPLOY_LOG}" >&2
    exit 1
fi

for name in DEVICE_TOKEN DEVICE_ID RELAY_PASSWORD SESSION_SECRET; do
    case "${name}" in
        DEVICE_TOKEN) value="${DEVICE_TOKEN}" ;;
        DEVICE_ID) value="${DEVICE_ID}" ;;
        RELAY_PASSWORD) value="${RELAY_PASSWORD}" ;;
        SESSION_SECRET) value="${SESSION_SECRET}" ;;
    esac
    printf '%s' "${value}" | ./node_modules/.bin/wrangler secret put "${name}" --name "${WORKER_NAME}" >/dev/null
done

WS_URL="${URL/https:/wss:}"
WOLBOX_BOARD_API_KEY="${BOARD_API_KEY}" python3 - "${BOARD}" "${WS_URL}" "${DEVICE_TOKEN}" <<'PY'
import json, os, sys, urllib.request
board, url, token = sys.argv[1:4]
key = os.environ["WOLBOX_BOARD_API_KEY"]
body = json.dumps({"url": url, "token": token}).encode()
request = urllib.request.Request(board.rstrip("/") + "/api/v1/secrets/worker",
                                 data=body, method="POST")
request.add_header("Authorization", "Bearer " + key)
request.add_header("Content-Type", "application/json")
with urllib.request.urlopen(request, timeout=20) as response:
    print(response.read().decode())
PY

echo "Worker URL: ${URL}"
echo "Board: ${BOARD} (Worker config saved and enabled)"
echo "Open ${URL} and use the relay password you provided."
