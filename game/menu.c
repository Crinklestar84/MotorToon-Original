/* Menus: what they show and how the cursor moves. What runs them is in menu_loop.c. */
#include <stdio.h>
#include "game.h"
#include "callback.h"
#define TITLE_ITEM (-2)
#define FIRST_REPEAT 30                      /* a direction held down counts again after this, then after NEXT_REPEAT */
#define NEXT_REPEAT 8
#define COLOURS (&menu_colours)

/* ---- what is pressed ---- */
static u32 repeat(u32 fresh, u32 held, u32 button, u8 *left) {
    if (fresh & button) *left = FIRST_REPEAT;
    else if (held & button && --*left == 0) { *left = NEXT_REPEAT; fresh |= button; }
    return fresh;
}
void menu_pad_step(MenuPad *p, s32 port) {
    static const u32 direction[4] = { PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT };
    s32 kind = pad_kind(port), maker = pad_maker(port); u32 held;
    if (kind == PAD_CHANGING) { held = p->kind == PAD_CHANGING ? 0 : p->held; if (p->kind != PAD_CHANGING) text_buttons(p->kind == 2 && p->maker == 0x23); }
    else { held = pad_held(port); text_buttons(kind == 2 && maker == 0x23); }
    u32 fresh = ~p->held & held;
    for (int i = 0; i < 4; i++) fresh = repeat(fresh, held, direction[i], &p->left[i]);
    p->fresh = fresh; p->held = held; p->kind = (u8)kind; p->maker = (u8)maker;
}

/* ---- the background ---- */
/* Small pictures side by side, drifting in one of four ways */
void wallpaper_draw(void) {
    matrix_use(0x2000);
    for (s32 y = -64; y < 256; y += 64) for (s32 x = -64; x < 320; x += 64) picture_draw(wallpaper_x + x, wallpaper_y + y, &wallpaper);
    wallpaper_x = (wallpaper_x + wallpaper_ways[wallpaper_way][0]) & 63;
    wallpaper_y = (wallpaper_y + wallpaper_ways[wallpaper_way][1]) & 63;
    wallpaper_time = (wallpaper_time + 1) & 127;
    if (wallpaper_time == 0) wallpaper_way = (wallpaper_way + 1) & 3;
    matrix_use(0);
}
#ifdef GP_R                                 /* only the wallpaper */
void menu_things_draw(void) { }
void menu_shade_draw(void) { }
void menu_paper_draw(void) { wallpaper_draw(); }
#else
void menu_things_draw(void) {
    if (!menu_things_on) return;
    matrix_push(); matrix_move(0, 0, -768);
    for (s32 row = 0; row < 4; row++) for (s32 column = 0; column < 4; column++) {
        int other = (row * 2 - 6 + column * 2) & 2;
        matrix_push();
        matrix_move(-600 + column * 400, -420 + row * 280, 0);
        matrix_turn_y(other ? menu_things_turn : menu_things_turn_back); matrix_turn_x(-1136); matrix_turn_z(-2240);
        model_draw(models, menu_things[menu_things_kind][other >> 1], 0);
        matrix_pop();
    }
    matrix_pop();
    menu_things_turn = (menu_things_turn + 64) & 4095; menu_things_turn_back = (menu_things_turn_back - 64) & 4095;
    menu_things_time = (menu_things_time + 1) & 127;
    if (menu_things_time == 0) menu_things_kind = (menu_things_kind + 1) & 3;
}
void screen_shaded(u32 a, u32 b, u32 c, u32 d) {
    u32 *p = packet_alloc(9);
    p[0] = 0x08000000; p[1] = a | 0x38000000; p[2] = 0; p[3] = b; p[4] = 240 << 16; p[5] = c; p[6] = 320; p[7] = d; p[8] = 240 << 16 | 320;
    packet_put_last(p);
}
/* Red turns into green, green into blue, blue into red */
void rainbow_draw(void) {
    u32 r = rainbow_red, g = rainbow_green, b = rainbow_blue;
    screen_shaded(r | g << 8 | b << 16, b | r << 8 | g << 16, g | b << 8 | r << 16, r | g << 8 | b << 16);
    if (b == 0 && r > 0) { r--; g++; }
    if (r == 0 && g > 0) { g--; b++; }
    g &= 255; b &= 255;
    if (g == 0 && b > 0) { r++; b--; }
    rainbow_red = (u8)r; rainbow_green = (u8)g; rainbow_blue = (u8)b;
}
/* Makes the background darker or lighter toward two corners */
void menu_shade_draw(void) {
    if (!menu_shade_on) return;
    u32 mode = area_mode(), *p = packet_alloc(15);
    static const u32 shape[12] = { 0x32000000, 240 << 16 | 120, 0, 80 << 16 | 320, 0x808080, 240 << 16 | 320, 0x32000000, 200, 0, 160 << 16, 0x808080, 0 };
    p[0] = 0x0e000000; p[1] = (mode & ~0x19fu) | 0x40;
    for (int i = 0; i < 12; i++) p[2 + i] = shape[i];
    p[14] = mode;
    packet_put_last(p);
}
#endif
void screen_tint(u32 colour) {
    u32 mode = area_mode(), *p = packet_alloc(8);
    p[0] = 0x07000000; p[1] = (mode & ~0x19fu) | 0x40; p[2] = colour | 0x2a000000; p[3] = 0; p[4] = 240 << 16; p[5] = 320; p[6] = 240 << 16 | 320; p[7] = mode;
    packet_put_first(p);
}
enum { PAPER_RAINBOW = 32, PAPER_PICTURES = 33 };       /* below: a plain colour */
#ifndef GP_R
void menu_paper_draw(void) {
    if (menu_paper < PAPER_RAINBOW) area_clear(paper_colours[menu_paper]); else if (menu_paper < PAPER_PICTURES) rainbow_draw(); else wallpaper_draw();
}
#endif
#ifdef GP_R
void menu_paper_load(void) { picture_load(wallpaper_files[0]); picture_place(wallpaper_files[0], &wallpaper); }      /* there is only one */
#else
void menu_paper_load(void) {
    if (menu_paper < PAPER_PICTURES) return;
    const u32 *f = wallpaper_files[menu_paper - PAPER_PICTURES];
    picture_load(f); picture_place(f, &wallpaper);
}
#endif
void menu_back_still(void) { if (menu_paper != PAPER_RAINBOW) menu_shade_draw(); menu_paper_draw(); }
void menu_back_draw(void) { menu_things_draw(); menu_back_still(); }
void menu_colours_choose(void) { menu_colours = colour_sets[menu_colour_set]; }
static u32 wave(void) { return colour_wave(COLOURS->wave_a, COLOURS->wave_b); }

