#!/usr/bin/env bash
# Tests an isolated build with ASan and LeakSanitizer; never reads real app data.
set -euo pipefail
cd "$(dirname "$0")/.."
build="${1:-build/asan}"
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Debug -DCURRENCY_ENABLE_ASAN=ON
cmake --build "$build" --parallel "${BUILD_JOBS:-2}"
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1:abort_on_error=1 ctest --test-dir "$build" --output-on-failure
