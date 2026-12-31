/* Saved races: choosing, naming, saving and loading them, and the replay theater. */
#include <stdio.h>
#include "game.h"
#include "callback.h"
#define COLOURS (&menu_colours)
#define KEEP_IN "\nKeep Memory card inserted."
static u32 wave(void) { return colour_wave(COLOURS->wave_a, COLOURS->wave_b); }
static s32 usable(s32 what) { return what == 0 || what == CARD_CHANGED; }

/* ---- how many blocks for the video folder ---- */
void blocks_draw(BlocksQuestion *q) {
    char words[160];
    text_style(16); set_shade(COLOURS->normal); text_centred(160, 40, "Input number of blocks\nto save Video Folder.\n");
    sprintf(words, "Maximum %d block%s available.\n\nNOTE:\nDigital: 2 blocks to save about 25 videos.\nAnalog: 2 blocks to save about 2 videos.", q->most, q->most == 1 ? "" : "s");
    text_centred(160, 80, words);
    sprintf(words, "%c %d %c", q->chosen >= 2 ? 23 : 11, q->chosen, q->chosen < q->most ? 22 : 11);
    set_shade(wave()); text_centred(160, 180, words);
    text_style(1); set_shade(0xffffff); text_centred(160, 204, "Press START to delete useless file(s)."); text_centred(160, 220, ok_cancel_keys);
    menu_back_draw();
}
s32 blocks_step(BlocksQuestion *q, u32 first, u32 second) {
    u32 pressed = first | second;
    if (!card_is_there(&q->card)) return -1;
    if (pressed & (PAD_DOWN | PAD_LEFT) && q->chosen >= 2) q->chosen--;
    if (pressed & (PAD_UP | PAD_RIGHT) && q->chosen < q->most) q->chosen++;
    if (pressed & PAD_OK) return 0;
    if (pressed & PAD_CANCEL) return -1;
    return pressed & PAD_START ? -2 : 1;
}
/* Returns 0, -1 when cancelled, or what is wrong with the card. in_use: blocks the folder has already */
s32 blocks_ask(s32 first, s32 in_use, s32 *blocks) {
    BlocksQuestion q; s32 what;
    card_watch(&q.card, memory_card);
    for (;;) {
        if ((what = card_state(memory_card)) != 0) return what;
        q.most = (s16)(card_blocks_free(memory_card) + in_use); q.chosen = (s16)first;
        what = menu_loop(MENU_ONE, &q, (MenuStep)blocks_step, (MenuDraw)blocks_draw);
        if (what == 0) { *blocks = q.chosen; return 0; }
        if (what == -1) return -1;
        if ((what = card_files_delete(memory_card)) != 0) return what;
    }
}

/* ---- which videos can be chosen ---- */
s32 any_place(const VideoEntry *e) { (void)e; return 1; }
s32 any_video(const VideoEntry *e) { return e->pieces > 0; }
s32 ghost_video(const VideoEntry *e) { return e->pieces > 0 && ghost_wanted_track == e->track && e->kind == KIND_TIME; }
#ifdef GP_R
enum { OF_R = 1 };
#else
enum { OF_R = 0 };
#endif
s32 race_video(const VideoEntry *e) { return e->pieces > 0 && (e->track == 10 || e->track == 11) == OF_R; }       /* 10 and 11: from Grand Prix R */