/* ---- a menu ---- */
/* On to the next line that can be chosen. Returns -1 when there is none in that direction */
static s32 menu_move(Menu *m, s32 way) {
    s32 at = m->chosen + way;
    for (s32 tries = 0; tries < m->count; tries++, at += way) {
        if (at < 0 || at >= m->count) { if (!m->goes_round) return -1; at = way > 0 ? 0 : m->count - 1; }
        if (m->items[at].enabled) { m->chosen = at; return 0; }
    }
    m->chosen = -1; return 0;
}
s32 menu_down(Menu *m) { return menu_move(m, 1); }
s32 menu_up(Menu *m) { return menu_move(m, -1); }

s16 menu_step(Menu *m, u32 first, u32 second) {
    u32 pressed = first | second;
    if (m->chosen >= 0 && !m->items[m->chosen].enabled && menu_down(m) < 0 && menu_up(m) < 0) m->chosen = -1;
    if (m->state == MENU_OPEN) {
        s32 was = m->chosen;
        if (pressed & PAD_UP) menu_up(m);
        if (pressed & PAD_DOWN) menu_down(m);
        if (!m->silent && m->chosen != was) play_sound(SOUND_MOVE);
    }
    if (pressed & menu_ok) { if (!m->silent && m->state != MENU_CHOSEN) play_sound(SOUND_OK); m->state = MENU_CHOSEN; }
    if (m->can_cancel && pressed & PAD_CANCEL) {
        if (m->state == MENU_CHOSEN) { m->state = MENU_OPEN; if (!m->silent) play_sound(SOUND_MOVE); }
        else { m->state = MENU_CANCELLED; if (!m->silent) play_sound(SOUND_CANCEL); }
    }
    return m->state;
}
static u32 item_colour(const Menu *m, s32 i) {
    const MenuItem *t = &m->items[i]; const MenuColours *c = m->colours;
    if (!t->enabled) return t->result == TITLE_ITEM ? c->title : c->off;
    if (m->state == MENU_OPEN || m->keeps_waving) return i == m->chosen ? colour_wave(c->wave_a, c->wave_b) : c->normal;
    return m->state == MENU_CHOSEN && i != m->chosen ? c->off : c->normal;
}
void menu_draw(Menu *m) {
    s32 x = 0, y = 0;
    for (s32 i = 0; i < m->count; i++) {
        const MenuItem *t = &m->items[i];
        text_style(t->style);
        if (t->align <= 2) { x = t->x - (t->align == 0 ? 0 : t->align == 1 ? text_width(t->text) : text_width(t->text) / 2); y = t->y; }
        text_move(x, y);
        set_shade(item_colour(m, i)); text_draw(t->text);
    }
    switch (m->back) {
    case BACK_COLOUR: area_clear(m->back_look.colour); break;
    case BACK_PICTURE: picture_draw(0, 0, m->back_look.image); break;
    case BACK_DRAWN: call_hook(m->back_look.draw); break;
    }
}

