/* Files on the memory cards. A card is named by its port: 0 slot 1, 16 slot 2. */
#include <stdio.h>
#include <string.h>
#include "game.h"
enum { BLOCK = 8192, CARD_ROOM = 15 * BLOCK, FILE_READ = 1, FILE_WRITE = 2, FILE_CREATE = 0x200 };
/* A try failed. After the last one: what is wrong with the card, or `else_say` when nothing seems to be. 0: try again */
static s32 give_up(s32 *tries, s32 port, s32 else_say) {
    s32 what;
    if (--*tries) return 0;
    what = card_state(port);
    return what == 0 || what == CARD_CHANGED ? else_say : what;
}

/* "bu00:" and the like */
char *card_device(char *to, s32 port) {
    to[0] = 'b'; to[1] = 'u'; to[2] = (char)((port >> 4 & 15) + '0'); to[3] = (char)((port & 15) + '0'); to[4] = ':'; to[5] = 0;
    return to;
}
/* The length of a text */
s32 text_length(const char *text) { s32 n = 0; while (text[n]) n++; return n; }
/* The full name of one of the game's own files: with the game's number in front */
char *card_file_name(char *to, s32 port, const char *name) {
    char *p = to + 5;
    card_device(to, port);
    for (s32 i = 0; i < card_prefix_length; i++) *p++ = card_prefix[i];
    while (*name) *p++ = *name++;
    *p = 0;
    return to;
}
s32 card_format(s32 port) {
    char device[8]; s32 tries = 5;
    card_device(device, port);
    while (device_format(device) < 0) if (--tries == 0) return CARD_ILLEGAL;
    card_was_bad = 0;
    return 0;
}
/* The first part of a file: "SC", kind of icon, blocks, title, icon. Returns its size */
s32 card_head_make(u8 *to, s32 icon, s32 blocks, const char *title, const u8 *colours, const u8 *pictures) {
    s32 size = (icon & 15) << 7;
    mem_fill(to, 0, size + 128);
    to[0] = 'S'; to[1] = 'C'; to[2] = (u8)icon; to[3] = (u8)blocks;
    memory_copy(to + 4, title, text_length(title)); memory_copy(to + 96, colours, 32);
    if (pictures) memory_copy(to + 128, pictures, size);
    return size + 128;
}
s32 card_file_create(void *room, s32 port, const char *name, s32 icon, s32 blocks, const char *title, const u8 *colours, const u8 *pictures) {
    char full[32]; s32 tries = 6, file, what;
    card_file_name(full, port, name);
    while ((file = file_open(full, (u32)blocks << 16 | FILE_CREATE)) < 0) if ((what = give_up(&tries, port, CARD_FULL)) != 0) return what;
    file_close(file);
    return card_file_write(port, name, room, 0, card_head_make(room, icon, blocks, title, colours, pictures));
}
s32 card_file_missing(s32 port, const char *name) {
    char full[32]; s32 tries = 5, file, what;
    card_file_name(full, port, name);
    while ((file = file_open(full, FILE_READ)) == -1) if ((what = give_up(&tries, port, CARD_FAILED)) != 0) return what;
    file_close(file); return 0;
}
static s32 delete_named(s32 port, const char *full) {
    s32 tries = 6, what;
    while (file_erase(full) != 1) if ((what = give_up(&tries, port, CARD_FAILED)) != 0) return what;
    return 0;
}
s32 card_file_delete(s32 port, const char *name) { char full[32]; return delete_named(port, card_file_name(full, port, name)); }
static s32 move(s32 port, const char *full, void *data, s32 at, s32 size, s32 how) {
    s32 tries = 5, file, what, done;
    for (;;) {
        while ((file = file_open(full, (u32)how)) < 0) if ((what = give_up(&tries, port, CARD_FAILED)) != 0) return what;
        file_seek(file, at, 0);
        done = how == FILE_READ ? file_read(file, data, size) : file_write(file, data, size);
        file_close(file);
        if (done == size) return 0;
        if (--tries == 0) return CARD_ILLEGAL;
    }
}
s32 card_file_read(s32 port, const char *name, void *to, s32 from, s32 size) { char full[32]; return move(port, card_file_name(full, port, name), to, from, size, FILE_READ); }
s32 card_file_write(s32 port, const char *name, const void *data, s32 to, s32 size) { char full[32]; return move(port, card_file_name(full, port, name), (void *)(size_t)data, to, size, FILE_WRITE); }
/* Changes the title only */
s32 card_file_title(s32 port, const char *name, const char *title) {
    u8 head[128]; s32 what = card_file_read(port, name, head, 0, 128);
    if (what != 0) return what;
    memory_copy(head + 4, title, text_length(title));
    return card_file_write(port, name, head, 0, 128);
}
s32 card_blocks_free(s32 port) {
    CardEntry e[15]; char all[8]; s32 n = 0, room = CARD_ROOM;
    strcat(card_device(all, port), "*");
    if (file_first(all, &e[0])) for (n = 1; n < 15 && file_next(&e[n]); n++) { }
    for (s32 i = 0; i < n; i++) room -= e[i].size;
    return room / BLOCK;
}