/* ---- the video folder: making, enlarging, deleting in it ---- */
/* Makes sure there is one. ask: first ask if it is wanted. Returns 0, -1 when cancelled, or what is wrong with the card */
s32 folder_make(s32 ask) {
    s32 what = card_state(memory_card), room, blocks; char words[128];
    if (what == CARD_UNFORMATTED) {
        if (card_ask_format() == 1) return -1;
        card_tell_format();
        if ((what = card_format(memory_card)) != 0) return what;
    } else if (!usable(what)) return what;
    if (folder_is_missing() == 0) return 0;
    if (ask && dialog_2_card("CONFIRM", "No Video Folder.\nDo you want to create it now?", "Yes", "No", 1, 1, -1) == 1) return -1;
    for (;;) {
        if ((what = card_state(memory_card)) != 0) return what;
        if ((room = card_blocks_free(memory_card)) != 0) break;
        sprintf(words, "Memory card in\nMemory card slot %d is full.\nDelete some files to continue.", (int)memory_card + 1);
        if (dialog_2_card("CONFIRM", words, "Delete", "Cancel", 1, 1, -1) == 1) return -1;
        if ((what = card_files_delete(memory_card)) != 0) return what;
    }
    if ((what = blocks_ask(room >= 2 ? 2 : 1, 0, &blocks)) != 0) return what;
    dialog_show("WARNING", "Creating Video Folder..." KEEP_IN, 0);
    return folder_create(blocks);
}
s32 videos_delete(void) {
    VideoList l; s32 what, n;
    do {
        if ((what = video_list_read(&l)) != 0) return what;
        if ((n = video_choose(CHOOSE_DELETE, &l, any_video)) < 0) return -1;
        if (dialog_2("CONFIRM", "Your video will be lost.\n", "Delete", "Cancel", 1, -1) == 1) return -1;
        if ((what = video_erase(n)) != 0) return what;
    } while (dialog_2("CONFIRM", "Video Deleted.\n", "Ok", "Delete More", 0, -1) == 1);
    return 0;
}
/* A bar that fills over the message that is on the screen */
void folder_progress(s32 left, s32 all) {
    u32 *bar = packet_next; s32 x = (all - left) * 128 / all + 96;       /* drawn at once, so the room (11 words) is free again right after */
    screen_both_draw();
    bar[0] = 0x0affffff;
    bar[1] = 0x28000000 | COLOURS->off; bar[2] = 0x8c0060; bar[3] = 0x960060; bar[4] = 0x8c00e0; bar[5] = 0x9600e0;
    bar[6] = 0x28000000 | COLOURS->normal; bar[7] = 0x8c0060; bar[8] = 0x960060; bar[9] = 0x8c0000u | (u32)x; bar[10] = 0x960000u | (u32)x;
    wait_picture(); packets_send(bar); drawing_wait();
}
s32 folder_enlarge(void) {
    VideoList l; s32 what, blocks;
    if (dialog_2_card("CONFIRM", "Resizing is dangerous.\n\n- W A R N I N G -\nResizing will take a few minutes." KEEP_IN "\nwhile Resizing.", "Resize", "Cancel", 1, 1, -1) == 1) return -1;
    card_blocks_free(memory_card);
    if ((what = video_list_read(&l)) != 0) return what;
    if ((what = blocks_ask(l.blocks, l.blocks, &blocks)) != 0) return what;
    if (blocks < 0 || blocks == l.blocks) return -1;
    sounds_stop();
    dialog_show("WARNING", "Resizing Video Folder..." KEEP_IN "\n", 0);
    what = folder_resize(big_room, blocks, folder_progress);
    music_play(MUSIC_MENU);
    if (what == 0) dialog_1("CONFIRM", "Resizing has been completed.\n", "Ok", -1);
    return what;
}

