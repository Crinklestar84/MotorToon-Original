/* Runs the menus: one picture after the other until something is chosen. The messages about memory cards are here too. */
#include <stdio.h>
#include "game.h"
#include "callback.h"

/* ---- who uses the menu ---- */
static void pad_ready(s32 port) { if (pad_kind(port) == PAD_CHANGING) wait_picture(); }
static void pad_first(MenuPad *p, s32 port) { p->held = pad_held(port); p->kind = (u8)pad_kind(port); p->maker = (u8)pad_maker(port); }
void menu_pads_start(MenuPads *p, s32 who) {
    text_buttons(0);
    switch (who) {
    case MENU_ONE: pad_ready(menu_port); pad_first(&p->first, menu_port); p->second.fresh = 0; break;
    case MENU_BOTH: pad_ready(0); pad_first(&p->first, 0); pad_first(&p->second, 1); break;
    case MENU_LINKED:
        pad_ready(menu_port); wait_picture(); link_meet("MENUON");
        p->mine.fresh = 0; pad_first(&p->mine, menu_port);
        wait_picture(); link_send(p->mine.fresh);
    }
}
void menu_pads_step(MenuPads *p, s32 who) {
    switch (who) {
    case MENU_ONE: menu_pad_step(&p->first, menu_port); break;
    case MENU_BOTH: menu_pad_step(&p->second, 1); menu_pad_step(&p->first, 0); break;
    case MENU_LINKED: p->first.fresh = p->mine.fresh; p->second.fresh = link_receive(); menu_pad_step(&p->mine, menu_port); link_send(p->mine.fresh); break;
    }
}

/* ---- the loop ---- */
void menu_part_set(MenuDraw draw, s32 x, s32 y, s32 w, s32 h) { menu_part = draw; menu_part_box[0] = (s16)x; menu_part_box[1] = (s16)y; menu_part_box[2] = (s16)w; menu_part_box[3] = (s16)h; }
void menu_lens_set(s32 v) { menu_lens = v; }
void menu_farthest_set(s32 v) { menu_farthest = v; }
void menu_ok_set(u32 buttons) { menu_ok = buttons; }
static void sounds_go_on(void) { music_step(1); link_step(); sound_step(); }
s32 menu_loop(s32 who, void *state, MenuStep step, MenuDraw draw) {
    DrawArea screen, part; s32 going; int room = 0;
    MenuPads pads = { 0 };       /* the original leaves the repeat times unset: a direction held while a menu opens then counted again at some odd moment */
    if (!step || !draw) return -1;
    area_start(&screen, 512, 0, screen_box);
    area_screen(&screen, menu_lens, ONE, 0, menu_farthest); area_depth_set(&screen, 0);
    if (menu_part) { area_start(&part, 1, 0, menu_part_box); list_append((Linked *)&screen, (Linked *)&part); }      /* a part of the screen that hides what goes past its edges */
    menu_pads_start(&pads, who); screen_timing(1, 0);
    do {
        sounds_go_on(); menu_pads_step(&pads, who);
        packets_start(packet_room[room]); area_order_start(&screen);
        going = call_step(step, state, pads.first.fresh, pads.second.fresh);
        area_use(&screen); call_draw(draw, state);
        if (menu_part) { area_use(&part); call_draw(menu_part, state); }
        drawing_wait(); screen_swap(); area_send(&screen);
        room ^= 1;
        if (who == MENU_LINKED && link_state() != LINK_ON) going = -1;
    } while (going > 0);
    if (who == MENU_LINKED) link_meet("MENUOF");
    sounds_go_on(); drawing_wait(); screen_swap(); sounds_go_on();
    menu_part = 0; menu_lens = 900; menu_farthest = 4095; menu_ok = PAD_OK;
    return going;
}
/* Returns the number of what was chosen, or -1. Without step or draw: the ordinary ones */
s32 menu_run(s32 who, Menu *m, MenuStep step, MenuDraw draw) {
    s32 was = m->chosen;
    m->state = MENU_OPEN;
    if (menu_loop(who, m, step ? step : (MenuStep)menu_step, draw ? draw : (MenuDraw)menu_draw) < 0) { m->chosen = was; return -1; }
    return m->chosen < 0 ? -1 : m->items[m->chosen].result;
}
void screen_fill(u32 colour) {
    DrawArea a;
    area_start(&a, 1, 0, screen_box); screen_timing(1, 0); packets_start(packet_room[0]); area_order_start(&a);
    area_use(&a); area_clear(colour);
    drawing_wait(); screen_swap(); area_send(&a); screen_finish();
}

