#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")" && pwd)"
tree="$root/build/macOS/Release"
game="$tree/bin/TitanCommand"
# Let Ninja pick up changes to shared game code, assets and shader includes.
if [[ -f "$tree/build.ninja" ]]; then
    cmake --build "$tree" --target TitanCommand --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-8}"
elif [[ ! -x "$game" ]]; then
    "$root/build.sh" Release
fi
exec "$game" "$@"