/* ---- saving and loading one ---- */
void video_tell_saving(void) { dialog_show("WARNING", "Saving Video..." KEEP_IN, 0); }
void video_tell_loading(void) { dialog_show("WARNING", "Loading Video..." KEEP_IN, 0); }
void video_tell_no_folder(void) { dialog_1("CONFIRM", "No Video Folder.\nInsert another Memory card or\nCreate Video Folder and try again.", "Ok", -1); }
static void trouble(s32 what) { card_problem(what, memory_card); }
/* Offers the race that was just run. When there is no room it can only be made now: saving is then chosen again */
void video_save_run(void) {
    enum { ENLARGE, DELETE, CANCEL };
    VideoList l; Video *v; s32 what, needed, place; char words[256];
    memory_card = 0;
    if (!(v = video_get(0))) return;
    needed = VIDEO_PIECES(v) * 128;
    what = folder_make(1);
    if (what == -1) return;
    if (what != 0 || (what = video_list_read(&l)) != 0) { trouble(what); return; }
    if (l.free < needed) {
        if (l.blocks < 15 && l.count != 0) {
            sprintf(words, "No space for the Video.\n%d bytes required.\n%d bytes free.\n\nResize to enlarge Video Folder or\nDelete some Videos to continue.\nNOTE: 1 block = 8192 bytes.", (int)needed, (int)l.free);
            what = dialog_3_card("CONFIRM", words, "Enlarge", "Delete", "Cancel", 2, 2, -1);
        } else if (l.blocks < 15) {
            sprintf(words, "No space for the Video.\n%d bytes required.\n%d bytes free.\n\nResize to enlarge Video Folder\nto continue.\nNOTE: 1 block = 8192 bytes.", (int)needed, (int)l.free);
            what = dialog_2_card("CONFIRM", words, "Enlarge", "Cancel", 1, 1, -1) == 1 ? CANCEL : ENLARGE;
        } else {
            sprintf(words, "No space for the Video.\n%d bytes required.\n%d bytes free.\n\nDelete some Videos to continue.", (int)needed, (int)l.free);
            what = dialog_2_card("CONFIRM", words, "Delete", "Cancel", 1, 1, -1) == 0 ? DELETE : CANCEL;
        }
        if (what == ENLARGE) folder_enlarge(); else if (what == DELETE) videos_delete();
        return;
    }
    place = video_choose(CHOOSE_PLACE, &l, any_place);
    if (place < 0 || !name_edit(v->name)) return;
    video_tell_saving();
    if ((what = video_write(v, place)) != 0) trouble(what); else dialog_1("CONFIRM", "Video has been saved.", "Ok", -1);
}
/* A ghost for this track. Returns 0 when loaded */
s32 video_load_run(Video *v, s32 track, s32 from_disc) {
    VideoList l; s32 what, n;
    ghost_wanted_track = (s16)track;
    if (from_disc) {
        loading_show(); what = file_load(video_room, "video/data"); loading_hide(); music_play(MUSIC_RACE_MENU);
        if (what < 0) return CARD_FAILED;
        memory_card = -1;
    } else {
        memory_card = 0; what = card_state(0);
        if (!usable(what)) { trouble(what); return -1; }
        what = folder_is_missing();
        if (what == CARD_FAILED) { video_tell_no_folder(); return -1; }
        if (what != 0) { trouble(what); return -1; }
    }
    if ((what = video_list_read(&l)) != 0) { trouble(what); return -1; }
    if ((n = video_choose(CHOOSE_LOAD, &l, ghost_video)) < 0) return -1;
    video_tell_loading();
    if ((what = video_read(v, n)) != 0) { trouble(what); return -1; }
    dialog_1("CONFIRM", "Ghost loaded.", "Ok", -1); return 0;
}

