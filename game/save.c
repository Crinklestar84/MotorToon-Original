/* What is kept on a memory card: one file with the records and settings, and one, the video folder, with up to 100 recorded races. */
#include "game.h"
#include "callback.h"
#define SAVE_FILE "RECORD"
#define VIDEO_FILE "VIDEO"
/* Titles for the console's own card menu, in its two-byte letters: "Motor Toon GP Record.  00h00m00s" and "Motor Toon GP Video.  000files" */
static const char save_title[] = "\x82l\x82\x8f\x82\x94\x82\x8f\x82\x92\x81@\x82s\x82\x8f\x82\x8f\x82\x8e\x81@\x82" "f\x82o\x81@\x82q\x82\x85\x82\x83\x82\x8f\x82\x92\x82\x84\x81" "D\x81@\x81@\x82O\x82O\x82\x88\x82O\x82O\x82\x8d\x82O\x82O\x82\x93";
static const char video_title[] = "\x82l\x82\x8f\x82\x94\x82\x8f\x82\x92\x81@\x82s\x82\x8f\x82\x8f\x82\x8e\x81@\x82" "f\x82o\x81@\x82u\x82\x89\x82\x84\x82\x85\x82\x8f\x81" "D\x81@\x81@\x82O\x82O\x82O\x82\x86\x82\x89\x82\x8c\x82\x85\x81i\x82\x93\x81j";

/* CRC-32, highest bit first */
u32 check_sum(const u8 *p, s32 size) {
    u32 sum = 0xffffffffu;
    for (; size; size--) { sum ^= (u32)*p++ << 24; for (int i = 0; i < 8; i++) sum = sum >> 31 ? sum << 1 ^ 0x04c11db7u : sum << 1; }
    return ~sum;
}

/* ---- records and settings ---- */
enum { SAVE_MAGIC = 0x3247544d, SAVE_SIZE = 0xdc4 };                   /* "MTG2"; without the sum behind it */
static u32 *save_all(void) { return (u32 *)&save_magic; }
s32 save_create(void) { return card_file_create(video_room, 0, SAVE_FILE, 17, 1, save_title, save_icon_colours, save_icon); }
s32 save_file_read(void *to, s32 from, s32 size) { return card_file_read(0, SAVE_FILE, to, from, size); }
s32 save_file_write(const void *data, s32 to, s32 size) { return card_file_write(0, SAVE_FILE, data, to, size); }
s32 save_is_missing(void) { return card_file_missing(0, SAVE_FILE); }
/* all: also locks again what has been won */
void settings_reset(s32 all) {
    static const u16 buttons[13] = { 0x40, 0x80, 0x20, 0x10, 2, 1, 4, 0x40, 0x80, 0x20, 0x10, 8, 4 };
    u8 won[4], secret = secret_vehicles, tracks = open_tracks;
    for (int i = 0; i < 4; i++) won[i] = goodies[i];
    mem_fill(&difficulty, 0, 112);
    sound_balance = 5; music_on = 1; view_angle = 800; show_places = 2; ghost_shown = 1; missile_view_on = 1;
    menu_shade_on = menu_things_on = 1; menu_paper = (u8)first_paper; map_shown = 1; speed_shown_big = 1; open_tracks = 1;
    for (int i = 0; i < 13; i++) pad_settings[i] = buttons[i];
    pad_dead_zone = 0x80; pad_curve = 3;
#ifdef GP_R
    lean_enabled = 0;                        /* its cars do not bend */
#else
    lean_enabled = 1;
#endif
    lean_saved = 1;
    if (!all) { secret_vehicles = secret; open_tracks = tracks; for (int i = 0; i < 4; i++) goodies[i] = won[i]; }
}
/* Adds the time played since the last save to the title */
s32 save_write(void) {
    s32 now = frames_shown(), what, t; u32 *room = (u32 *)video_room; char title[80];
#ifndef GP_R
    lean_saved = (u8)lean_enabled;
#endif
    played_seconds += (now - saved_at) / 60; saved_at = now;
    if (played_seconds >= 100 * 3600) played_seconds = 100 * 3600 - 1;
    what = card_state(0);
    if (what != 0 && what != CARD_CHANGED) return what;
    mem_fill(room, 0, 0xe00); memory_copy(room, save_all(), SAVE_SIZE + 4);
    room[0] = SAVE_MAGIC; room[SAVE_SIZE / 4] = check_sum((u8 *)room, SAVE_SIZE);
    what = save_file_write(room, 0x200, 0xe00);
    if (what != 0) return what;
    text_copy(title, save_title); t = played_seconds;
    title[47] += (char)(t / 36000); title[49] += (char)(t % 36000 / 3600); title[53] += (char)(t % 3600 / 600); title[55] += (char)(t % 600 / 60); title[59] += (char)(t % 60 / 10); title[61] += (char)(t % 10);
    return card_file_title(0, SAVE_FILE, title);
}
s32 save_read(void) {
    u32 *room = (u32 *)video_room; s32 what = card_state(0);
    if (what != 0 && what != CARD_CHANGED) return what;
    if ((what = save_is_missing()) != 0) return what;
    if ((what = save_file_read(room, 0x200, 0xe00)) != 0) return what;
    if (room[0] != SAVE_MAGIC) return CARD_DAMAGED_2;
    if (check_sum((u8 *)room, SAVE_SIZE) != room[SAVE_SIZE / 4]) return CARD_DAMAGED;
    memory_copy(save_all(), room, SAVE_SIZE + 4);
#ifndef GP_R
    lean_enabled = lean_saved;
#endif
    return 0;
}

