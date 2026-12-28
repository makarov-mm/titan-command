#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
config=${1:-Release}
case "$config" in
    Release|Debug|RelWithDebInfo|MinSizeRel) ;;
    *) echo "Usage: ./build.sh [Release|Debug|RelWithDebInfo|MinSizeRel] [test|gpu-test]" >&2; exit 2 ;;
esac
gpu=OFF
case "${2:-}" in
    ""|test) ;;
    gpu-test) gpu=ON ;;
    *) echo "Expected test or gpu-test" >&2; exit 2 ;;
esac
tree="build/macOS/$config"
cmake -S . -B "$tree" -G Ninja -DCMAKE_BUILD_TYPE="$config" -DBUILD_TESTING=ON -DTC_GPU_TESTS="$gpu"
cmake --build "$tree" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-8}"
if [[ -n ${2:-} ]]; then
    ctest --test-dir "$tree" --output-on-failure
fi
