#!/usr/bin/env bash
# Install the current build on a device. First run renames the game's
# mss32.dll to mss32_orig.dll (only if that is still the original Miles DLL).
source "$(dirname "$0")/_common.sh"
DLL="$ROOT/build/mss32.dll"; [[ -f $DLL ]] || { echo "build first"; exit 1; }
STAGE="$ROOT/build/stage"; rm -rf "$STAGE"; mkdir -p "$STAGE"
cp "$DLL" "$STAGE/"
mkdir -p "$STAGE/cod2qol/autotest" && cp "$ROOT"/assets/autotest/*.cfg "$STAGE/cod2qol/autotest/"
[[ -d "$ROOT/build/cod2qol/dsoal" ]] && cp -R "$ROOT/build/cod2qol/dsoal" "$STAGE/cod2qol/"

if [[ $device == ally ]]; then
  ps "\$g='$GAME'; Remove-Item -ErrorAction SilentlyContinue \"\$g\\main\\zz_cod2qol.iwd\"; if (-not (Test-Path \"\$g\\mss32_orig.dll\")) { if (Select-String -Path \"\$g\\mss32.dll\" -Pattern 'cod2qol' -SimpleMatch -Quiet) { throw 'mss32.dll is already cod2qol but mss32_orig.dll is missing' }; Rename-Item \"\$g\\mss32.dll\" mss32_orig.dll; 'renamed original mss32.dll' }"
else
  ssh "$SSH_TARGET" "cd \"$GAME\" && rm -f main/zz_cod2qol.iwd && if [ ! -f mss32_orig.dll ]; then grep -q cod2qol mss32.dll && { echo 'mss32.dll already cod2qol but mss32_orig.dll missing'; exit 1; }; mv mss32.dll mss32_orig.dll && echo 'renamed original mss32.dll'; fi"
fi
rcp -r "$STAGE"/* "$(rpath "$GAME/")"
echo "deployed to $device"
