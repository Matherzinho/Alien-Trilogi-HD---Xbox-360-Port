#!/bin/sh
# PC (little-endian) reference: the logic checks and the headless simulation the 360 build is compared with.
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
cd "$ROOT/decompilation/cpp"
OUT=${1:-/tmp/at-host}
mkdir -p "$OUT/obj"
LIB=$(sed -n 's/^add_library(trilogy_recovered STATIC \(.*\))\r\{0,1\}$/\1/p' CMakeLists.txt)
HOST="ExplorerPs1Memory.cpp ExplorerAssets.cpp ExplorerEnemies.cpp"
printf '%s\n' $LIB $HOST tests.cpp ../../platform/xbox360/sim/sim.cpp |
  xargs -P8 -I{} sh -c 'g++ -std=c++20 -O2 -fwrapv -ffp-contract=off -I. -c "{}" -o "'"$OUT"'/obj/$(basename "{}" .cpp).o"'
cd "$OUT/obj"
LIBOBJ=$(for f in $LIB; do echo "${f%.cpp}.o"; done)
g++ $LIBOBJ tests.o -o ../recovered_checks
g++ $LIBOBJ ExplorerPs1Memory.o ExplorerAssets.o ExplorerEnemies.o sim.o -o ../sim
../recovered_checks
