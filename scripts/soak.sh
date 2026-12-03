#!/usr/bin/env bash
# Detached soak sampler. Usage: scripts/soak.sh start|stop|status|tail
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PID_FILE="${WOLBOX_SOAK_PID:-/tmp/opencode/wolbox-soak.pid}"
LOG="${WOLBOX_SOAK_LOG:-$HOME/.wolbox/soak.csv}"
BOARD="${WOLBOX_BOARD:-http://wolbox.local}"
KEY_FILE="${WOLBOX_API_KEY_FILE:-$HOME/.wolbox/api_key}"

running() {
    [ -f "${PID_FILE}" ] && kill -0 "$(cat "${PID_FILE}")" 2>/dev/null
}

case "${1:-}" in
    start)
        if running; then
            echo "soak already running: pid=$(cat "${PID_FILE}") log=${LOG}"
            exit 0
        fi
        mkdir -p "$(dirname "${LOG}")"
        nohup python3 "${ROOT}/tools/soak.py" \
            --board "${BOARD}" --key-file "${KEY_FILE}" --log "${LOG}" \
            >>"${LOG%.csv}.out" 2>&1 &
        echo $! >"${PID_FILE}"
        echo "soak started: pid=$(cat "${PID_FILE}") log=${LOG}"
        ;;
    stop)
        if running; then
            kill "$(cat "${PID_FILE}")"
            rm -f "${PID_FILE}"
            echo "soak stopped"
        else
            echo "soak is not running"
        fi
        ;;
    status)
        if running; then
            echo "soak running: pid=$(cat "${PID_FILE}") log=${LOG}"
        else
            echo "soak is not running"
        fi
        ;;
    tail)
        tail -n "${2:-20}" "${LOG}"
        ;;
    *)
        echo "Usage: $0 start|stop|status|tail [lines]" >&2
        exit 2
        ;;
esac