/* ---- a question with its answers side by side ---- */
void dialog_draw(Dialog *d) {
    u32 waving = wave();
    if (d->title) { text_style(18); set_shade(COLOURS->second); text_centred(160, 40, d->title); }
    if (d->text) { text_style(16); set_shade(COLOURS->normal); text_centred(160, d->text_y, d->text); }
    for (s32 i = 0; i < d->count; i++) { text_style(18); set_shade(i == d->chosen ? waving : COLOURS->normal); text_move(d->answers[i].x, 198); text_draw(d->answers[i].text); }
    if (d->count > 0) { text_style(1); text_centred(160, 220, ok_text); }
    menu_back_still();
}
s32 dialog_step(Dialog *d, u32 first, u32 second) {
    u32 pressed = first | second; s32 at = d->chosen;
    if (d->when_card_gone >= 0 && !card_is_there(&d->card)) { d->chosen = (u16)d->when_card_gone; return 0; }
    if (d->time >= 0 && d->time-- == 0) return 0;
    if (pressed & PAD_LEFT && at > 0) at--;
    if (pressed & PAD_RIGHT && at < d->count - 1) at++;
    if (at != d->chosen) { play_sound(SOUND_MOVE); d->chosen = (u16)at; }
    if (pressed & PAD_OK) { play_sound(SOUND_OK); return 0; }
    return 1;
}

/* ---- choosing a vehicle ---- */
static void turning_car(const Model *m, s32 x, s32 y, s32 z, s32 turn) { matrix_push(); matrix_move(x, y, z); matrix_turn_x(-800); matrix_turn_z(turn); model_draw(m, 0, 0); matrix_pop(); }
#ifdef GP_R
/* The body of one of the two cars, in one of its colours, and its four wheels */
void whole_car_draw(s32 type, s32 colours) {
    static const s16 wheels[2][4][3] = { { { 93, 145, 33 }, { -93, 145, 33 }, { 89, -145, 36 }, { -89, -145, 36 } }, { { 85, 147, 37 }, { -85, 147, 37 }, { 99, -146, 37 }, { -99, -146, 37 } } };
    int n = type != 9; Model *car = car_models[9 + n][0];
    model_draw(car, colours + 1, 0);
    for (int i = 0; i < 4; i++) { matrix_push(); matrix_move(wheels[n][i][0], wheels[n][i][1], wheels[n][i][2]); model_draw(car, 3 + i, 0); matrix_pop(); }
}
void vehicle_menu_draw(Menu *m) {
    menu_draw(m);
    s32 type = m->items[m->chosen].result;
    if (type >= 0) { matrix_push(); matrix_move(160, -100, -512); matrix_turn_x(-800); matrix_turn_z(vehicle_turn); whole_car_draw(type, 0); matrix_pop(); }
    vehicle_turn = (vehicle_turn + 32) & 4095;
}
void vehicles_enable(void) { }
#else
void vehicle_menu_draw(Menu *m) {
    menu_draw(m);
    s32 type = m->items[m->chosen].result;
    if (type >= 0) {
        const Model *car = car_models[type][0]; s32 turn = vehicle_turn;
        turning_car(car, 160, -100, -512, turn); turning_car(car, 0, 0, -1024, turn);
        turning_car(car, 512, -400, -1024, -turn); turning_car(car, 512, 300, -1024, -turn);
    }
    vehicle_turn = (vehicle_turn + 32) & 4095;
}
/* The last vehicles must be won first */
void vehicles_enable(void) { for (int i = 0; i < 3; i++) vehicle_items[6 + i].enabled = (s8)secret_vehicles; }
#endif
s32 vehicle_menu_step_2(Menu *m, u32 first, u32 second) {              /* two players on two consoles: the other one must agree */
    if (second & PAD_CANCEL) { play_sound(SOUND_CANCEL); other_agrees = other_agrees == 0 ? 1 : -1; }
    if (second & PAD_OK) { if (other_agrees != 0) play_sound(SOUND_OK); other_agrees = 0; }
    s32 state = menu_step(m, first, 0);
    if (state < 0 || other_agrees < 0) return -1;
    return state == 0 && other_agrees == 0 ? 0 : 1;
}

