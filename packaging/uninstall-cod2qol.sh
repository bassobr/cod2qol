#!/usr/bin/env bash
# Removes cod2qol and restores the original mss32.dll.
set -euo pipefail
cd "$(dirname "$0")"
if [[ -f mss32_orig.dll ]]; then mv -f mss32_orig.dll mss32.dll; echo "[cod2qol] original mss32.dll restored"; fi
rm -f main/zz_cod2qol.iwd
rm -rf cod2qol
echo "[cod2qol] removed"
