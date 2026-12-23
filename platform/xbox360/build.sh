#!/bin/bash
# Builds the 360 targets in WSL Debian. Usage: platform/xbox360/build.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="${WORK:-$HOME/alientrilogy-work}"
XSDK="${XSDK:-$HOME/xsdk}"
mkdir -p "$WORK" "$HERE/out"
cmake -S "$HERE" -B "$WORK/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$XSDK/cmake/xsdk.cmake" -DCMAKE_BUILD_TYPE=Release -DALIEN_PGO="${PGO:-}" \
	>"$WORK/configure.log" 2>&1 || { tail -30 "$WORK/configure.log"; exit 1; }
cmake --build "$WORK/build" -j "$(nproc)" >"$WORK/build.log" 2>&1 || { grep -E -B2 -A6 'error|undefined' "$WORK/build.log" | head -60; exit 1; }
cp "$WORK/build/at_sim.xex" "$WORK/build/alien.xex" "$HERE/out/"
ls -l "$HERE/out"/*.xex
