# Motor Toon Grand Prix 2 (USA) - native C port

**Downloads:** [Windows](https://github.com/Crinklestar84/MotorToon-Original/releases/tag/v1.0), [Linux](https://github.com/Crinklestar84/MotorToon-Original/releases/tag/linux-v1.0). You need your own copy of the game.

The game's own MIPS code translated to C (`tools/recomp.py`), running on a native replacement of the
console's hardware (`src/`). No emulator, no BIOS file. Personal use: nothing from the disc is in git;
`gen/`, `work/`, `disc/` and `play/` are made from your disc and must not be shared.

Build: `build.cmd "path\to\Motor Toon Grand Prix (USA).bin"` -> `play\MotorToon.exe`
Run: start it and choose the .cue file, or the original CD in a drive (`MotorToon.exe drive`).

| Keyboard | Pad |
|---|---|
| arrows | directions (gamepad: d-pad or left stick) |
| S / D / A / W | Cross / Circle / Square / Triangle |
| Q E / 1 3 | L1 R1 / L2 R2 |
| Enter / Backspace | Start / Select |
| F1 | choose a game: main game, Tank Combat, Submarine-X, Grand Prix R (also when still locked) |
| F2 | picture: original, 2x, 3x or 4x sharper (remembered) |
| Tab (hold), F11 or Alt+Enter | fast forward, full screen |

Saves: `card1.mcd` next to the program (a standard 128 KB memory card image). Problems: see `log.txt` there.

## The installer

`ninja -C build_clean MotorToonSetup` makes `dist/MotorToonSetup.exe`: one file with the clean version inside, but no files, pictures or music
of the disc. It asks for the player's own backup (.cue, .bin) or the original CD in a drive, checks every sector with the disc's own check codes,
copies the disc next to the game (or, if wanted, leaves it where it is), makes shortcuts and an entry in Windows' list of programs.
Installing again updates the game and keeps saves. Removing it asks about the saves. No administrator rights. Options without a window: top of `setup/setup.c`.
Tests: `python tests/test_setup.py "path/to/game.bin" new_folder`. The CD part has only been tested with a simulated drive.

## The clean version

`game/` is the whole game in readable C: main game, all tracks, Grand Prix R, Tank Combat and Submarine-X. `platform/` is what it asks of a
system (`platform/pc`: Sony's library rewritten for Windows). `sh tools/clean_build.sh` builds it without any translated code, and with the
32-bit SDL3 development files in `ext/sdl3_32`, `ninja -C build_clean MotorToonClean` makes `play_clean/MotorToon.exe`, with its own saves.

| Proof | What it does |
|---|---|
| `tools/check_whole.sh`, `check_r.sh`, `check_bonus.sh tank` or `sub` | every function against the original's, call by call, inside the translated game |
| `tools/check_silent.sh` | what the comparison above cannot see: a call or a write that the C forgot and that changed nothing in the situations tried |
| `tools/check_steps.py` | what Grand Prix R does differently (60 steps a second instead of 30, functions changed or emptied) and the shared C does not know of |
| `tools/check_clean.sh`, `MODES=clean tools/check_r.sh`, `check_clean_bonus.sh tank` or `sub` | the clean build against the original, picture by picture |

Known differences: `docs/differences.md`.

## The translated version

Porting to another system: `src/host_sdl.c` (window, sound, pads) and `src/drive_win32.c` are the only
system-specific files. Everything else is C11 for little-endian machines.

Tests: `python tests/test_recomp.py` (translator); `sh tools/run.sh <outdir> <frames> <every> [-p buttons]`
(windowless run with screenshots). A build with `-DCMAKE_C_FLAGS=-DCHECK_CALLS` checks saved registers.

The test scripts look for your disc image at `disc/game.cue`; set `CUE` (or `MT_DISC`) to use another place. SDL3 3.4.22 (32-bit, MinGW development files, unchanged) is included in `ext/sdl3_32` under its own license, `ext/sdl3_32/share/licenses/SDL3/LICENSE.txt`.

## Linux

`play_linux/` and `dist/MotorToon-linux.tar.gz`: a 32-bit x86 program (SSE2, C library 2.17 of 2013 or newer) for 32-bit and 64-bit Linux, with its own SDL3.
The picture is worked out by the processor and shown with OpenGL (or without, if there is none). `setup/linux/README.txt` is the player's guide.

Building, also from Windows, with zig as the compiler: zig in `ext/tools/zig`, SDL3's source in `ext/src`, Debian's i386 headers in `ext/sysroot`; then
`sh tools/sdl_linux.sh`, `python tools/clean.py work/clean`, `cmake -G Ninja -B build_linux -DCLEAN=ON -DCMAKE_TOOLCHAIN_FILE=tools/linux.cmake`,
`ninja -C build_linux mt_clean MotorToonLinux`, `python tools/pack_linux.py`.
What is only for Linux: `platform/pc/memory_linux.c` (memory at the PS1's addresses), `src/drive_linux.c` (a CD in a drive; not tested with a real one).
Modern controllers steer and accelerate by degrees: `src/gamepad.c` answers as the neGcon, which the game knows (only in the Linux version, and not in the bonus games).
To try it without a window: `mt_clean game.cue FRAMES -A FRAME:FRAMES:X:LT:RT:BUTTONS,... -V FILE`.

The finished SDL3 3.4.22 for it is in `ext/sdl3_linux`, so only zig is needed (on the path or in `ext/tools/zig`); `ext/src` and `ext/sysroot` are for building SDL3 again.

## Developers

C version, Windows and Linux versions, installer: Crinklestar.

The original PlayStation game belongs to Sony Computer Entertainment; this is an unofficial fan project.