/* ---- the list of other games' files, to make room ---- */
s32 other_file_head(s32 port, const char *name, void *to) { char full[32]; return move(port, strcat(card_device(full, port), name), to, 0, 128, FILE_READ); }
s32 other_file_delete(s32 port, const char *name) { char full[32]; return delete_named(port, strcat(card_device(full, port), name)); }
/* From one way of numbering Japanese letters (JIS) to another (Shift JIS) */
u32 letter_shifted(u32 jis) {
    u32 high = jis >> 8 & 0xff, low = jis & 0xff;
    low += high & 1 ? low < 0x60 ? 0x1f : 0x20 : 0x7e;
    high = (high + (high < 0x5f ? 0xe1 : 0x161)) >> 1;
    return (high << 8 | (low & 0xff)) & 0xffff;
}
/* Titles can be in Japanese: they are drawn with the console's letters (16 x 15 dots, made half as wide) into a picture, line n of them */
void card_title_draw(CardFile *f, s32 n) {
    static const u16 shades[3] = { 0x8000, 0x4210, 0x7fff };
    u16 *room = (u16 *)video_room, *at = room; const u8 *text = (const u8 *)f->title;
    mem_fill(room, 0, 64 * 15 * 2);
    for (s32 count = 0; count < 32 && *text; count++) {
        u32 c = *text++; const u8 *dots;
        if ((c >= 0x81 && c < 0xa0) || (c >= 0xe0 && c < 0xfd)) c = c << 8 | *text++;
        else if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) c = letter_shifted(0x2300 | c);
        else c = 0x8140;                                               /* a space */
        dots = console_letter(c);
        if (dots == CONSOLE_LETTER_NONE) continue;
        for (s32 y = 0; y < 15; y++) for (s32 half = 0; half < 2; half++) {
            u32 line = *dots++, out = 0;
            for (s32 i = 0; i < 4; i++) { u32 two = line >> (6 - i * 2) & 3; out |= (two == 3 ? 2u : two ? 1u : 0u) << i * 4; }
            at[y * 64 + half] = (u16)out;
        }
        at += 2;
    }
    image_send(320, (s16)(n * 16 + 256), 64, 15, room); drawing_wait();
    mem_fill(room, 0, 32); for (int i = 0; i < 3; i++) room[i] = shades[i];
    image_send(320, (s16)(n + 496), 16, 1, room); drawing_wait();
    f->image.palette = (u16)((n + 496) << 6 | 320 >> 4); f->image.page = 0; f->image.u = 320; f->image.v = (s16)(n * 16 + 256); f->image.w = 256; f->image.h = 15;
}
s32 is_own_file(const char *name) {
    for (const char *own = "BASCUS-94355"; *own; own++, name++) if (*own != *name) return 0;
    return 1;
}
s32 card_files_read(s32 port, CardFiles *l) {
    CardEntry e[15]; u8 head[128]; char all[8]; s32 n = 0, own = 0, count = 0, what = card_state(port);
    if (what != 0) return what;
    strcat(card_device(all, port), "*");
    if (file_first(all, &e[0])) for (n = 1; n < 15 && file_next(&e[n]); n++) { }
    l->used = l->count = 0;
    for (s32 i = 0; i < n; i++) {
        CardFile *f = &l->file[count];
        if (is_own_file(e[i].name)) { own += e[i].size / BLOCK; continue; }
        memory_copy(f->name, e[i].name, 20); f->name[20] = 0;
        if ((what = other_file_head(port, f->name, head)) != 0) return what;
        memory_copy(f->title, head + 4, 64); f->title[64] = 0;
        f->blocks = (u8)(e[i].size / BLOCK); l->used += f->blocks;
        card_title_draw(f, count++);
    }
    l->count = count; l->free = 15 - own - l->used;
    return 0;
}
void card_files_draw(CardFiles *l) {
    char words[80];
    text_style(18); set_shade(menu_colours.title); text_centred(160, 40, "Select a file to delete.");
    text_style(1); text_centred(160, 220, file_keys);
    sprintf(words, "%d %s. %d %s used. %d %s free.", (int)l->count, l->count == 1 ? "file" : "files", (int)l->used, l->used == 1 ? "block" : "blocks", (int)l->free, l->free == 1 ? "block" : "blocks");
    text_style(1); set_shade(menu_colours.title); text_centred(160, 200, words);
    menu_back_still();
}
enum { ROW = 32, ROOM = 128 };
void card_files_lines(CardFiles *l) {
    s32 i = l->scroll / ROW, y = i * ROW - l->scroll;
    for (; y < ROOM && i < l->count; i++, y += ROW) {
        const CardFile *f = &l->file[i]; char words[24];
        u32 colour = i == l->chosen ? colour_wave(menu_colours.wave_a, menu_colours.wave_b) : menu_colours.normal;
        draw_picture(32, y + 1, &f->image, colour | 0x02000000);
        text_style(17); set_shade(colour); sprintf(words, "%d %s", f->blocks, f->blocks == 1 ? "block" : "blocks"); text_centred(160, y + 25, words);
    }
}
s32 card_files_step(CardFiles *l, u32 first, u32 second) {
    u32 pressed = first | second; s32 was = l->chosen;
    if (!card_is_there(&l->card)) return -1;
    if (l->scroll < l->want) l->scroll += 4;
    if (l->scroll > l->want) l->scroll -= 4;
    if (pressed & PAD_UP && l->chosen > 0) l->chosen--;
    if (pressed & PAD_DOWN && l->chosen < l->count - 1) l->chosen++;
    if (l->chosen != was) play_sound(SOUND_MOVE);
    if (l->want > l->chosen * ROW) l->want = l->chosen * ROW;
    if (l->want + ROOM - ROW < l->chosen * ROW) l->want = l->chosen * ROW - (ROOM - ROW);
    if (pressed & PAD_OK) { play_sound(SOUND_OK); return 0; }
    if (pressed & PAD_CANCEL) { play_sound(SOUND_CANCEL); return -1; }
    return 1;
}
s32 card_files_delete(s32 port) {
    CardFiles l; s32 chosen = 0, what;
    dialog_show("WARNING", "Scanning Memory card...\nKeep Memory card inserted.", 0);
    card_watch(&l.card, port);
    for (;;) {
        if ((what = card_files_read(port, &l)) != 0) return what;
        if (l.count == 0) { dialog_1("CONFIRM", "No files to delete.", "Ok", -1); return 0; }
        if (chosen >= l.count) chosen = l.count - 1;
        l.chosen = chosen; l.scroll = l.want = chosen * ROW;
        menu_part_set((MenuDraw)card_files_lines, 0, 50, 320, ROOM);
        if (menu_loop(MENU_ONE, &l, (MenuStep)card_files_step, (MenuDraw)card_files_draw) < 0) return 0;
        if (dialog_2_card("CONFIRM", "Your file will be lost.", "Delete", "Cancel", 1, 1, -1) == 1) continue;
        dialog_show("WARNING", "Deleting file...\nKeep Memory card inserted.", 0);
        if ((what = other_file_delete(port, l.file[l.chosen].name)) != 0) return what;
    }
}
