/* PS1: boot/boot.exe, a small program of its own: puts the program whose file it is told over all others and starts it.
   A machine that can hold every game at once has no use for it. */
#include "game.h"
#include "packets.h"
#include "loader.h"
enum { PROGRAMS = (int)0x80010000, PROGRAMS_SIZE = 0x1b0000 };
/* the system's tables: how many events and tasks, and where its stack ends; asked for once more, so that they are made anew */
void loader_system_again(void) { s32 events, tasks, stack; loader_system_get(&events, &tasks, &stack); loader_system_set(events, tasks, stack); }
s32 loader_read(void *to, s32 sector, s32 count) {
    u8 at[4]; loader_disc_place(sector, at);
    do { loader_disc_order(2, at, 0); loader_disc_read(count, to, 0x80); } while (loader_disc_read_wait(0, 0) != 0);
    loader_disc_ask(9, 0, 0);
    return 0;
}
/* the sector where a file begins, 0 if the disc has none of that name */
s32 loader_find(const char *name) {
    char path[128]; DiscFile file; s32 n = loader_text_length(name); void *found;
    path[0] = '\\'; loader_copy(path + 1, name, n); path[n + 1] = ';'; path[n + 2] = '1'; path[n + 3] = 0;
    do found = loader_file_find(&file, path); while (found == (void *)(size_t)0xffffffffu);
    return found ? loader_sector_of(file.time) : 0;
}
void loader_run(const char *name, s32 tasks, s32 events, s32 stack) {
    ProgramHead h; u8 *first = sector_room(); s32 sector = loader_find(name);
    if (!sector) return;
    loader_read(first, sector, 1); loader_copy(&h, first + 16, sizeof h);
    loader_fill((void *)(size_t)PROGRAMS, 0, PROGRAMS_SIZE);
    loader_read((void *)(size_t)h.to, sector + 1, (s32)((h.size + 2047) >> 11));
    loader_disc_ask(12, 0, 0);
    loader_sounds_start(); loader_disc_sound(0, 0, 1); loader_disc_volume(0, 127, 127); loader_sounds_finish();
    loader_pads_stop(); loader_disc_stop(); loader_interrupts_stop();
    loader_system_set(events, tasks, stack); loader_interrupts_off(); loader_code_changed();
    loader_program_go(0, 0, h.start, (u32)stack, h.globals);
}
void loader_main(s32 count, const char **words) {
    (void)count;
    loader_system_again(); loader_interrupts_start(); loader_disc_start(); loader_pads_start();
    for (;;) loader_run(words[1], 4, 16, 0x801ffff0);
}
