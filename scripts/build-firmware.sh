#!/usr/bin/env bash
# Build firmware for one target and flash size (Docker ESP-IDF by default).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TARGET=""
FLASH=""
WITH_UI=1

usage() {
    cat <<'EOF'
Usage: ./scripts/build-firmware.sh --target <esp32|esp32s3|esp32c3|esp32c6> --flash <4|8> [--no-ui]
EOF
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --target) TARGET="${2:-}"; shift 2 ;;
        --flash) FLASH="${2:-}"; shift 2 ;;
        --no-ui) WITH_UI=0; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown argument: $1" >&2; usage; exit 2 ;;
    esac
done

case "${TARGET}" in
    esp32|esp32s3|esp32c3|esp32c6) ;;
    *) echo "Invalid or missing --target" >&2; usage; exit 2 ;;
esac

case "${FLASH}" in
    4|8) ;;
    *) echo "Invalid or missing --flash (4 or 8)" >&2; usage; exit 2 ;;
esac

BUILD_DIR="build/${TARGET}-${FLASH}mb"
DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.${FLASH}mb"
IMAGE="${WOLBOX_IDF_IMAGE:-espressif/idf:v5.4.1}"
MERGED="wolbox-${TARGET}-${FLASH}mb.bin"

if [ "${WITH_UI}" -eq 1 ]; then
    "${ROOT}/scripts/build-ui.sh"
else
    echo "Skipping UI build (--no-ui); using existing firmware/data"
fi

if command -v idf.py >/dev/null 2>&1; then
    run_idf() {
        (cd "${ROOT}/firmware" && idf.py "$@")
    }
elif command -v docker >/dev/null 2>&1; then
    run_idf() {
        docker run --rm \
            --user "$(id -u):$(id -g)" \
            -e HOME=/tmp \
            -v "${ROOT}:/project" \
            -w /project/firmware \
            "${IMAGE}" \
            idf.py "$@"
    }
else
    echo "ESP-IDF not found. Install idf.py or Docker." >&2
    echo "Expected image: ${IMAGE}" >&2
    exit 2
fi

run_idf -B "${BUILD_DIR}" -D "SDKCONFIG_DEFAULTS=${DEFAULTS}" \
    set-target "${TARGET}" build
# merge-bin runs inside the build directory; keep the output name relative.
run_idf -B "${BUILD_DIR}" merge-bin -o "${MERGED}"

echo
echo "Build dir: ${ROOT}/firmware/${BUILD_DIR}"
echo "Merged image: ${ROOT}/firmware/${BUILD_DIR}/${MERGED}"
