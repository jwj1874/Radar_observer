#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<EOF
Usage:
  $0 [build_type] [backend...]

build_type:
  Release (default)
  Debug

backend:
  armpl
  fftw
  ne10

Examples:
  $0
  $0 Debug
  $0 Release fftw
  $0 Debug armpl ne10
  $0 Debug fftw ne10
EOF
}

BUILD_TYPE="Release"
BACKENDS=()

if [[ $# -gt 0 ]]; then
    case "$1" in
        release|debug|looptime)
            BUILD_TYPE="$1"
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
    esac
fi

if [[ $# -eq 0 ]]; then
    BACKENDS=(armpl ne10)
else
    BACKENDS=("$@")
fi

BUILD_ARMPL=OFF
BUILD_FFTW=OFF
BUILD_NE10=OFF

for backend in "${BACKENDS[@]}"; do
    case "$backend" in
        armpl) BUILD_ARMPL=ON ;;
        fftw) BUILD_FFTW=ON ;;
        ne10) BUILD_NE10=ON ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "Error: invalid backend '${backend}'"
            usage
            exit 1
            ;;
    esac
done

if [[ "${BUILD_ARMPL}" == "ON" && "${BUILD_FFTW}" == "ON" ]]; then
    echo "Error: armpl and fftw cannot be linked into one executable together."
    echo "Use armpl ne10 or fftw ne10."
    exit 1
fi

PROJECT_ROOT="$(pwd)"
BUILD_DIR="${PROJECT_ROOT}/build/${BUILD_TYPE}"
ARMPL_DIR="${ARMPL_DIR:-/opt/arm/arm-performance-libraries}"
NE10_DIR="${NE10_DIR:-/home/sigprocess/git/Ne10}"

cmake -S "${PROJECT_ROOT}" \
      -B "${BUILD_DIR}" \
      -DBUILD_ARMPL="${BUILD_ARMPL}" \
      -DBUILD_FFTW="${BUILD_FFTW}" \
      -DBUILD_NE10="${BUILD_NE10}" \
      -DARMPL_DIR="${ARMPL_DIR}" \
      -DNE10_DIR="${NE10_DIR}" \
      -DUSE_OPENMP=ON \
      -DARMPL_MULTITHREADED=OFF \
      -DCMAKE_BUILD_TYPE="${BUILD_TYPE}"

cmake --build "${BUILD_DIR}" --target radar_dsp -j"$(nproc)" -v

echo
echo "Build complete"
echo "Build type : ${BUILD_TYPE}"
echo "Backends   : ${BACKENDS[*]}"
echo "Build dir  : ${BUILD_DIR}"
echo "Binary     : ${BUILD_DIR}/radar_dsp"
