#!/bin/sh
# Headless Linux build of the whole game (software renderer), used to test without a console.
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
OUT=${OUT:-/tmp/at-game}
mkdir -p "$OUT/obj"
cd "$ROOT/decompilation/cpp"
LIB=$(sed -n 's/^add_library(trilogy_recovered STATIC \(.*\))\r\{0,1\}$/\1/p' CMakeLists.txt)
HOST="LevelExplorer.cpp ExplorerPs1Memory.cpp ExplorerCoop.cpp ExplorerController.cpp ExplorerEnemies.cpp ExplorerAssets.cpp ExplorerAudio.cpp ExplorerHud.cpp ExplorerLogic.cpp ExplorerLighting.cpp ExplorerPickups.cpp ExplorerObjects.cpp ExplorerMission.cpp ExplorerMenu.cpp ExplorerPresentation.cpp"
COMPAT="../../platform/compat/gdi.cpp ../../platform/compat/win.cpp ../../platform/compat/plat_linux.cpp ../../platform/compat/gpu_none.cpp ../../platform/compat/compress.cpp"
rm -f "$OUT/errors.txt"
for f in $LIB $HOST $COMPAT; do
  o="$OUT/obj/$(basename "$f" .cpp).o"
  [ "$o" -nt "$f" ] && [ -z "$FORCE" ] && continue
  g++ -std=c++20 ${OPT:--O1} -g -fwrapv -ffp-contract=off -w -I. -I../../platform/compat -c "$f" -o "$o" 2>>"$OUT/errors.txt" &
  while [ $(jobs -r 2>/dev/null | wc -l) -ge 8 ]; do sleep 1; done 2>/dev/null
done
wait
if grep -q ' error' "$OUT/errors.txt" 2>/dev/null; then grep -c ' error' "$OUT/errors.txt"; exit 1; fi
g++ ${OPT:--O1} "$OUT"/obj/*.o -o "$OUT/trilogy" -lpthread 2>"$OUT/link.txt" || { grep -o "undefined reference to .*" "$OUT/link.txt" | sort | uniq -c | head -60; exit 1; }
echo built "$OUT/trilogy"
