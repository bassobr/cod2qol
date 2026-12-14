# shellcheck shell=bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ENV="$ROOT/tools/devices.env"
[[ -f "$ENV" ]] || { echo "missing $ENV (see tools/devices.env.example)"; exit 1; }
# shellcheck disable=SC1090
source "$ENV"

device="${1:-}"
case "$device" in
  deck) SSH_TARGET="$DECK_SSH"; GAME="$DECK_GAME" ;;
  ally) SSH_TARGET="$ALLY_SSH"; GAME="$ALLY_GAME" ;;
  *) echo "usage: $(basename "$0") deck|ally"; exit 1 ;;
esac

# Run a PowerShell script on the Ally. The default OpenSSH shell there is cmd,
# so the script is passed base64/UTF-16LE encoded - no quoting problems.
ps() {
  local enc
  enc=$(printf '%s' "\$ProgressPreference='SilentlyContinue'; $1" | iconv -f utf-8 -t utf-16le | base64 | tr -d '\n')
  ssh -o BatchMode=yes "$SSH_TARGET" "powershell -NoProfile -NonInteractive -EncodedCommand $enc" | LC_ALL=C tr -d '\r'
}
# scp: OpenSSH >= 9 uses SFTP (spaces in paths need no quoting), but it rejects
# user names with spaces in "user@host:" - pass the user separately.
SSH_USER="${SSH_TARGET%@*}"
SSH_HOST="${SSH_TARGET##*@}"
rpath() { if [[ $device == ally ]]; then printf '%s:/%s' "$SSH_HOST" "$1"; else printf '%s:%s' "$SSH_HOST" "$1"; fi; }
rcp() { scp -o BatchMode=yes -o "User=\"$SSH_USER\"" "$@"; }