/* ---- the replay theater ---- */
s32 video_show(s32 n) {
    Video *v = video_room; s32 what, track, kind, vehicle; u8 secret, view;
    video_tell_loading();
    if ((what = video_read(v, n)) != 0) return what;
    dialog_show("CONFIRM", "Video has been loaded.\nNow loading track...", 0);
    track = v->track; kind = v->kind; vehicle = v->vehicle;
    track_load(track_files[track], track, kind == KIND_TIME ? RACE_TIME : kind == KIND_FREE ? RACE_FREE : RACE_SINGLE);
    video_use(v, 0);
    secret = secret_vehicles; view = missile_view_on;
    secret_vehicles = (v->flags & 2) != 0; missile_view_on = (v->flags & 4) != 0;
    vehicle_load(vehicle);
    if (kind == KIND_TIME) do { laps_to_run = 3; race_level = LEVEL_HARD; items_on = 0; cars_tune(); time_line_up(vehicle, -1); } while (race_loop(RACE_TIME, RUN_REPLAY, track) == RAN_AGAIN);
    else if (kind == KIND_FREE) do { laps_to_run = 100; race_level = LEVEL_HARD; items_on = 1; best_lap_today = -1; cars_tune(); free_line_up(vehicle); } while (race_loop(RACE_FREE, RUN_REPLAY, track) == RAN_AGAIN);
    else do { laps_to_run = 3; race_level = kind; items_on = kind != LEVEL_PROFESSIONAL && kind != LEVEL_EXPERT; cars_tune(); race_line_up(vehicle); } while (race_loop(RACE_SINGLE, RUN_REPLAY, track) == RAN_AGAIN);
    secret_vehicles = secret; missile_view_on = view;
    menu_files_load(); music_play(MUSIC_MENU);
    return 0;
}
enum { SHOW, RENAME, COPY, DELETE, MAKE, ENLARGE, REMOVE };           /* the lines of its menu */
void theater_enable(s32 result, s32 on) { for (s32 i = 0; i < theater_menu.count; i++) if (theater_items[i].result == result) { theater_items[i].enabled = (s8)on; return; } }
void theater_disable_all(void) { for (s32 i = 0; i < theater_menu.count; i++) if (theater_items[i].result >= 0) theater_items[i].enabled = 0; }
void theater_look(void) {
    s32 what = folder_is_missing();
    if (what == 0) for (s32 i = SHOW; i <= REMOVE; i++) theater_enable(i, i != MAKE);
    else if (what == CARD_FAILED || what == CARD_UNFORMATTED) for (s32 i = SHOW; i <= REMOVE; i++) theater_enable(i, i == MAKE);
    else theater_disable_all();
}
s32 theater_step(Menu *m, u32 first, u32 second) {
    switch (m->card_asked) {
    case 0: if (card_ask(memory_card)) m->card_asked = 1; break;
    case 1:
        switch (card_answer()) {
        case 0: m->card_asked = 0; break;
        case 1: case 2: theater_disable_all(); m->card_asked = 0; break;
        case 3: m->card_asked = 2; break;                              /* another card */
        }
        break;
    case 2: theater_look(); m->card_asked = 0; break;
    }
    return menu_step(m, first, second);
}
static s32 theater_rename(void) {
    VideoList l; s32 what = video_list_read(&l), n;
    if (what != 0) return what;
    if ((n = video_choose(CHOOSE_NAME, &l, any_video)) < 0) return 0;
    video_tell_loading();
    if ((what = video_read(video_room, n)) != 0) return what;
    if (!name_edit(video_room->name)) return 0;
    video_tell_saving();
    if ((what = video_write(video_room, n)) == 0) dialog_1("CONFIRM", "Video title has been edited.", "Ok", -1);
    return what;
}
/* From the card in slot 2 to the one in slot 1 */
static s32 theater_copy(void) {
    VideoList l; s32 what, n;
    if (dialog_2_card("CONFIRM", "Copying from Memory card slot 2 to\nMemory card slot 1.\n\nInsert Memory Cards\nin the Memory card slots.", "Start", "Cancel", 1, 1, -1) == 1) return 0;
    memory_card = 0x10;
    if ((what = video_list_read(&l)) != 0) return what;
    if ((n = video_choose(CHOOSE_COPY, &l, any_video)) < 0) return 0;
    video_tell_loading();
    if ((what = video_read(video_room, n)) != 0) return what;
    memory_card = 0;
    if ((what = video_list_read(&l)) != 0) return what == CARD_UNFORMATTED ? CARD_FAILED : what;
    if ((n = video_choose(CHOOSE_PLACE, &l, any_place)) < 0) return 0;
    video_tell_saving();
    if ((what = video_write(video_room, n)) == 0) dialog_1("CONFIRM", "Video has been copied.", "Ok", -1);
    return what;
}
void theater_run(void) {
    VideoList l; s32 what, n;
    theater_menu.chosen = 1; theater_look();
    for (;;) {
        memory_card = 0; theater_menu.card_asked = 2;
        what = menu_run(MENU_ONE, &theater_menu, (MenuStep)theater_step, 0);
        switch (what) {
        case SHOW:                                                    /* with R1 held: from the videos on the disc */
            if (pad_held(menu_port) & 8) {
                loading_show(); what = file_load(video_room, "video/data"); loading_hide(); music_play(MUSIC_MENU);
                if (what < 0) { what = CARD_FAILED; break; }
                memory_card = -1;
            }
            if ((what = video_list_read(&l)) == 0 && (n = video_choose(CHOOSE_SHOW, &l, race_video)) >= 0) what = video_show(n);
            break;
        case RENAME: what = theater_rename(); break;
        case COPY: what = theater_copy(); break;
        case DELETE: what = videos_delete(); if (what == -1) what = 0; break;
        case MAKE: what = folder_make(0); if (what == 0 || what == -1) { theater_menu.chosen = 7; what = 0; } break;
        case ENLARGE: what = folder_enlarge(); if (what == -1) what = 0; break;
        case REMOVE: what = dialog_2_card("CONFIRM", "All your videos will be lost.\n", "Delete", "Cancel", 1, 1, -1) == 1 ? 0 : folder_delete(); break;
        case -1: return;
        }
        if (what == CARD_FAILED) video_tell_no_folder(); else if (what != 0) trouble(what);
    }
}

