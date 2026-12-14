#!/usr/bin/env sh
# Prints the CHANGELOG.md section of a version (the release notes): tools/release_notes.sh 1.0.0
set -eu
V="${1:?version}"
awk -v v="$V" '
  /^## / { if (inside) exit; inside = (index($0, "## " v " ") == 1 || $0 == "## " v) ; next }
  inside { print }
' "$(dirname "$0")/../CHANGELOG.md"
