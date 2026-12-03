#!/usr/bin/env bash
# Local documentation server. Usage: scripts/docs.sh start|stop|status|tail|build
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PID_FILE="${WOLBOX_DOCS_PID:-/tmp/opencode/wolbox-docs.pid}"
LOG="${WOLBOX_DOCS_LOG:-/tmp/opencode/wolbox-docs.log}"
ADDR="${WOLBOX_DOCS_ADDR:-0.0.0.0:8000}"
if [ -n "${MKDOCS_BIN:-}" ]; then
    MKDOCS="${MKDOCS_BIN}"
elif command -v mkdocs >/dev/null 2>&1; then
    MKDOCS="mkdocs"
elif [ -x "${ROOT}/.venv/bin/mkdocs" ]; then
    MKDOCS="${ROOT}/.venv/bin/mkdocs"
elif [ -x "${HOME}/.venvs/wolbox/bin/mkdocs" ]; then
    MKDOCS="${HOME}/.venvs/wolbox/bin/mkdocs"
else
    echo "mkdocs not found. Install: python3 -m pip install -r requirements-docs.txt" >&2
    exit 2
fi

export NO_MKDOCS_2_WARNING=1

running() {
    [ -f "${PID_FILE}" ] && kill -0 "$(cat "${PID_FILE}")" 2>/dev/null
}

case "${1:-}" in
    start)
        if running; then
            echo "docs already running: pid=$(cat "${PID_FILE}") log=${LOG}"
            exit 0
        fi
        mkdir -p "$(dirname "${LOG}")"
        cd "${ROOT}"
        nohup "${MKDOCS}" serve -a "${ADDR}" >"${LOG}" 2>&1 &
        echo $! >"${PID_FILE}"
        echo "docs started: pid=$(cat "${PID_FILE}") http://${ADDR}"
        ;;
    stop)
        if running; then
            kill "$(cat "${PID_FILE}")"
            rm -f "${PID_FILE}"
            echo "docs stopped"
        else
            echo "docs is not running"
        fi
        ;;
    status)
        if running; then
            echo "docs running: pid=$(cat "${PID_FILE}") http://${ADDR} log=${LOG}"
        else
            echo "docs is not running"
        fi
        ;;
    tail)
        tail -n "${2:-30}" "${LOG}"
        ;;
    build)
        cd "${ROOT}"
        "${MKDOCS}" build --strict
        ;;
    *)
        echo "Usage: $0 start|stop|status|tail [lines]|build" >&2
        exit 2
        ;;
esac
