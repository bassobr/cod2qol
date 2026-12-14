#!/usr/bin/env bash
# Cross-compile OpenAL Soft + DSOAL (32-bit Windows) and stage them as
# build/cod2qol/dsoal/{dsound.dll, dsoal-aldrv.dll}. Both are LGPL-2.1.
set -euo pipefail
# run a build step quietly; on failure show the errors and stop
run() {
  local log; log=$(mktemp)
  if ! "$@" > "$log" 2>&1; then grep -E "error|Error|FAILED" "$log" | head -20; echo "failed: $*"; rm -f "$log"; exit 1; fi
  rm -f "$log"
}
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TC="$ROOT/cmake/toolchain-i686-mingw.cmake"
STATIC="-static -static-libgcc -static-libstdc++"
# CMake >= 4 synthesises an "import std" module target that fails under -Werror=undef
NOMOD="-DCMAKE_CXX_SCAN_FOR_MODULES=OFF -DCMAKE_CXX_MODULE_STD=OFF"
OUT="$ROOT/build/cod2qol/dsoal"; mkdir -p "$OUT"

run cmake -S "$ROOT/third_party/openal-soft" -B "$ROOT/build/ext/openal" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$TC" -DCMAKE_BUILD_TYPE=Release $NOMOD \
  -DLIBTYPE=SHARED -DALSOFT_UTILS=OFF -DALSOFT_EXAMPLES=OFF -DALSOFT_TESTS=OFF -DALSOFT_INSTALL=OFF \
  -DALSOFT_EAX=ON -DALSOFT_STATIC_LIBGCC=ON -DALSOFT_STATIC_STDCXX=ON -DALSOFT_STATIC_WINPTHREAD=ON \
  -DALSOFT_ENABLE_MODULES=OFF \
  -DCMAKE_SHARED_LINKER_FLAGS="$STATIC"
run cmake --build "$ROOT/build/ext/openal"

run cmake -S "$ROOT/third_party/dsoal" -B "$ROOT/build/ext/dsoal" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$TC" -DCMAKE_BUILD_TYPE=Release $NOMOD \
  -DCMAKE_SHARED_LINKER_FLAGS="$STATIC"
run cmake --build "$ROOT/build/ext/dsoal"

cp "$ROOT/build/ext/openal/OpenAL32.dll" "$OUT/dsoal-aldrv.dll"
# own file name: Wine prefers its builtin dsound for any file called dsound.dll
cp "$ROOT/build/ext/dsoal/dsound.dll" "$OUT/dsoal-dsound.dll"
rm -f "$OUT/dsound.dll"
i686-w64-mingw32-strip "$OUT"/*.dll
for f in "$OUT"/*.dll; do
  printf '%-18s %8d bytes  imports: %s\n' "$(basename "$f")" "$(stat -f%z "$f")" \
    "$(i686-w64-mingw32-objdump -p "$f" | awk '/DLL Name/{print $3}' | grep -viE '^api-ms-win-crt' | tr '\n' ' ')"
done

# LGPL compliance: licence texts + exact sources next to the binaries
cp "$ROOT/third_party/openal-soft/COPYING" "$OUT/LICENSE-openal-soft.txt"
cp "$ROOT/third_party/dsoal/LICENSE" "$OUT/LICENSE-dsoal.txt"
{
  echo "These libraries are unmodified builds of free software:"
  echo "OpenAL Soft: GNU LGPL 2 (or later), DSOAL: GNU LGPL 2.1 (or later) - see the LICENSE files."
  echo
  echo "dsoal-aldrv.dll  OpenAL Soft $(git -C "$ROOT/third_party/openal-soft" describe --tags --always)"
  echo "                 https://github.com/kcat/openal-soft  (commit $(git -C "$ROOT/third_party/openal-soft" rev-parse HEAD))"
  echo "dsoal-dsound.dll DSOAL (DirectSound to OpenAL) $(git -C "$ROOT/third_party/dsoal" rev-parse --short HEAD)"
  echo "                 https://github.com/kcat/dsoal  (commit $(git -C "$ROOT/third_party/dsoal" rev-parse HEAD))"
  echo
  echo "dsoal-dsound.dll is DSOAL's dsound.dll under another file name (Wine/Proton"
  echo "would otherwise load its builtin dsound). Built with mingw-w64 (i686), see"
  echo "tools/build_audio.sh in the cod2qol sources. You may replace both files with"
  echo "your own builds of the same libraries."
} > "$OUT/README-dsoal.txt"