/* ---- choosing a track: a list that can be longer than the screen ---- */
#define LINE 16
void track_list_draw(TrackList *l) {
    text_style(18); set_shade(COLOURS->title); text_centred(160, 40, l->title);
    text_style(1); text_centred(160, 220, choose_text);
    s32 x = 160;
    if (l->chosen >= 0 && l->with_pictures) { picture_draw(170, 60, &track_pictures[track_choices[l->chosen].track]); x = 80; }
    text_style(0); set_shade(wave());
    if (l->want > 0) text_centred(x, 70, "\x15");
    if (l->want < l->count * LINE - 80) text_centred(x, 180, "\x14");
    menu_back_draw();
}
void track_list_lines(TrackList *l) {
    s32 i = l->scroll / LINE;
    for (s32 y = i * LINE - l->scroll; y < 80 && i < l->count; y += LINE, i++) {
        const TrackChoice *t = &track_choices[l->line[i]]; u32 colour = COLOURS->off;
        if (i == l->chosen) colour = l->is_open ? wave() : COLOURS->normal; else if (l->is_open && t->enabled > 0) colour = COLOURS->normal;
        text_style(16); set_shade(colour);
        if (l->with_pictures) { text_move(20, y + 15); text_draw(track_names[t->track]); } else text_centred(160, y + 15, track_names[t->track]);
    }
}
static void scroll_step(s32 *at, s32 want) { if (*at < want) *at += 2; if (*at > want) *at -= 2; }
static void scroll_to(s32 *want, s32 y, s32 room) { if (y < *want) *want = y; if (y > *want + room) *want = y - room; }
s32 track_list_step(TrackList *l, u32 first, u32 second) {
    u32 pressed = first | second;
    scroll_step(&l->scroll, l->want);
    if (pressed & PAD_UP && l->chosen > 0) { l->chosen--; play_sound(SOUND_MOVE); }
    if (pressed & PAD_DOWN && l->chosen < l->count - 1 && track_choices[l->line[l->chosen + 1]].enabled) { l->chosen++; play_sound(SOUND_MOVE); }
    if (l->chosen >= 0) scroll_to(&l->want, l->chosen * LINE, 64);
    l->is_open = 0;
    if (pressed & PAD_OK) { play_sound(SOUND_OK); return 0; }
    if (pressed & PAD_CANCEL) { play_sound(SOUND_CANCEL); return -1; }
    l->is_open = 1; return 1;
}

