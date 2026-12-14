#!/usr/bin/env bash
# cod2qol installer for Linux / Steam Deck (Proton) - run inside the game folder,
# e.g. ~/.local/share/Steam/steamapps/common/Call of Duty 2
set -euo pipefail
cd "$(dirname "$0")"
[[ -f CoD2SP_s.exe ]] || { echo "[cod2qol] CoD2SP_s.exe not found - extract the archive into the Call of Duty 2 folder first."; exit 1; }
[[ -f cod2qol/mss32-cod2qol.dll ]] || { echo "[cod2qol] cod2qol/mss32-cod2qol.dll missing - archive incomplete."; exit 1; }
if [[ -f mss32.dll ]] && ! grep -q cod2qol mss32.dll; then
  # the Miles DLL (first install, or restored by "Verify integrity of game files")
  mv -f mss32.dll mss32_orig.dll
  echo "[cod2qol] original mss32.dll saved as mss32_orig.dll"
fi
[[ -f mss32_orig.dll ]] || { echo "[cod2qol] mss32_orig.dll missing - verify the game files in Steam and run again."; exit 1; }
cp -f cod2qol/mss32-cod2qol.dll mss32.dll
# earlier test builds shipped main/zz_cod2qol.iwd; the menu is in the DLL now
rm -f main/zz_cod2qol.iwd
echo "[cod2qol] installed - start the game normally (no launch options needed)."
