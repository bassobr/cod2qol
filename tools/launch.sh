#!/usr/bin/env bash
# Start CoD2 SP on the device's desktop/gaming session.
#   tools/launch.sh deck|ally [autotest-name]
# Launch arguments make Steam show a confirmation dialog, so an autotest is
# requested through the one-shot file cod2qol/autotest.next instead.
source "$(dirname "$0")/_common.sh"; shift
TEST="${1:-}"
"$(dirname "$0")/kill.sh" "$device" >/dev/null  # never two instances; clears safe-mode marker
ARGS=""
if [[ -n $TEST ]]; then
  if [[ $device == deck ]]; then ssh "$SSH_TARGET" "printf '%s' '$TEST' > \"$GAME/cod2qol/autotest.next\""
  else ps "Set-Content -NoNewline -Path '$GAME/cod2qol/autotest.next' -Value '$TEST'"; fi
fi
if [[ $device == deck ]]; then
  # Steam client IPC works from SSH as long as Steam runs as the same user.
  # Must run in the foreground: a backgrounded call dies with the SSH session
  # before it reaches the running client.
  ssh "$SSH_TARGET" "timeout 30 steam -applaunch 2630 $ARGS >/dev/null 2>&1; true"
else
  # Processes started from an SSH session do not appear on the desktop, so we
  # go through a scheduled task that runs in the logged-in user's session.
  # Default task settings only start on AC power: on battery it stays queued.
  ps "\$a='-applaunch 2630 $ARGS'; \$steam=(Get-ItemProperty 'HKCU:\\Software\\Valve\\Steam').SteamExe; \$t=New-ScheduledTaskAction -Execute \$steam -Argument \$a; \$o=New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries; Register-ScheduledTask -TaskName cod2qol_launch -Action \$t -Settings \$o -Force | Out-Null; Start-ScheduledTask -TaskName cod2qol_launch; 'launched'"
fi
