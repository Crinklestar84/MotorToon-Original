/* PC: the files of the tracks. Each has its own code on the PS1; here that is part of the program, and only the data is taken from the file. */
#include "game.h"
#include "track.h"
#include "callback.h"
#include "packets.h"
#include "clean.h"
void host_fatal(const char *text);
s32 program_head(ProgramHead *h, const u8 *file) {
    for (int i = 0; i < 8; i++) if (file[i] != (u8)program_mark[i]) return -1;
    memory_copy(h, file + 16, sizeof *h);
    return 0;
}
s32 program_load(ProgramHead *h, const char *name) {
    s32 sector, size; u8 *first = sector_room();
    if (file_find(name, &sector, &size) < 0) return -1;
    sector += file_base;
    if (disc_load(first, sector, 1) < 0 || program_head(h, first) < 0) return -1;
    return disc_load((void *)(size_t)h->to, sector + 1, (size + 2047) / 2048 - 1) < 0 ? -1 : 0;
}
static int is_name(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return !*a && !*b; }
static const struct { const char *file; void (*open)(TrackHooks *to); } tracks[] = { TRACK_FILES };
void track_engine_load(const char *name) {
    ProgramHead h;
    if (program_load(&h, name) < 0) { mem_fill(&track_start, 0, 16); return; }
    if (h.empty_size) mem_fill((void *)(size_t)h.empty, 0, (s32)h.empty_size);
    for (u32 i = 0; i < sizeof tracks / sizeof *tracks; i++) if (is_name(tracks[i].file, name)) { tracks[i].open((TrackHooks *)&track_start); return; }
    host_fatal("This version does not have the code of a track");
}
void program_start(const char *file) {
    const char *words[2]; words[0] = "BOOT.EXE"; words[1] = file;
    sounds_stop();
    if (!disc_where(file)) return;
    drawing_wait(); engine_stop(); card_stop(); sounds_finish(); link_stop(); pads_stop(); picture_stop();
    chip_reset(3); disc_stop(); interrupts_stop();
    program_run(2, words, 0, 0, 0);
}