/* ---- a question ---- */
/* when_card_gone: the answer to give when the memory card is taken out, or -1; time: how long it stays, or -1 */
s32 dialog_run(const char *title, const char *text, const char *const *answers, s32 count, s32 first, s32 when_card_gone, s32 time) {
    Dialog d;
    mem_fill(&d, 0, sizeof d);
    d.title = title; d.text = text; d.count = (u16)count; d.when_card_gone = (s16)when_card_gone; d.time = time;
    d.chosen = (u16)((s16)count <= 0 || first < 0 ? 0 : first >= (s16)count ? count - 1 : first);
    if (when_card_gone >= 0) card_watch(&d.card, memory_card);
    if ((s16)count > 0) {
        s32 wide = ((s16)count - 1) * 16, x;
        text_style(18);
        for (s32 i = 0; i < (s16)count; i++) { d.answers[i].text = answers[i]; d.answers[i].width = (s16)text_width(answers[i]); wide += (u16)d.answers[i].width; }
        x = (320 - wide) >> 1;
        for (s32 i = 0; i < (s16)count; i++) { d.answers[i].x = (s16)x; x += (u16)d.answers[i].width + 16; }
    }
    if (text) d.text_y = (u16)((240 - text_height(text)) / 2);
    menu_loop(MENU_ONE, &d, (MenuStep)dialog_step, (MenuDraw)dialog_draw);
    return d.chosen;
}
void dialog_show(const char *title, const char *text, s32 time) { dialog_run(title, text, 0, 0, 0, -1, time); }
void dialog_1(const char *title, const char *text, const char *a, s32 time) { dialog_run(title, text, &a, 1, 0, -1, time); }
void dialog_1_card(const char *title, const char *text, const char *a, s32 time) { dialog_run(title, text, &a, 1, 0, 0, time); }
s32 dialog_2(const char *title, const char *text, const char *a, const char *b, s32 first, s32 time) { const char *all[2] = { a, b }; return dialog_run(title, text, all, 2, first, -1, time); }
s32 dialog_2_card(const char *title, const char *text, const char *a, const char *b, s32 first, s32 when_card_gone, s32 time) { const char *all[2] = { a, b }; return dialog_run(title, text, all, 2, first, when_card_gone, time); }
s32 dialog_3(const char *title, const char *text, const char *a, const char *b, const char *c, s32 first, s32 time) { const char *all[3] = { a, b, c }; return dialog_run(title, text, all, 3, first, -1, time); }
s32 dialog_3_card(const char *title, const char *text, const char *a, const char *b, const char *c, s32 first, s32 when_card_gone, s32 time) { const char *all[3] = { a, b, c }; return dialog_run(title, text, all, 3, first, when_card_gone, time); }

/* ---- memory card ---- */
void card_problem(s32 what, s32 port) {
    static const char *const about[4] = {
        "No Memory card in\nMemory card slot %d.\nCan't continue.\n\nIf you want to access the Memory card,\ninsert a Memory card and try again.",
        "Memory card in\nMemory card slot %d is illegal.", "Unformatted Memory card is in\nMemory card slot %d.",
        "Memory card in\nMemory card slot %d is full.\nInsert another Memory card or\nDelete some files and try again." };
    char words[160]; const char *text;
    switch (what) {
    case CARD_FAILED: text = "Access Failed."; break;
    case CARD_CHANGED: text = "Memory card has been changed."; break;
    case CARD_NONE: case CARD_ILLEGAL: case CARD_UNFORMATTED: case CARD_FULL: sprintf(words, about[what - CARD_NONE], (int)(port >> 4) + 1); text = words; break;
    case CARD_DAMAGED: case CARD_DAMAGED_2: text = "File is damaged."; break;
    case CARD_NO_VIDEO_ROOM: text = "No space to save video.\nResize video folder or\nDelete some videos and try again."; break;
    default: return;
    }
    dialog_1("CONFIRM", text, "Ok", -1);
}
s32 card_ask_format(void) { return dialog_2_card("CONFIRM", "Unformatted Memory card\nin Memory card slot 1.\nDo you want to Format it now?", "Yes", "No", 1, 1, -1); }
void card_tell_format(void) { dialog_show("WARNING", "Formatting Memory card...\nKeep Memory card inserted.", 0); }

