#!/usr/bin/env bash
# Detached serial logger. No foreground job and no accidental stop button.
# Usage: ./scripts/serial-log.sh {start|stop|tail}
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
LOG="${WOLBOX_SERIAL_LOG:-/tmp/opencode/wolbox-serial.log}"
PIDFILE="${WOLBOX_SERIAL_PID:-/tmp/opencode/wolbox-serial.pid}"
PYTHON="${WOLBOX_SERIAL_PYTHON:-${HOME}/.venvs/wolbox/bin/python}"
PORT="${WOLBOX_PORT:-/dev/ttyUSB0}"

usage() {
    echo "Usage: $0 {start|stop|tail [lines]}"
}

case "${1:-start}" in
start)
    if [ -f "${PIDFILE}" ]; then
        pid="$(cat "${PIDFILE}")"
        if kill -0 "${pid}" 2>/dev/null; then
            echo "Serial logger already running: pid=${pid} log=${LOG}"
            exit 0
        fi
        rm -f "${PIDFILE}"
    fi
    if [ ! -x "${PYTHON}" ]; then
        echo "Python venv not found: ${PYTHON}" >&2
        exit 2
    fi
    mkdir -p "$(dirname "${LOG}")"
    nohup "${PYTHON}" - >"${LOG}" 2>&1 <<'PY' &
import os
import serial
import time

port = os.environ.get("WOLBOX_PORT", "/dev/ttyUSB0")
ser = serial.Serial(port, 115200, timeout=0.5)
ser.setDTR(False)
ser.setRTS(False)
while True:
    data = ser.read(4096)
    if data:
        print(data.decode("utf-8", errors="replace"), end="", flush=True)
PY
    pid=$!
    echo "${pid}" >"${PIDFILE}"
    echo "Serial logger started: pid=${pid} port=${PORT} log=${LOG}"
    ;;
stop)
    if [ ! -f "${PIDFILE}" ]; then
        echo "Serial logger is not running"
        exit 0
    fi
    pid="$(cat "${PIDFILE}")"
    kill "${pid}" 2>/dev/null || true
    rm -f "${PIDFILE}"
    echo "Serial logger stopped: pid=${pid}"
    ;;
tail)
    tail -n "${2:-50}" "${LOG}"
    ;;
*)
    usage
    exit 2
    ;;
esac
