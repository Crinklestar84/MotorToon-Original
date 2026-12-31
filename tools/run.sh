#!/bin/sh
# Test run: run.sh <outdir> <frames> <every> [more mt_test options]; makes <outdir>/sheet.png
cd "$(dirname "$0")/.." || exit 1
D=$1; N=$2; E=$3; shift 3; mkdir -p "$D"
timeout 100 ./build/mt_test.exe "${MT_DISC:-disc/game.cue}" "$N" -e "$E" -o "$D" "$@" > "$D/log.txt" 2>&1; echo "exit $?"
head -${LINES_MAX:-40} "$D/log.txt"
python tools/sheet.py "$D/sheet.png" 5 $(find "$D" -name 'f*.png' -newer "$D/../run.stamp" 2>/dev/null | sort | head -30)