/* ---- the list of videos ---- */
enum { ROW = 32, ROOM = 128 };
void video_list_draw(VideoPicker *p) {
    char words[80]; const VideoList *l = p->list;
    text_style(18); set_shade(COLOURS->title); text_centred(160, 40, p->title);
    text_style(1); text_centred(160, 220, video_keys);
    sprintf(words, "%d file%s.  %d bytes used.  %d bytes free.", (int)l->count, l->count == 1 ? "" : "s", (int)l->used, (int)l->free);
    text_style(1); set_shade(COLOURS->title); text_centred(160, 200, words);
    menu_back_draw();
}
void video_list_lines(VideoPicker *p) {
    s32 i = p->scroll / ROW, y = i * ROW - p->scroll;
    for (; y < ROOM && i < p->count; i++, y += ROW) {
        s32 n = p->line[i], half, at; const VideoEntry *e = &p->list->entry[n]; char words[80], time[12]; const char *kind;
        text_style(16); set_shade(i == p->chosen ? wave() : COLOURS->normal);
        text_move(0, y + 16); number_3(n + 1); text_draw(": ");
        if (e->pieces <= 0) { text_draw("EMPTY"); continue; }
        memory_copy(words, e->name, 16); words[16] = 0;
        for (at = 15; at >= 0 && words[at] == ' '; at--) words[at] = 0;
        text_style(16);
        if (text_width(words) > 120) {                                 /* smaller letters; still too long: with dots */
            text_style(17);
            for (at = 15; text_width(words) > 120; at--) text_copy(&words[at], "...");
        }
        text_draw(words);
        text_style(16); text_move(160, y + 16);
        half = OF_R || e->track == 10 || e->track == 11 ? e->frames : e->frames * 2;       /* 1/60 seconds */
        number_3(half / 3600); letter_draw(':'); number_2_zero(half % 3600 / 60); letter_draw('.'); number_2_zero(half % 3600 % 60 / 2);
        text_style(17); sprintf(words, "%06dbytes", (int)(e->pieces << 7));
        for (at = 0; words[at] == '0'; at++) words[at] = 9;            /* a space as wide as a digit */
        text_draw(words);
        kind = e->kind == KIND_TIME ? "Time Attack" : e->kind == KIND_FREE ? "Free Run" : difficulty_names[e->kind];
        time_text(time, e->time);
        sprintf(words, "%s / %s / %s / %s", kind, short_vehicle_names[e->vehicle], track_names[e->track], time);
        text_style(1); text_centred(160, y + 28, words);
    }
}
s32 video_list_step(VideoPicker *p, u32 first, u32 second) {
    u32 pressed = first | second; s32 was = p->chosen, page = 0, end;
    if (memory_card >= 0 && !card_is_there(&p->card)) return -1;
    if (p->scroll < p->want) p->scroll += 4;
    if (p->scroll > p->want) p->scroll -= 4;
    if (pressed & PAD_UP) p->chosen--;
    else if (pressed & PAD_DOWN) p->chosen++;
    else if (pressed & PAD_LEFT) page = -4;
    else if (pressed & PAD_RIGHT) page = 4;
    p->chosen += page;
    if (p->chosen < 0) p->chosen = 0;
    if (p->chosen >= p->count) p->chosen = p->count - 1;
    if (p->chosen != was) play_sound(SOUND_MOVE);
    if (page) {
        end = p->count * ROW - ROOM; p->want += page * ROW;
        if (p->want > end) p->want = end;
        if (p->want < 0) p->want = 0;
        p->scroll = p->want;
    } else {
        if (p->want > p->chosen * ROW) p->want = p->chosen * ROW;
        if (p->want + ROOM - ROW < p->chosen * ROW) p->want = p->chosen * ROW - (ROOM - ROW);
    }
    if (pressed & PAD_OK) { play_sound(SOUND_OK); return 0; }
    if (pressed & PAD_CANCEL) { play_sound(SOUND_CANCEL); return -1; }
    return 1;
}
/* Returns the number of the video or place, or -1 */
s32 video_choose(s32 what_for, VideoList *l, VideoTest fits) {
    VideoPicker p;
    card_watch(&p.card, memory_card);
    p.what_for = what_for; p.list = l; p.chosen = p.scroll = p.want = p.count = 0; p.title = video_titles[what_for];
    for (s32 i = 0; i < 100; i++) if (call_test((s32 (*)(const void *))fits, &l->entry[i])) p.line[p.count++] = (u8)i;
    if (p.count == 0) { dialog_1("CONFIRM", "No videos to select.", "Ok", -1); return -1; }
    menu_part_set((MenuDraw)video_list_lines, 0, 50, 320, ROOM);
    if (menu_loop(MENU_ONE, &p, (MenuStep)video_list_step, (MenuDraw)video_list_draw) < 0) return -1;
    return p.line[p.chosen];
}

