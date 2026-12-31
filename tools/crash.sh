#!/bin/sh
# Rebuilds with a trap on the first unmapped read and prints the guest call chain: crash.sh <frames>
cd "$(dirname "$0")/.." || exit 1
clang -O1 -w -fno-strict-aliasing -DTRAP_UNMAPPED -Isrc tests/crashdump_win32.c src/host_headless.c src/hw.c build/libpsx.a build/libgame.a build/libpsx.a -Wl,--allow-multiple-definition -o build/dbg.exe
timeout 90 ./build/dbg.exe "${MT_DISC:-disc/game.cue}" "$1" -o work > work/crash.log 2> work/crash.txt
python tools/symbolize.py work/crash.txt build/dbg.exe