/* ---- options ---- */
void options_enable_card(s32 on) { for (int i = 0; i < OPTIONS; i++) if (options[i].result == OPTION_SAVE || options[i].result == OPTION_LOAD) options[i].enabled = (s8)on; }
s32 option_get(s32 n) {
    const Option *o = &options[n];
    return o->size == 1 ? *(const s8 *)o->value : o->size == 2 ? *(const s16 *)o->value : o->size == 4 ? *(const s32 *)o->value : 0;
}
void option_set(s32 n, s32 v) {
    const Option *o = &options[n];
    if (o->size == 1) *(s8 *)o->value = (s8)v; else if (o->size == 2) *(s16 *)o->value = (s16)v; else if (o->size == 4) *(s32 *)o->value = v;
}
void options_draw(OptionList *l) {
    text_style(18); set_shade(COLOURS->title); text_centred(160, 40, "OPTIONS");
    text_style(1); text_centred(160, 220, options_text);
    if (!l->changing) {
        text_style(0); set_shade(wave());
        if (l->want > 0) text_centred(160, 49, "\x15");
        if (l->want < l->count * LINE - 144) text_centred(160, 206, "\x14");
    }
    menu_back_draw();
}
enum { ARROW_LEFT = 23, ARROW_RIGHT = 22, NO_ARROW = 11 };
void options_lines(OptionList *l) {
    s32 i = l->scroll / LINE; char words[64];
    for (s32 y = i * LINE - l->scroll; y < 144 && i < l->count; y += LINE, i++) {
        const Option *o = &options[l->line[i]]; int here = i == l->chosen;
        if (o->result == TITLE_ITEM) { set_shade(COLOURS->title); text_style(1); text_centred(160, y + 13, o->text); continue; }
        set_shade(here ? (l->changing ? COLOURS->normal : wave()) : !l->changing && o->enabled > 0 ? COLOURS->normal : COLOURS->off);
        text_style(o->result == -1 ? 18 : 16);
        if (o->result != 0) { text_centred(160, y + 15, o->text); continue; }
        int left = NO_ARROW, right = NO_ARROW; s32 v; u32 colour = !l->changing || here ? COLOURS->normal : COLOURS->off;
        text_move(20, y + 13); text_draw(o->text);
        v = option_get(l->line[i]);
        if (here && l->changing == 1) { colour = wave(); if (v > o->least) left = ARROW_LEFT; if (v < o->most) right = ARROW_RIGHT; }
        set_shade(colour);
        if (o->names) sprintf(words, "%c %s %c", left, o->names[v], right);
        else sprintf(words, "%c %d %c", left, (int)(o->shown > 0 ? v * o->shown : o->shown < 0 ? v / -o->shown : v), right);
        text_centred(230, y + 15, words);
    }
}
static int can_choose(const OptionList *l, s32 i) { return options[l->line[i]].enabled > 0; }
static s32 options_choose(OptionList *l, u32 pressed) {
    s32 at = l->chosen, was = at;
    if (pressed & PAD_UP) while (at != 0) { l->chosen = --at; if (can_choose(l, at)) break; }
    if (pressed & PAD_DOWN || !can_choose(l, at)) while (at + 1 != l->count) { l->chosen = ++at; if (can_choose(l, at)) break; }
    if (at != was) play_sound(SOUND_MOVE);
    scroll_to(&l->want, l->chosen * LINE, 128);
    if (pressed & PAD_OK) {
        play_sound(SOUND_OK);
        if (options[l->line[l->chosen]].result != 0) return 0;
        l->changing = 1; l->before = option_get(l->line[l->chosen]);
        l->paper = menu_paper; l->colour_set = menu_colour_set; l->music = music_on;
    }
    if (pressed & PAD_CANCEL) { play_sound(SOUND_CANCEL); return -1; }
    return 1;
}
static void option_change(OptionList *l, u32 pressed) {
    s32 n = l->line[l->chosen]; const Option *o = &options[n];
    if (pressed & (PAD_LEFT | PAD_RIGHT)) {
        s32 v = option_get(n), by = pressed & PAD_LEFT ? -o->step : o->step;
        if (by && (pressed & PAD_LEFT ? v > o->least : v < o->most)) { v += by; play_sound(SOUND_MOVE); }
        option_set(n, v);
    } else if (pressed & PAD_OK) { l->changing = 0; play_sound(SOUND_OK); }
    else if (pressed & PAD_CANCEL) { l->changing = 0; option_set(n, l->before); play_sound(SOUND_CANCEL); }
    /* what can be seen or heard changes at once */
    if (l->paper != menu_paper) { l->paper = menu_paper; menu_paper_load(); }
    if (l->colour_set != menu_colour_set) { l->colour_set = menu_colour_set; menu_colours_choose(); }
    if (l->music != music_on) { l->music = music_on; if (music_on) music_play(MUSIC_MENU); else sounds_stop(); }
}
s32 options_step(OptionList *l, u32 first, u32 second) {
    if (l->card_asked == 0) { if (card_ask(0)) l->card_asked = 1; }
    else if (l->card_asked == 1) {
        s32 answer = card_answer();
        if (answer >= 0) { options_enable_card(answer == 0 || answer == 3); l->card_asked = 0; }
    }
    scroll_step(&l->scroll, l->want);
    if (!l->changing) return options_choose(l, first | second);
    option_change(l, first | second);
    return 1;
}

