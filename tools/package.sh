#!/usr/bin/env bash
# Build a release archive: dist/cod2qol-v<version>-win32.zip (version from the VERSION file)
# Layout (extract into the Call of Duty 2 folder, then run the installer):
#   install-cod2qol.cmd / .sh, uninstall-cod2qol.cmd / .sh, README-cod2qol.txt
#   cod2qol/mss32-cod2qol.dll   (installed as mss32.dll by the installer -
#                                 never shipped as mss32.dll, that would
#                                 overwrite the game's Miles DLL on extraction)
#   cod2qol/dsoal/...           (DSOAL + OpenAL Soft, LGPL)
#   cod2qol/licenses/...
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION=$(tr -d '[:space:]' < "$ROOT/VERSION")
NAME="cod2qol-v$VERSION-win32"
OUT="$ROOT/dist/$NAME"
rm -rf "$OUT" "$ROOT/dist/$NAME.zip"; mkdir -p "$OUT/cod2qol/licenses"

# assets first: they regenerate the headers (translations, the mod's menu) compiled into the DLL
python3 -I "$ROOT/tools/assets.py" build >/dev/null
# release build (separate tree, no debug info); a failed build must stop packaging
rm -f "$ROOT/build-release/mss32.dll"
cmake -S "$ROOT" -B "$ROOT/build-release" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/toolchain-i686-mingw.cmake" \
  -DCMAKE_BUILD_TYPE=Release >/dev/null
if ! cmake --build "$ROOT/build-release" > "$ROOT/build-release/build.log" 2>&1; then
  grep -E "error|FAILED" "$ROOT/build-release/build.log" | head -20
  echo "release build failed - see build-release/build.log"; exit 1
fi
[[ -f "$ROOT/build/cod2qol/dsoal/dsoal-dsound.dll" ]] || "$ROOT/tools/build_audio.sh"

i686-w64-mingw32-strip -o "$OUT/cod2qol/mss32-cod2qol.dll" "$ROOT/build-release/mss32.dll"
cp -R "$ROOT/build/cod2qol/dsoal" "$OUT/cod2qol/"
rm -f "$OUT"/cod2qol/dsoal/*.log "$OUT/cod2qol/dsoal/alsoft.ini"
cp "$ROOT/licenses/"*.txt "$OUT/cod2qol/licenses/"
cp "$ROOT/THIRD_PARTY_NOTICES.md" "$OUT/cod2qol/licenses/THIRD_PARTY_NOTICES.md"
cp "$ROOT/LICENSE" "$OUT/cod2qol/licenses/LICENSE-cod2qol.txt"
cp "$ROOT/packaging/install-cod2qol.sh" "$ROOT/packaging/uninstall-cod2qol.sh" "$OUT/"
for f in "$ROOT/packaging/install-cod2qol.cmd" "$ROOT/packaging/uninstall-cod2qol.cmd"; do
  sed 's/$/\r/' "$f" > "$OUT/$(basename "$f")"
done
sed 's/$/\r/' "$ROOT/docs/README-cod2qol.txt" > "$OUT/README-cod2qol.txt"

# files at the archive root: users extract straight into the game folder
(cd "$OUT" && zip -qr -X "$ROOT/dist/$NAME.zip" .)
echo "dist/$NAME.zip ($(du -h "$ROOT/dist/$NAME.zip" | cut -f1))"
(cd "$OUT" && find . -type f | sort | sed 's|^\./|  |')
