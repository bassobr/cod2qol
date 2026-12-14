#!/usr/bin/env bash
# Restore the vanilla game on a device.
source "$(dirname "$0")/_common.sh"
if [[ $device == ally ]]; then
  ps "\$g='$GAME'; if (Test-Path \"\$g\\mss32_orig.dll\") { Remove-Item \"\$g\\mss32.dll\"; Rename-Item \"\$g\\mss32_orig.dll\" mss32.dll }; Remove-Item -ErrorAction SilentlyContinue \"\$g\\main\\*cod2qol*.iwd\"; 'restored'"
else
  ssh "$SSH_TARGET" "cd \"$GAME\" && [ -f mss32_orig.dll ] && mv -f mss32_orig.dll mss32.dll; rm -f main/*cod2qol*.iwd; echo restored"
fi
