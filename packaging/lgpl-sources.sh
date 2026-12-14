#!/usr/bin/env bash
# The complete corresponding source of the two LGPL DLLs, for every release:
#   dist/dsoal-<commit>-source.tar.gz, dist/openal-soft-<version>-source.tar.gz
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT/dist"
DSOAL=$(git -C "$ROOT/third_party/dsoal" rev-parse HEAD)
# (the version from its CMakeLists.txt: CI checks submodules out without tags)
OPENAL=$(awk '/^project\(OpenAL/ { p = 1 } p && $1 == "VERSION" { print $2; exit }' "$ROOT/third_party/openal-soft/CMakeLists.txt")
[[ -n $OPENAL ]] || { echo "OpenAL Soft version not found" >&2; exit 1; }
git -C "$ROOT/third_party/dsoal" archive --format=tar.gz --prefix="dsoal-$DSOAL/" -o "$ROOT/dist/dsoal-$DSOAL-source.tar.gz" HEAD
git -C "$ROOT/third_party/openal-soft" archive --format=tar.gz --prefix="openal-soft-$OPENAL/" \
  -o "$ROOT/dist/openal-soft-$OPENAL-source.tar.gz" HEAD
ls -l "$ROOT/dist/"*-source.tar.gz
