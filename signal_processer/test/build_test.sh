#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/build"

ARMPL_DIR="${ARMPL_DIR:-/opt/arm/arm-performance-libraries}"

cmake -S "${SCRIPT_DIR}" \
      -B "${BUILD_DIR}" \
      -DARMPL_DIR="${ARMPL_DIR}" \
      -DUSE_OPENMP=ON \
      -DARMPL_MULTITHREADED=OFF \
      -DCMAKE_BUILD_TYPE=Debug

cmake --build "${BUILD_DIR}" -j"$(nproc)" -v

echo
echo "Running unit tests..."
"${BUILD_DIR}/test_radar_dsp"
