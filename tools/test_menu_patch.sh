#!/usr/bin/env bash
# Host test of the run-time menu patches (src/ui/menu_patch_text.cpp): applies them to
# the game's original menu files and compares the result with the expected output.
#   tools/test_menu_patch.sh <dir with the original ui/*.menu files> <dir with the expected files>
# The game files come from your own installation (main/iw_*.iwd) - they are never in the repository.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="${1:?original ui dir}"; EXPECT="${2:?expected dir}"
OUT="$(mktemp -d)"
trap 'rm -r "$OUT"' EXIT
cat > "$OUT/main.cpp" <<'CPP'
#include "ui/menu_patch_text.h"
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace qol::menu_patch;
int main(int argc, char** argv) {
    std::ifstream in(argv[2], std::ios::binary); std::stringstream ss; ss << in.rdbuf();
    std::string t = normalizeNewlines(ss.str()); std::string kind = argv[1];
    bool ok = kind == "options" ? patchOptionsMenu(t) : patchGraphicsMenu(t);
    if (!ok) { fprintf(stderr, "patch failed: %s\n", argv[2]); return 1; }
    std::ofstream(argv[3], std::ios::binary) << t; return 0;
}
CPP
c++ -std=c++20 -O1 -I"$ROOT/src" "$OUT/main.cpp" "$ROOT/src/ui/menu_patch_text.cpp" -o "$OUT/patch"
fail=0
for pair in "options:options.menu" "graphics:options_graphics.menu"; do
  kind=${pair%%:*}; file=${pair#*:}
  "$OUT/patch" "$kind" "$SRC/$file" "$OUT/$file"
  # expected files may carry a header comment line and CRLF line ends
  grep -v '^// cod2qol: patched copy' "$EXPECT/$file" | tr -d '\r' > "$OUT/$file.expect"
  # (a missing newline at the very end does not matter to the menu parser)
  # (options.menu also receives the mod's own menu before its last brace: compared without it)
  if python3 -I -c '
import sys
a, b = (open(f, "rb").read() for f in sys.argv[1:])
i = a.find(b"\t// --- cod2qol: the Modern Options pages ---")
if i > 0:
    if b"menuDef" not in a[i:] or b"name qol_options" not in a[i:]: sys.exit(1)
    a = a[:i - 1] + a[a.rindex(b"}"):]
sys.exit(a.rstrip(b"\n") != b.rstrip(b"\n"))' \
       "$OUT/$file" "$OUT/$file.expect"; then
    echo "ok   $file"
  else
    echo "DIFF $file"; diff "$OUT/$file.expect" "$OUT/$file" | head -20 || true; fail=1
  fi
done
exit $fail
