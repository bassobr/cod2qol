#!/usr/bin/env bash
source "$(dirname "$0")/_common.sh"
# A hard kill leaves the game's "__CoD2SP_s" marker behind, which makes the next
# start ask about safe mode - remove it after the process is gone.
if [[ $device == deck ]]; then
  # Also wait for Steam's reaper/proton wrapper, otherwise the next launch is
  # refused with "game is already running". ([r] keeps pgrep from matching itself.)
  ssh "$SSH_TARGET" "pkill -x CoD2SP_s.exe ; for i in \$(seq 1 40); do pidof CoD2SP_s.exe >/dev/null || pgrep -f '[r]eaper SteamLaunch AppId=2630' >/dev/null || break; sleep 0.5; done; rm -f \"$GAME/__CoD2SP_s\"; echo stopped"
else
  ps "Stop-Process -Name CoD2SP_s -Force -ErrorAction SilentlyContinue; Start-Sleep 2; Remove-Item -Force -ErrorAction SilentlyContinue '$GAME/__CoD2SP_s'; 'stopped'"
fi
