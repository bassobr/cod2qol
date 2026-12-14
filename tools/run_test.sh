#!/usr/bin/env bash
# Deploy the current build, run an autotest and fetch log + screenshots.
#   tools/run_test.sh deck|ally <test> [timeout-seconds]
source "$(dirname "$0")/_common.sh"
TEST="${2:?test name}"; TIMEOUT="${3:-180}"
if [[ $device == deck ]]; then
  ssh "$SSH_TARGET" "rm -rf \"$GAME/main/screenshots\" \"$GAME/cod2qol/cod2qol.log\""
else
  ps "Remove-Item -Recurse -ErrorAction SilentlyContinue '$GAME/main/screenshots','$GAME/cod2qol/cod2qol.log'; exit 0"
fi
[[ ${NODEPLOY:-} ]] || "$ROOT/tools/deploy.sh" "$device" | tail -1
"$ROOT/tools/launch.sh" "$device" "$TEST"
state=""
for ((t = 0; t < TIMEOUT; t += 5)); do
  if [[ $device == deck ]]; then
    state=$(ssh -o BatchMode=yes "$SSH_TARGET" "f=\"$GAME/cod2qol/cod2qol.log\"; [ -f \"\$f\" ] && echo LOG; grep -q 'exec .quit' \"\$f\" 2>/dev/null && echo DONE; grep -q CRASH \"\$f\" 2>/dev/null && echo CRASH; pidof CoD2SP_s.exe >/dev/null && echo RUN; true" | tr '\n' ' ')
  else
    state=$(ps "\$f='$GAME/cod2qol/cod2qol.log'; if (Test-Path \$f) { 'LOG'; if (Select-String -Quiet -Path \$f -Pattern \"exec 'quit'\") { 'DONE' }; if (Select-String -Quiet -Path \$f -Pattern 'CRASH') { 'CRASH' } }; if (Get-Process CoD2SP_s -ErrorAction SilentlyContinue) { 'RUN' }; exit 0" | tr '\r\n' '  ')
  fi
  [[ $state == *DONE* || $state == *CRASH* ]] && break
  (( t >= 40 )) && [[ $state != *RUN* ]] && break
  sleep 5
done
sleep 3
echo "state: $state"
"$ROOT/tools/pull_logs.sh" "$device" | head -1
