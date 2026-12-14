#!/usr/bin/env bash
# Fetch cod2qol log, crash dumps and screenshots into logs/<device>/<timestamp>/.
source "$(dirname "$0")/_common.sh"
OUT="$ROOT/logs/$device/$(date +%Y%m%d-%H%M%S)"; mkdir -p "$OUT"
rcp -r "$(rpath "$GAME/cod2qol")" "$OUT/" 2>/dev/null || echo "no cod2qol folder yet"
rcp -r "$(rpath "$GAME/main/screenshots")" "$OUT/" 2>/dev/null || true
echo "$OUT"; [[ -f "$OUT/cod2qol/cod2qol.log" ]] && tail -40 "$OUT/cod2qol/cod2qol.log"
