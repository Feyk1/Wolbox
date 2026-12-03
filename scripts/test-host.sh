#!/usr/bin/env bash
# Host unit tests for the pure C core. No ESP-IDF, no board.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT}/build/host"

cmake -S "${ROOT}/firmware/test/host" -B "${BUILD_DIR}" \
    -DCMAKE_BUILD_TYPE=Debug
cmake --build "${BUILD_DIR}" --parallel
ctest --test-dir "${BUILD_DIR}" --output-on-failure