/* ---- the video folder ---- */
/* A card file of some 8192-byte blocks: the title (512 bytes), this list (1024 bytes), then pieces of 128 bytes, each owned by one of the videos.
   Without a card (memory_card -1) it is the file video/data from the disc, already in video_room */
enum { FOLDER_MAGIC = 0x30564f4d, VIDEO_MAGIC = 0x31564f4d, FOLDER_AT = 0x200, PIECES_AT = 0x600, PIECE = 128, BLOCK = 8192, NOBODY = 0xff };   /* "MOV0", "MOV1" */
s32 folder_room_read(void *to, s32 from, s32 size) { memory_copy(to, (const u8 *)video_room + from, size); return 0; }
static s32 folder_bytes(void *to, s32 from, s32 size) { return memory_card < 0 ? folder_room_read(to, from, size) : card_file_read(memory_card, VIDEO_FILE, to, from, size); }
s32 folder_read(VideoFolder *f) {
    s32 what = folder_bytes(f, FOLDER_AT, sizeof *f);
    if (what != 0) return what;
    if (f->magic != FOLDER_MAGIC) return CARD_DAMAGED_2;
    return check_sum((u8 *)f, sizeof *f - 4) == f->sum ? 0 : CARD_DAMAGED;
}
s32 folder_count(const VideoFolder *f) {
    u8 there[100]; s32 n = 0;
    mem_fill(there, 0, 100);
    for (s32 i = 0; i < f->pieces; i++) if (f->owner[i] != NOBODY) there[f->owner[i]] = 1;
    for (int i = 0; i < 100; i++) n += there[i] == 1;
    return n;
}
s32 folder_write(VideoFolder *f) {
    char title[80]; s32 what, n;
    f->magic = FOLDER_MAGIC; f->sum = check_sum((u8 *)f, sizeof *f - 4);
    what = card_file_write(memory_card, VIDEO_FILE, f, FOLDER_AT, sizeof *f);
    if (what != 0) return what;
    n = folder_count(f); text_copy(title, video_title);
    title[45] += (char)(n / 100); title[47] += (char)(n % 100 / 10); title[49] += (char)(n % 10);
    return card_file_title(memory_card, VIDEO_FILE, title);
}
s32 piece_read(void *to, s32 n) { return folder_bytes(to, n * PIECE + PIECES_AT, PIECE); }
s32 piece_write(const void *data, s32 n) { return card_file_write(memory_card, VIDEO_FILE, data, n * PIECE + PIECES_AT, PIECE); }
void folder_forget(VideoFolder *f, s32 video) {
    for (s32 i = 0; i < f->pieces; i++) if (f->owner[i] == video) { f->owner[i] = NOBODY; f->free += PIECE; f->used -= PIECE; }
}
s32 folder_file_create(s32 blocks) { return card_file_create(video_room, memory_card, VIDEO_FILE, 17, blocks, video_title, video_icon_colours, video_icon); }
void folder_start(VideoFolder *f, s32 blocks) {
    f->free = blocks * BLOCK - PIECES_AT; f->used = 0; f->pieces = f->free / PIECE; f->blocks = blocks;
    mem_fill(f->owner, NOBODY, sizeof f->owner);
}
s32 folder_is_missing(void) { return card_file_missing(memory_card, VIDEO_FILE); }
s32 folder_create(s32 blocks) {
    VideoFolder f; s32 what = folder_file_create(blocks);
    if (what != 0) return what;
    folder_start(&f, blocks); return folder_write(&f);
}
s32 folder_delete(void) { return card_file_delete(memory_card, VIDEO_FILE); }
/* Reads the whole file into room, makes a new one and puts the videos back without gaps. progress(blocks left, blocks in all) may be 0 */
s32 folder_resize(u8 *room, s32 blocks, Progress progress) {
    VideoFolder f; const VideoFolder *was = (const VideoFolder *)(room + FOLDER_AT); s32 what = folder_read(&f), all, left, written = 0, n = 0;
    if (what != 0) return what;
    if (blocks * BLOCK - PIECES_AT < f.used) return CARD_NO_VIDEO_ROOM;
    left = all = f.blocks + (f.used >> 13) + 1;
    if (progress) call_two(progress, left, all);
    for (s32 i = 0; i < f.blocks; i++) {
        if ((what = card_file_read(memory_card, VIDEO_FILE, room + i * BLOCK, i * BLOCK, BLOCK)) != 0) return what;
        left--; if (progress) call_two(progress, left, all);
    }
    if ((what = folder_delete()) != 0) return what;
    if ((what = folder_file_create(blocks)) != 0) return what;
    folder_start(&f, blocks);
    for (s32 i = 0; i < was->pieces; i++) {
        if (was->owner[i] == NOBODY) continue;
        f.owner[n] = was->owner[i]; piece_write(room + PIECES_AT + i * PIECE, n);
        n++; f.free -= PIECE; f.used += PIECE; written += PIECE;
        if (written >= BLOCK) { written -= BLOCK; left--; if (progress) call_two(progress, left, all); }
    }
    if (progress) call_two(progress, 0, all);
    return folder_write(&f);
}
s32 video_list_read(VideoList *l) {
    VideoFolder f; union { Video v; u8 all[PIECE]; } first; s32 what = folder_read(&f);
    if (what != 0) return what;
    l->blocks = f.blocks; l->free = f.free; l->count = 0; l->used = f.used;
    for (s32 i = 0; i < 100; i++) {
        VideoEntry *e = &l->entry[i]; s32 at = 0;
        while (at < f.pieces && f.owner[at] != i) at++;
        if (at >= f.pieces) { e->pieces = 0; continue; }
        if ((what = piece_read(&first, at)) != 0) return what;
        if (first.v.magic != VIDEO_MAGIC) { e->pieces = -1; continue; }
        e->pieces = first.v.pieces; e->track = first.v.track; e->vehicle = first.v.vehicle; e->kind = first.v.kind; e->flags = first.v.flags;
        e->time = first.v.time; e->frames = first.v.frames; e->size = first.v.size; memory_copy(e->name, first.v.name, 16); l->count++;
    }
    return 0;
}
s32 video_read(Video *v, s32 n) {
    VideoFolder f; u8 *to = (u8 *)v; s32 what = folder_read(&f);
    if (what != 0) return what;
    for (s32 i = 0; i < f.pieces; i++) if (f.owner[i] == n) { what = piece_read(to, i); to += PIECE; if (what != 0) return what; }
    if (to == (u8 *)v) return CARD_FAILED;
    if (v->magic != VIDEO_MAGIC) return CARD_DAMAGED_2;
    return check_sum((u8 *)&v->pieces, v->pieces * PIECE - 8) == v->sum ? 0 : CARD_DAMAGED;
}
s32 video_write(Video *v, s32 n) {
    VideoFolder f; const u8 *from = (const u8 *)v; s32 left, what = folder_read(&f);
    if (what != 0) return what;
    folder_forget(&f, n);
    if ((what = folder_write(&f)) != 0) return what;
    v->magic = VIDEO_MAGIC; v->pieces = VIDEO_PIECES(v); v->sum = check_sum((u8 *)&v->pieces, v->pieces * PIECE - 8);
    if (f.free < v->pieces * PIECE) return CARD_NO_VIDEO_ROOM;
    left = v->pieces;
    for (s32 i = 0; i < f.pieces && left; i++) {
        if (f.owner[i] != NOBODY) continue;
        what = piece_write(from, i); from += PIECE; if (what != 0) return what;
        f.owner[i] = (u8)n; f.free -= PIECE; f.used += PIECE; left--;
    }
    return folder_write(&f);
}
s32 video_erase(s32 n) { VideoFolder f; s32 what = folder_read(&f); if (what != 0) return what; folder_forget(&f, n); return folder_write(&f); }