/* ---- choosing a vehicle or a track ---- */
s32 vehicle_choose(const char *title) { vehicle_items[0].text = title; cars_unbend(); vehicles_enable(); return menu_run(MENU_ONE, &vehicle_menu, 0, (MenuDraw)vehicle_menu_draw); }
s32 vehicle_choose_linked(const char *title) {
    vehicle_items[0].text = title; cars_unbend(); other_agrees = 1; vehicles_enable();
    return menu_run(MENU_LINKED, &vehicle_menu, (MenuStep)vehicle_menu_step_2, (MenuDraw)vehicle_menu_draw);
}
s8 track_list_run(s32 who, const char *title, s32 with_pictures) {
    TrackList l;
    l.title = title; l.with_pictures = with_pictures; l.chosen = track_chosen; l.count = 0;
    for (s32 i = 0; i < open_tracks; i++) track_choices[i].enabled = 1;
    for (s32 i = 0; i < 10; i++) if (track_choices[i].enabled >= 0) l.line[l.count++] = (u8)i;
    l.scroll = l.want = l.chosen * 16 > 64 ? l.chosen * 16 - 64 : 0;
    menu_part_set((MenuDraw)track_list_lines, 0, 80, 320, 84);
    if (menu_loop(who, &l, (MenuStep)track_list_step, (MenuDraw)track_list_draw) < 0 || l.chosen < 0) return -1;
    track_chosen = l.chosen;
    return track_choices[l.line[l.chosen]].track;
}
s8 track_choose_linked(s32 leads, const char *title, s32 with_pictures) {
    if (leads) { wait_picture(); link_send((u32)track_chosen); } else track_chosen = (s32)link_receive();
    return track_list_run(MENU_LINKED, title, with_pictures);
}
s8 track_choose(const char *title) { return track_list_run(MENU_ONE, title, 1); }
s8 track_choose_plain(const char *title) { return track_list_run(MENU_ONE, title, 0); }
s8 track_choose_both(s32 leads, const char *title) { return track_choose_linked(leads, title, 1); }
s8 track_choose_both_plain(s32 leads, const char *title) { return track_choose_linked(leads, title, 0); }

void records_run(s32 track, s32 kind) { RecordsPage p = { (s8)track, (s8)kind }; menu_loop(MENU_ONE, &p, (MenuStep)records_step, (MenuDraw)records_draw); }

/* ---- the pictures of the menus ---- */
static u8 *next_file(u8 *p) { return p + 4 + *(const s32 *)p; }                       /* a file inside a file: its size first */
void menu_files_load(void) {
    u8 *p;
    if (is_screen_fine()) screen_fill(0);
    loading_show();
#ifdef GP_R
    p = load_room; file_load(p, "menu/data.R");
    wallpaper_files[0] = (u32 *)(p + 4);
    for (p = next_file(p); *(s32 *)p; p = next_file(p)) picture_load((u32 *)(p + 4));
#else
    p = load_room; file_load(p, "menu/data");
    for (int i = 0; i < 10; i++, p = next_file(p)) { u32 *f = (u32 *)(p + 4); picture_load(f); picture_place(f, &track_pictures[track_picture_order[i]]); }
    for (int i = 0; i < 51; i++, p = next_file(p)) wallpaper_files[i] = (u32 *)(p + 4);
#endif
    menu_paper_load(); menu_colours_choose();
    loading_hide();
}
void title_load(void) {
    u32 *f;
    loading_show();
    f = (u32 *)load_room; file_load(f, "title/data"); music_play(MUSIC_TITLE);
    picture_load(f + 1); picture_place(f + 1, &title_picture);
    loading_hide();
}
/* -1 when nobody pressed a button in time */
s32 title_run(void) {
    TitleState t = { 0, 0, 600 };
    title_load();
    return menu_loop(MENU_BOTH, &t, (MenuStep)title_step, (MenuDraw)title_draw) == 0 ? -1 : 0;
}

/* ---- saving and loading ---- */
/* by_itself: after a race, when that is wanted. Returns 0 when saved or not wanted, -1 after a problem */
s32 card_save(s32 by_itself, s32 something_new) {
    s32 what; char words[80];
    if (by_itself == 1 && (!something_new || !auto_save)) return 0;
    what = card_state(0);
    if (what == CARD_UNFORMATTED) {
        if (card_ask_format() == 1) return 0;
        card_tell_format(); what = card_format(0);
        if (what != 0) goto problem;
    } else if (what != 0 && what != CARD_CHANGED) goto problem;
    if (save_is_missing()) {
        if (dialog_2_card("CONFIRM", "No Motor Toon Grand Prix` file.\nDo you want to create it now?\nNOTE: It needs 1 Memory card block.", "Yes", "No", 1, 1, -1) == 1) return 0;
        for (;;) {
            dialog_show("WARNING", "Creating Motor Toon Grand Prix` file...\nKeep Memory card inserted.", 0);
            what = save_create();
            if (what != CARD_FULL) break;
            sprintf(words, "Memory card in\nMemory card slot %d is full.\nDelete some files to continue.", 1);
            if (dialog_2_card("CONFIRM", words, "Delete", "Cancel", 1, 1, -1) == 1) return 0;
            what = card_files_delete(0);
            if (what != 0) break;
        }
        if (what != 0) goto problem;
    }
    dialog_show("WARNING", by_itself ? "Auto saving Records and Settings...\nKeep Memory card inserted." : "Saving Records and Settings...\nKeep Memory card inserted.", 0);
    what = save_write();
    if (what == 0) {
        if (by_itself) { dialog_show("CONFIRM", "Auto save complete.", 30); screen_darken(16); }
        else dialog_1("CONFIRM", "Records and Settings\nhave been saved.", "Ok", -1);
        return 0;
    }
problem:
    card_problem(what, 0); return -1;
}
void card_load(void) {
    s32 what = card_state(0);
    if (what == 0 || what == CARD_CHANGED) {
        if (save_is_missing()) { dialog_1("CONFIRM", "No Motor Toon Grand Prix` File.", "Ok", -1); return; }
        dialog_show("WARNING", "Loading Records and Settings...\nKeep Memory card inserted.", 0);
        what = save_read();
        if (what == 0) { dialog_1("CONFIRM", "Records and Settings\nhave been loaded.", "Ok", -1); return; }
    }
    card_problem(what, 0);
}

