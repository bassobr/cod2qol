#!/usr/bin/env bash
# Checks the release zip: the files it must contain, and that nothing of the game is in it.
#   packaging/verify-package.sh [dist/cod2qol-v<version>-win32.zip]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION=$(tr -d '[:space:]' < "$ROOT/VERSION")
ZIP="${1:-$ROOT/dist/cod2qol-v$VERSION-win32.zip}"
[[ -f "$ZIP" ]] || { echo "missing $ZIP" >&2; exit 1; }
LIST=$(unzip -Z1 "$ZIP")
fail=0
for f in install-cod2qol.cmd install-cod2qol.sh uninstall-cod2qol.cmd uninstall-cod2qol.sh README-cod2qol.txt \
         cod2qol/mss32-cod2qol.dll cod2qol/dsoal/dsoal-dsound.dll cod2qol/dsoal/dsoal-aldrv.dll \
         cod2qol/licenses/LICENSE-cod2qol.txt cod2qol/licenses/THIRD_PARTY_NOTICES.md \
         cod2qol/licenses/MinHook-BSD-2.txt cod2qol/licenses/SDL3-zlib.txt cod2qol/licenses/DSOAL-LGPL-2.1.txt \
         cod2qol/licenses/OpenAL-Soft-LGPL-2.0.txt; do
  grep -qx "$f" <<< "$LIST" || { echo "missing in package: $f" >&2; fail=1; }
done
# nothing of the game: no executables or DLLs of its own, no other .iwd, and the mod's .iwd holds only its own menu
if grep -iE '(^|/)(CoD2SP_s|CoD2MP_s|gfx_d3d_x86_s|gfx_d3d_mp_x86_s)\.(exe|dll)$|(^|/)mss32(_orig)?\.dll$' <<< "$LIST"; then
  echo "game files in the package" >&2; fail=1
fi
# nothing of the game's data either: the mod's menu is compiled into the DLL, so there is no .iwd at all
if grep -iE '\.(iwd|ff|bik|iwi|menu)$|(^|/)menus\.txt$' <<< "$LIST"; then echo "game data or menu files in the package" >&2; fail=1; fi
# only the package's own files at the top level (no build or release tools)
EXTRA=$(grep -vE '^(cod2qol/|install-cod2qol\.(cmd|sh)$|uninstall-cod2qol\.(cmd|sh)$|README-cod2qol\.txt$)' <<< "$LIST" || true)
if [[ -n $EXTRA ]]; then echo "unexpected files in the package:" >&2; echo "$EXTRA" >&2; fail=1; fi
[[ $fail == 0 ]] && echo "package ok: $(basename "$ZIP")"
exit $fail
