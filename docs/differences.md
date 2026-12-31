# Intended differences from the original

| Function | Original | New | Why it is safe |
|---|---|---|---|
| `mem_fill` (80050250) | When the start address is not a multiple of 4 it writes up to 3 bytes too early and can leave some unfilled | Fills exactly the bytes asked for | Never called with such an address in the test runs |
| `car_draw` (8001256c), `flares_draw` (80026350) | Leave the 3D chip's "size by distance" settings swapped or wrong (registers 27 and 28) | Leave them as they were | Every use sets both first; the checker does not compare these two |

## Mistakes of the original, found while rewriting it

- After the demo has run once, the number of the memory card slot stays at -1. The question "No Motor Toon Grand Prix file. Do you want to create it now?" then watches the second slot, and answers "No" by itself when that slot is empty. The rewritten code still does the same, to stay comparable; the final ports should set the slot to 0 when the main menu opens.
- The list of other games' files on a memory card draws their titles with the letters built into the PlayStation. Other machines do not have those; until the ports get their own, the titles there are empty bars.
- Searching the list of saved videos took the PlayStation most of a picture's time (a loop over the whole folder for each of 100 videos). Clean C charges no time for it, so a menu can come back a sixtieth of a second sooner. The test runs add the old time, and are then the same picture for picture.
- The stars behind the entry of a name come from a pool that counts one star too few when it runs dry. The original then starts stars at address 0, which does no harm on a PlayStation but would crash elsewhere. Clean C throws those stars away.
- The voices of the player's engine begin (silent, volume 0) before they have a sample; the original then reads where the sample lies through a null pointer. That gives whatever is at address 4: 0, or what the stars of the results screen left there through their own null pointer. It is never heard. Clean C uses 0; only the check build reads the same place, to stay comparable.
- When a menu opens while a direction is already held, the original never sets the time after which it counts again; it uses whatever was on the stack (240 pictures in one test run, but it could have been 3, and the cursor would then jump a line). Clean C begins at 0, which means 256 pictures, so a direction must be let go first. `JUNK` in CMakeLists.txt makes a check build whose local variables begin with junk, to find such cases.

- Grand Prix R: `voices_kinds_set` tests flags the original never sets first; the clean version begins with none set.
- Grand Prix R: the time of the "FINISH" sign, 480, goes into one byte and becomes 224. Kept.
- Gulliver's birds are kept in 60 bytes, not 64: they are a mover without its last four. The comparison of single functions had not shown it; the build without translated code did.
- Tank Combat: loading a self-made field reads back only five of its parts. Kept.
- Tank Combat's hidden field editor and Submarine-X's hidden test screen draw a model that was never chosen (address 0). The PS1 then draws whatever the system's own memory looks like; the clean library draws nothing.
- Tank Combat: some texts of its hidden test menu have colours taken from unset memory.
- Submarine-X: when its list of flying letters is full the original writes through address 0; the clean version does not.

## The build without translated code (`platform/pc`)

- It is a 32-bit program, not a 64-bit one as the design said: the disc's data is full of 32-bit addresses, which here are simply right. All consoles on the list have 32-bit addresses too.
- Films show their very first picture; Sony's library skips it.
- Its work takes no time, so loading is shorter, texts that change colour with time can be a moment ahead, and slow scenes do not slow down.
- Music begins up to a tenth of a second sooner, for the same reason.
- Compared picture by picture with the original (`tools/check_clean.sh`), what still differs comes from a scene beginning a picture sooner:
  - texts that pulse with the clock ("Press any button", "Off Course", "Full throttle") have another shade;
  - a results screen left at the same moment has then done one step more, so the next one gets other random stars and fireworks. Checked: with
    the same random numbers put in both games before such a scene, its pictures are the same (`record` 5763 to 6287 of 6520, `third` 8885 to 9796 of 10141);
  - ornaments of the menus stand a step further. Checked the same way (`theater` 4524 to 6504 of 7318).
- The bars for the titles of memory card files stay empty: see "letters built into the PlayStation" above.

## To watch on a real PS1

- `program_run` (80010490) copies the file's name to the top of the stack (801ffff0 and down) and only then reads its fifth argument, the new program's globals pointer, from its caller's frame. The caller must be deep enough on the stack: the original `program_start` had 240 bytes of locals. With a shallow frame the name overwrites the pointer. The check build leaves that room in `tools/adapters.py`; a real PS1 build has to make sure of it too, for example by reading the argument first.
