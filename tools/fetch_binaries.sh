#!/usr/bin/env bash
# Phase 0: copy the game binaries from a device into re/<device>/ for local
# analysis only (re/ is never committed or redistributed).
source "$(dirname "$0")/_common.sh"
OUT="$ROOT/re/$device"; mkdir -p "$OUT"
for f in CoD2SP_s.exe gfx_d3d_x86_s.dll mss32.dll mss32_orig.dll; do
  rcp "$(rpath "$GAME/$f")" "$OUT/" 2>/dev/null && echo "got $f" || echo "skip $f"
done
# Directory listing (iwds, localized packs, miles providers) for the notes.
if [[ $device == ally ]]; then
  ps "Get-ChildItem -Recurse -Depth 2 '$GAME' | Select-Object FullName,Length | Format-Table -AutoSize | Out-String -Width 300" > "$OUT/listing.txt"
else
  ssh "$SSH_TARGET" "cd \"$GAME\" && find . -maxdepth 3 -printf '%s\t%p\n'" > "$OUT/listing.txt"
fi
shasum -a 256 "$OUT"/*.exe "$OUT"/*.dll | tee "$OUT/sha256.txt"