/* ---- options ---- */
static void menu_looks(void) { menu_paper_load(); menu_colours_choose(); }
/* The pads' own secret: an ordinary pad in the first place, another kind in the second, and Select, L1, R1.. held in a certain way */
static int secret_pads(void) {
    return menu_port == 0 && pad_maker(0) == 0x41 && pad_maker(1) != 0 && pad_maker(1) != 0x41 && (pad_held(0) & 0x100) && !(pad_held(0) & 4) && (pad_held(0) & 8) && (pad_held(0) & 1) && !(pad_held(0) & 2);
}
static void pads_change(void) {
    if (secret_pads()) { pads_secret(); return; }
    s32 kind = pad_kind(menu_port);
    if (kind == PAD_CHANGING) { wait_picture(); kind = pad_kind(menu_port); }
    if (kind == 2) pads_analog(); else if (kind == 1) pads_buttons();
}
void options_run(void) {
    OptionList l; u8 shown[OPTIONS]; s32 n = 0;
    if ((pad_held(menu_port) & 15) == 15) all_options = 1;            /* the four shoulder buttons held: options that are hidden otherwise */
    if (all_options) for (int i = 0; i < OPTIONS; i++) if (options[i].enabled < 0) options[i].enabled = options[i].result == -2 ? 0 : 1;
    for (int i = 0; i < OPTIONS; i++) if (options[i].enabled >= 0) shown[n++] = (u8)i;
    l.chosen = l.changing = l.scroll = l.want = 0; l.line = shown; l.count = n; l.card_asked = 0;
    for (;;) {
        menu_part_set((MenuDraw)options_lines, 0, 50, 320, 148);
        s32 what = menu_loop(MENU_ONE, &l, (MenuStep)options_step, (MenuDraw)options_draw);
        if (what >= 0) what = options[shown[l.chosen]].result;
        switch (what) {
        case OPTION_RESET: if (dialog_2("WARNING", "All your changes will be lost.\n", "Ok", "Cancel", 1, -1) != 1) { settings_reset(0); menu_looks(); } break;
        case OPTION_PADS: pads_change(); music_play(MUSIC_MENU); break;
        case OPTION_SAVE: card_save(0, 0); l.card_asked = 0; break;
        case OPTION_LOAD: card_load(); menu_looks(); pads_custom_start(); if (!music_on) sounds_stop(); l.card_asked = 0; break;
        default: sounds_stop(); menu_looks(); return;
        }
    }
}

/* ---- the main menu ---- */
#ifdef GP_R
enum { THEATER = 3 };                        /* its line */
#else
enum { THEATER = 6 };
#endif
s32 main_menu_step(Menu *m, u32 first, u32 second) {
#ifndef GP_R
    m->items[5].enabled = link_state() == LINK_ON;
    if (link_state() == LINK_LOST) link_restart();
#endif
    if (m->card_asked == 0) { if (card_ask(0)) m->card_asked = 1; }
    else if (m->card_asked == 1) {
        s32 answer = card_answer();
        if (answer >= 0) { m->items[THEATER].enabled = answer == 0 || answer == 3; m->card_asked = 0; }
    }
    s32 state = menu_step(m, first, second);
    if (state == 0) { if (second & PAD_OK) menu_port = 1; if (first & PAD_OK) menu_port = 0; }      /* who chooses, plays */
    return state;
}
s32 main_menu_run(void) {
    s32 answer;
    menu_port = 0; main_items[THEATER].enabled = 0;
#ifndef GP_R
    main_items[5].enabled = 0;
#endif
    while (!card_ask(0)) { }
    answer = card_wait();
    if (answer == 0 || answer == 3) main_items[THEATER].enabled = 1;
    main_menu.card_asked = 0;
    return menu_run(MENU_BOTH, &main_menu, (MenuStep)main_menu_step, 0);
}