/* ---- the best times ---- */
void record_draw(const Record *r, s32 place, s32 y, s32 kind) {
    char name[4], time[16];
    for (int i = 0; i < 3; i++) name[i] = r->name[i];
    name[3] = 0; time_text(time, r->time);
    if (place > 0) { text_style(16); text_move(32, y); number_1(place); }
    text_style(16); text_move(52, y); text_draw(name);
    text_style(16); text_move(120, y); text_draw(time);
    text_style(1); text_move(200, y);
    if (kind == 0) { text_draw(short_vehicle_names[r->vehicle]); text_draw(" / "); text_draw(level_names[r->level]); } else text_draw(vehicle_names[r->vehicle]);
}
static void records_head(s32 y, const char *t) { text_style(1); set_shade(COLOURS->title); text_centred(160, y, t); }
void records_draw(RecordsPage *p) {
    static const char *const kinds[3] = { "Single Race", "Time Attack", "Free Run" }; char head[32];
    text_style(18); set_shade(COLOURS->title); text_centred(160, 40, "RECORDS");
    sprintf(head, "%s / %s", track_names[p->track], kinds[p->kind]);
    records_head(56, head);
    if (p->kind == 2) {
        records_head(84, "Lap Time Best 5"); set_shade(COLOURS->normal);
        for (s32 i = 0; i < 5; i++) record_draw(&free_run_records[p->track][i], i + 1, 100 + i * 16, 2);
    } else {
        const TrackRecords *t = p->kind == 1 ? &time_records[p->track] : &race_records[p->track];
        records_head(74, "3 Laps Total Time Best 5"); set_shade(COLOURS->normal);
        for (s32 i = 0; i < 5; i++) record_draw(&t->total[i], i + 1, 88 + i * 14, p->kind);
        records_head(162, "Fastest Lap"); set_shade(COLOURS->normal);
        record_draw(&t->lap, 1, 176, p->kind);
    }
    text_style(18); set_shade(wave()); text_centred(160, 200, "EXIT");
    text_style(1); text_centred(160, 220, records_text);
    menu_back_draw();
}
#ifdef GP_R                                 /* only time attack and free run; the two cars have a track number each */
enum { FIRST_KIND = 1, FIRST_TRACK = 10, LAST_TRACK = 11 };
#else
enum { FIRST_KIND = 0, FIRST_TRACK = 0 };
#define LAST_TRACK (open_tracks - 1)
#endif
s32 records_step(RecordsPage *p, u32 first, u32 second) {
    u32 pressed = first | second; int kind = p->kind, track = p->track;
    if (pressed & 8 && kind < 2) p->kind++;
    if (pressed & 4 && p->kind > FIRST_KIND) p->kind--;
    if (pressed & 2 && track < LAST_TRACK) p->track++;
    if (pressed & 1 && p->track > FIRST_TRACK) p->track--;
    if (kind != p->kind || track != p->track) play_sound(SOUND_MOVE);
    if (pressed & PAD_OK) { play_sound(SOUND_OK); return 0; }
    if (pressed & PAD_CANCEL) { play_sound(SOUND_CANCEL); return 0; }
    return 1;
}

/* ---- the picture before the menus ---- */
void title_draw(void *unused) {
    (void)unused;
    text_style(0); set_shade(colour_wave(0xebce87, 0x756743));
    text_at(12, 206, "Press any button"); text_at(50, 221, "to start.");
    picture_draw(0, 0, &title_picture);
}
s32 title_step(TitleState *t, u32 first, u32 second) {
    t->unk4 = (t->unk4 + 1) & 63; t->unk0 = (t->unk0 + 1) & 63;
    if (t->time == 0) return -1;
    t->time--;
    return (first | second) & 0xffff ? 0 : 1;
}
