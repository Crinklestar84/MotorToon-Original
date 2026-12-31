/* PS1: programs from the disc: the part of each track that has its own code, and the other games. */
#include "game.h"
#include "callback.h"
#include "packets.h"
s32 program_head(ProgramHead *h, const u8 *file) {
    for (int i = 0; i < 8; i++) if (file[i] != (u8)program_mark[i]) return -1;
    memory_copy(h, file + 16, sizeof *h);
    return 0;
}
/* the first sector of the file says where the rest goes */
s32 program_load(ProgramHead *h, const char *name) {
    s32 sector, size; u8 *first = sector_room();
    if (file_find(name, &sector, &size) < 0) return -1;
    sector += file_base;
    if (disc_load(first, sector, 1) < 0 || program_head(h, first) < 0) return -1;
    return disc_load((void *)(size_t)h->to, sector + 1, (size + 2047) / 2048 - 1) < 0 ? -1 : 0;
}
void track_engine_load(const char *name) {
    ProgramHead h;
    if (program_load(&h, name) < 0) { mem_fill(&track_start, 0, 16); return; }
    if (h.empty_size) mem_fill((void *)(size_t)h.empty, 0, (s32)h.empty_size);
    interrupts_off(); code_changed(); interrupts_on();
    call_draw((void (*)(void *))(size_t)h.start, &track_start);
}
/* leaves the game for another program, that is told which file to run */
void program_start(const char *file) {
    ProgramHead h; const char *words[2]; s32 count = 1;
    sounds_stop();
    if (program_load(&h, "boot/boot.exe") < 0 || !disc_where(file)) return;
    drawing_wait(); engine_stop(); card_stop(); sounds_finish(); link_stop(); pads_stop(); picture_stop();
    chip_reset(3); disc_stop(); interrupts_stop();
    words[0] = "BOOT.EXE"; if (file) { words[1] = file; count = 2; }
    interrupts_off(); code_changed();
    program_run(count, words, h.start, 0x801ffff0u, h.globals);
}
