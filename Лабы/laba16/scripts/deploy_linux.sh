#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
build="${1:-build/release}"
dist="${2:-dist/linux}"
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" --parallel
cmake --install "$build" --prefix "$(realpath -m "$dist")"
echo "Run: $dist/bin/DeployDemo"