/* ---- the keyboard for a name ---- */
enum { KEY_LEFT = 23, KEY_RIGHT = 22, KEYS_ACROSS = 16, KEY_DONE = 96, NAME = 16 };
void key_frame_draw(s32 x, s32 y) {
    u32 colour = colour_wave(0xc0f0, 0x6078), *p = packet_alloc(9);
    p[0] = 0x05000000; p[1] = colour | 0x28000000;
    p[2] = (u32)y << 16 | (u32)x; p[3] = (u32)(y + 18) << 16 | (u32)x; p[4] = (u32)y << 16 | (u32)(x + 18); p[5] = (u32)(y + 18) << 16 | (u32)(x + 18);
    packet_put_here(p);
}
void name_draw(NameEditor *e) {
    char name[NAME + 1]; s32 x;
    text_style(18); set_shade(COLOURS->title); text_centred(160, 40, "Edit Video Title");
    text_style(16); set_shade(COLOURS->normal); text_begin();
    for (s32 i = 0; i < KEY_DONE; i++) {
        s32 across = i % KEYS_ACROSS * 18 + 22, down = i / KEYS_ACROSS * 16 + 100, letter = name_keys[i];
        if (!letter) continue;
        if (letter == '^') letter = '`';
        letter &= 0xff;
        text_place(across - (letter_width(letter) >> 1), down);
        if (i == e->key) { set_shade(wave()); letter_draw(letter); key_frame_draw(across - 8, down - 13); set_shade(COLOURS->normal); }
        else letter_draw(letter);
    }
    text_style(18); set_shade(e->key >= KEY_DONE ? wave() : COLOURS->normal); text_centred(160, 200, "Done");
    text_style(1); text_centred(160, 220, name_help);
    text_style(16); set_shade(COLOURS->normal);
    memory_copy(name, e->name, NAME); name[NAME] = 0;
    x = 160 - (text_width(name) >> 1); text_move(x, 70); text_draw(name);
    memory_copy(name, e->name, e->at); name[e->at] = 0;                /* two arrows show where the next letter goes */
    x += text_width(name); x -= letter_width(20) >> 1;
    set_shade(wave()); text_move(x, 56); letter_draw(20); text_move(x, 80); letter_draw(21);
    menu_back_still();
}
s32 name_step(NameEditor *e, u32 first, u32 second) {
    u32 pressed = first | second; s32 was_at = e->at, was_key = e->key;
    if (!card_is_there(&e->card)) return -1;
    if (pressed & 4 && e->at > 0) e->at--;                             /* L1, R1 */
    if (pressed & 8 && e->at < NAME) e->at++;
    if (pressed & PAD_LEFT && e->key >= 0) e->key = (e->key & 0xfff0) + ((e->key - 1) & 15);
    if (pressed & PAD_RIGHT && e->key >= 0) e->key = (e->key & 0xfff0) + ((e->key + 1) & 15);
    if (pressed & PAD_UP && e->key >> 4 > 0) e->key -= KEYS_ACROSS;
    if (pressed & PAD_DOWN && e->key >> 4 < 6) e->key += KEYS_ACROSS;
    if (pressed & PAD_OK) {
        s32 letter = name_keys[e->key];
        if (letter == -1) { play_sound(5); return 0; }
        if (letter == KEY_LEFT) { if (e->at > 0) e->at--; }
        else if (letter == KEY_RIGHT) { if (e->at < NAME) e->at++; }
        else if (e->at < NAME) { for (s32 i = NAME - 1; i > e->at; i--) e->name[i] = e->name[i - 1]; e->name[e->at++] = (char)letter; }
    }
    if (pressed & PAD_CANCEL) {
        if (name_keys[e->key] < 0) { play_sound(SOUND_CANCEL); return -1; }
        if (e->at > 0) { e->at--; for (s32 i = e->at; i < NAME - 1; i++) e->name[i] = e->name[i + 1]; e->name[NAME - 1] = ' '; }
    }
    if (e->at != was_at || e->key != was_key) play_sound(SOUND_MOVE);
    return 1;
}
/* Returns 0 when cancelled */
s32 name_edit(char *name) {
    NameEditor e;
    memory_copy(e.name, name, NAME); e.at = e.key = 0; card_watch(&e.card, memory_card);
    if (menu_loop(MENU_ONE, &e, (MenuStep)name_step, (MenuDraw)name_draw) < 0) return 0;
    memory_copy(name, e.name, NAME); return 1;
}
