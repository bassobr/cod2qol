#!/usr/bin/env bash
# Cross-compile SDL3 as a static library (32-bit Windows) with only the
# input subsystems cod2qol needs: joystick/gamepad (XInput, RawInput, WGI,
# HIDAPI), haptics and sensors. zlib licence.
set -euo pipefail
# run a build step quietly; on failure show the errors and stop
run() {
  local log; log=$(mktemp)
  if ! "$@" > "$log" 2>&1; then grep -E "error|Error|FAILED" "$log" | head -20; echo "failed: $*"; rm -f "$log"; exit 1; fi
  rm -f "$log"
}
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
run cmake -S "$ROOT/third_party/SDL" -B "$ROOT/build/ext/sdl" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/toolchain-i686-mingw.cmake" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_SCAN_FOR_MODULES=OFF \
  -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF \
  -DSDL_AUDIO=OFF -DSDL_VIDEO=OFF -DSDL_RENDER=OFF -DSDL_GPU=OFF -DSDL_CAMERA=OFF -DSDL_DIALOG=OFF \
  -DSDL_POWER=OFF -DSDL_TRAY=OFF \
  -DSDL_JOYSTICK=ON -DSDL_HAPTIC=ON -DSDL_HIDAPI=ON -DSDL_SENSOR=ON
run cmake --build "$ROOT/build/ext/sdl"
ls -la "$ROOT/build/ext/sdl/libSDL3.a"
