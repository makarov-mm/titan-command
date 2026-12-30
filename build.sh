#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
config=${1:-Release}
case "$config" in
    Release|Debug|RelWithDebInfo|MinSizeRel|Demo) ;;
    *) echo "Usage: ./build.sh [Release|Debug|RelWithDebInfo|MinSizeRel|Demo] [test|gpu-test]" >&2; exit 2 ;;
esac
gpu=OFF
case "${2:-}" in
    ""|test) ;;
    gpu-test)
        if [[ "$config" == Demo ]]; then
            echo "Use ./build.sh Demo test for the offline playtest." >&2
            exit 2
        fi
        gpu=ON ;;
    *) echo "Expected test or gpu-test" >&2; exit 2 ;;
esac
tree="build/macOS/$config"
edition=OFF
if [[ "$config" == Demo ]]; then
    config=Release
    edition=ON
fi
cmake -S . -B "$tree" -G Ninja -DCMAKE_BUILD_TYPE="$config" -DBUILD_TESTING=ON -DTC_GPU_TESTS="$gpu" -DTC_DEMO_EDITION="$edition"
cmake --build "$tree" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-8}"
if [[ -n ${2:-} ]]; then
    ctest --test-dir "$tree" --output-on-failure
fi
