#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")" && pwd)"
game="$root/build/macOS/Release/bin/TitanCommand"
if [[ ! -x "$game" ]]; then
    "$root/build.sh" Release
fi
exec "$game" "$@"
