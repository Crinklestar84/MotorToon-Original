/* Tank Combat: everything around the battle: title, menus, the choice of tanks, results. Each state has a function that begins it and one for every picture. */
#include "tank.h"
/* `place` of words: x, y, how far they lie, 1 for the second kind of letters */
static const Vertex upright = { 0x400, 0, 0, 0 };
static void words(const char *text, s16 x, s16 y, s16 z, s16 kind) { Vertex at = { x, y, z, kind }; letters_draw(text, &at, &upright.x); }
static void words_fly(const char *text, s16 y, s16 z, s32 time) { Vertex at = { 0, y, z, 0 }; letters_fly(text, &at, &upright, time); }
static u32 new_of_both(void) { return linked ? (u16)pads_new | (u32)(u16)(pads_new >> 16) : (u16)pads_new; }
static void eye_set(s32 x, s32 y, s32 z) { view_places[0][0] = 0; view_places[0][1] = 0; view_places[0][2] = 0; view_offsets[0][0] = x; view_offsets[0][1] = y; view_offsets[0][2] = z; }
static void picture_done(void) { chance_step(); picture_end(); }
static void show_turn(void) { showing_turn = (showing_turn + 16) & 0xfff; view_turn_x(0); view_turn_y((s16)showing_turn); view_turn_z(0); }

/* ---- title and menu ---- */
void title_begin(void) { state_time = 300; game_state = S_TITLE; title_time = 0; choice_done = 0; words_fly("END", 0, 0x380, 10000); game_flags = 0; }
static void flying_thing(Kind *kind, Actor *list) {
    Actor *a = actor_new(kind, list);
    a->colour = (s32)(chance_next() & 0xffffff);
    a->at.x = (s16)(((chance_next() & 0x7ff) - 0x400) * 6); a->at.y = (s16)(((chance_next() & 0x7ff) - 0x400) * 4); a->at.z = -20000;
    a->picture = (s16)(chance_next() % 70);
    a->turn.x = chance_next() & 0xfff; a->turn.y = chance_next() & 0xfff; a->turn.z = chance_next() & 0xfff;
}
void title_step(void) {
    black_picture();
    if ((s16)--title_time < 0) { title_time = 4; flying_thing(&title_kinds[0], letters); }
    if (title_time & 1) flying_thing(&title_kinds[1], extras);
    if (pads_new & P_START) choice_done |= 1;
    if (choice_done & (linked ? 3 : 1)) game_state = S_CHOOSE_BEGIN;
    eye_set(-800, 200, 1500); camera_set(0);
    showing_turn = (showing_turn + 16) & 0xfff;
    actors_step(extras);
    view_turn_x(0); view_turn_y((s16)showing_turn); view_turn_z(0);
    actors_step(letters); actors_draw(letters);
    map_draw();
    picture_done();
}
void menu_begin(void) { field_clear(); state_time = 300; game_state = S_MENU; choice_done = 0; stage = test_menu; music_play(&musics[3]); game_flags = 0; }
void menu_step(void) {
    black_picture();
    u32 now = new_of_both();
    if (now & P_YES) { if (menu_row == 4) game_state = -1; if (menu_row == 0) game_state = S_CHOOSE_BEGIN; }
    if (now & P_UP) { sound_a = 16; menu_row--; }
    if (now & P_DOWN) { sound_a = 16; menu_row++; }
    if (menu_row < 0) menu_row = 4;
    if (menu_row > 4) menu_row = 0;
    if (now & P_NO) game_state = S_CONTROLS_BEGIN;
    if (now & P_YES) { ++*menu_rows[menu_row].value; sound_a = 16; }
    alone = linked ? 0 : 1;
    for (int i = 0; i < 5; i++) {
        const MenuRow *r = &menu_rows[i];
        if (*r->value < 0) *r->value = r->count - 1;
        if (*r->value > r->count - 1) *r->value = 0;
        words(r->text + *r->value * 32, 0, (s16)(0x40 - i * 0x99), 0x580, 0);
    }
    const MenuRow *r = &menu_rows[menu_row];
    words("@", (s16)-((s16)text_length(r->text + *r->value * 32) * 64 + 64), (s16)(0x40 - menu_row * 0x99), 0x580, 0);
    words(alone ? "1 PLAYER GAME" : "2 PLAYERS BATTLE", 0, 0x140, 0x580, 0);
    if (!link_there) { linked = 0; link_forget(); alone = 1; is_second = 0; }
    else if (!linked) { menu_two = 0; game_state = S_WAIT_BEGIN; }
    eye_set(-800, 200, 1500); camera_set(0); show_turn(); map_draw();
    picture_done();
}

/* ---- the other console ---- */
void wait_begin(void) {
    state_time = 300; game_state = S_WAIT; title_time = 0; choice_done = 0;
    words_fly("WAIT FOR", 0xc0, 0x380, 10000); words_fly("ANOTHER", 0, 0x380, 10000); words_fly("HOST", -0xc0, 0x380, 10000);
    game_flags = 0;
}
static void linked_begin(void) {
    frame_wait(2);
    is_second = link_draw_lots() != 0;
    frame_wait(2);
    pad_told = (u16)pad_read(1); link_send(pad_told);
    linked = 1; wins = 0; losses = 0; stage_first = 2; speed_level = 1; tank_first = 1; tank_second = 1;
    pads = 0; pads_changed = 0; pads_new = 0; pads_before = 0; unused_ab8 = 0; music_time = 0; pictures_done = 0; link_wait = 0;
    chance = 0x06812341;
    game_state = S_MENU_BEGIN;
}
void wait_step(void) {
    black_picture();
    if (pads_new & P_NO) { game_state = S_MENU_BEGIN; actors_step(letters); picture_done(); link_there = 0; link_step(); return; }
    unused_a38 = (s16)link_state();
    if (unused_a38 == 1) { linked_begin(); picture_end(); return; }
    actors_step(letters); picture_done(); link_step();
}
void link_error_begin(void) {
    if (link_lost) { chip_wait(0); picture_window_load(); chip_wait(0); }
    game_state = S_LINK_GONE; quit_row = 0; game_flags = 0; unused_bc0 = chance_next(); unused_be0 = chance_next(); state_time = 120; link_there = 0; is_second = 0;
}
void link_error_step(void) {
    black_picture();
    if ((s16)--state_time <= 0) game_state = S_MENU_BEGIN;
    words("LINK ERROR", 0, 0, 0x400, 0);
    picture_done();
}

/* ---- pause ---- */
void quit_begin(void) { game_state = S_QUIT; quit_row = 0; game_flags = 0; unused_bc0 = chance_next(); unused_be0 = chance_next(); }
void quit_step(void) {
    black_picture();
    u32 now = new_of_both();
    if (now & P_YES) { if (quit_row == 1) game_state = S_MENU_BEGIN; if (quit_row == 0) game_state = S_PLAY; }
    if (now & P_UP) { sound_a = 16; quit_row++; }
    if (now & P_DOWN) { sound_a = 16; quit_row--; }
    quit_row &= 1;
    words("CONTINUE", 0, 0x80, 0x400, 0); words("EXIT", 0, -0x80, 0x400, 0);
    if (quit_row == 0) words("@", -0x280, 0x80, 0x400, 0); else words("@", -0x180, -0x80, 0x400, 0);
    picture_done();
}

/* ---- the picture that explains the buttons ---- */
static const Box whole = { 0, 0, 640, 480 };
void controls_begin(void) {
    chip_wait(0); file_get(work_rooms[0], "t_man.tim"); image_send(&whole, work_rooms[0] + 5);
    game_state = S_CONTROLS; game_flags |= F_NO_CLEAR | F_NO_FRAME;
    chip_wait(0);
}
void controls_step(void) {
    picture_begin();
    if ((linked ? (u16)pads_new + (u16)(pads_new >> 16) : (u16)pads_new) & P_YES) {
        picture_done(); area_clear(&whole, 0, 0, 0);
        picture_begin(); picture_done();
        pads_new = 0; pads = 0;
        chip_wait(0); display_mask(0);
        game_state = S_MENU_BEGIN;
        picture_window_load();
        return;
    }
    picture_done();
}
void nothing_begin(void) { }
void nothing_step(void) { }

/* ---- the choice of a tank ---- */
void choose_begin(void) {
    field_clear(); state_time = 1200; game_state = S_CHOOSE; choice_done = 0;
    lives_first = stage_first + 1; lives_second = lives_first;
    words_fly("TANK SELECT", 0x100, 0x400, 10000);
}
/* what is shown of a tank can also be changed here: its kind, or in a test its speeds */
static void choose_alone(void) {
    if (pads_new & P_YES) game_state = S_STAGE_BEGIN;
    s32 was = tank_first; TankData *t = &tank_data[was];
    choice_f = t->fast; choice_b = t->shot; choice_c = t->turn; choice_a = t->drive; choice_d = t->high_shot; choice_e = t->missile;
    if (test_row < 0) test_row = 0;
    if (test_row > 0) test_row = 0;
    TestRow *r = &tank_rows[test_row];
    if (pads_new & P_LEFT) { *r->value -= r->step; sound_a = 16; }
    if (pads_new & P_RIGHT) { *r->value += r->step; sound_a = 16; }
    if (*r->value < 0) *r->value = r->count - 1;
    if (*r->value >= r->count) *r->value = 0;
    if (tank_first != was) return;
    t->turn = choice_c; t->drive = choice_a; t->shot = choice_b; t->high_shot = choice_d; t->missile = choice_e; t->fast = choice_f;
}
static void choose_linked(u32 second) {
    if (pads_new & P_YES) choice_done |= 1;
    if (second & P_YES) choice_done |= 2;
    if ((choice_done & 3) == 3) game_state = S_STAGE_BEGIN;
    if (!(choice_done & 1)) { if (pads_new & P_LEFT) { sound_a = 16; tank_first--; } if (pads_new & P_RIGHT) { sound_a = 16; tank_first++; } }
    if (!(choice_done & 2)) { if (second & P_LEFT) tank_second--; if (second & P_RIGHT) tank_second++; }
    if (tank_first > 4) tank_first = 0;
    if (tank_second > 4) tank_second = 0;
    if (tank_first < 0) tank_first = 4;
    if (tank_second < 0) tank_second = 4;
}
void choose_step(void) {
    black_picture();
    state_time--;
    game_flags |= F_BEGUN;
    u32 second = pads_new >> 16;
    if ((linked ? pads_new | second : pads_new) & P_NO) { game_state = S_MENU_BEGIN; return; }
    if (linked) choose_linked(second); else choose_alone();
    words(tank_names[tank_first], 0, 0x80, 0x400, 0);
    eye_set(0, 400, 1500); camera_set(0); show_turn(); model_add(&models[tank_first]);
    actors_step(letters);
    if (!(choice_done & 1)) {
        static const s16 left[2] = { 0x40, 200 }, right[2] = { 0x240, 200 };
        sprite_near(left, &pictures[35], 200, 16, 0); sprite_near(right, &pictures[36], 200, 16, 0);
    }
    map_draw();
    picture_done();
}

/* ---- the choice, or the name, of a stage ---- */
void stage_begin(void) {
    if (alone) { tank_second = stage % 5; tank_two->picture = (s16)tank_second; }
    field_clear(); state_time = 180; game_state = S_STAGE;
    stage_words[6] = (char)((stage + 1) % 10 + '0'); stage_words[5] = (char)((stage + 1) / 10 + '0');
    if (!linked) words_fly(stage_words, 0x100, 0x400, 32000);
    score_words[0] = (char)(wins / 10 + '0'); score_words[1] = (char)(wins % 10 + '0');
    score_words[6] = (char)(losses / 10 + '0'); score_words[7] = (char)(losses % 10 + '0');
    if (linked) words_fly(score_words, 0x100, 0x400, 32000);
    choice_done = 0;
}
void stage_step(void) {
    eye_set(0, 0, 1500);
    black_picture();
    u32 second = pads_new >> 16, now = new_of_both();
    state_time--;
    game_flags |= F_BEGUN;
    if (choice_done == 3) game_state = S_BEGIN;
    else if (linked) {
        if (now & P_LEFT) stage--;
        if (now & P_RIGHT) stage++;
        if (stage < 0) stage = 14;
        if (stage > 14) stage = 0;
        words("SELECT STAGE", 0, -0xe0, 0x400, 0);
        words(stage_number, 0, -0x180, 0x400, 0);
        stage_number[0] = (char)((stage + 1) / 10 + '0'); stage_number[1] = (char)((stage + 1) % 10 + '0');
        if (second & P_YES) choice_done |= 1;
        if (pads_new & P_YES) choice_done |= 2;
    } else if ((s16)state_time < 120 && now) game_state = S_BEGIN;
    eye_set(-800, 200, 1500); view_places[0][1] = 50;
    camera_set(0); show_turn(); model_add(&models[tank_first]);
    view_turns[0].x = 0; view_turns[0].y = 0; view_turns[0].z = 0;
    view_offsets[0][0] = 800; camera_set(0);
    view_turn_x(0); view_turn_y((s16)(-showing_turn & 0xfff)); view_turn_z(0); model_add(&models[tank_second]);
    actors_step(letters);
    map_draw();
    picture_done();
}

/* ---- results ---- */
void result_begin(void) {
    enum { DRAWN, WON, LOST };
    if (lives_first == 0 && lives_second == 0) outcome = linked ? DRAWN : LOST;
    else outcome = (is_second ? lives_second : lives_first) > 0 ? WON : LOST;
    field_clear(); music_stop();
    if (outcome == DRAWN) words_fly("DRAW GAME", 0, 0x300, 900);
    if (outcome == WON) { words_fly("YOU WON", 0, 0x300, 900); if (++wins > 99) wins = 99; }
    if (outcome == LOST) { words_fly("YOU LOST", 0, 0x300, 900); if (++losses > 99) losses = 99; }
    state_time = 1020; game_state = S_RESULT;
}
void result_step(void) {
    black_picture(); camera_set(0);
    eye_set(0, 400, 1500); view_turns[0].x = 0; view_turns[0].y = 0; view_turns[0].z = 0;
    showing_turn = (showing_turn + 16) & 0xfff;
    s16 left = (s16)--state_time;
    if ((((u16)pads_new | (u16)(pads_new >> 16)) && left < 960) || left < 0) {
        if (!alone) game_state = S_CHOOSE_BEGIN;
        else if (lives_first <= 0) game_state = S_OVER_BEGIN;
        else { game_state = S_STAGE_BEGIN; if (++stage > 14) stage = 0; }
    }
    actors_step(letters);
    view_turn_x(0); view_turn_y((s16)showing_turn); view_turn_z(0);
    map_draw();
    picture_done();
}
void over_begin(void) { field_clear(); state_time = 1020; game_state = S_OVER; words_fly("GAME OVER", 0, 0x280, 900); music_play(&musics[1]); }
void over_step(void) {
    black_picture();
    u32 now = (u16)pads_new | (u32)(u16)(pads_new >> 16);
    s16 left = (s16)--state_time;
    if (!(game_flags & F_BEGUN)) { game_flags |= F_BEGUN; sound_a = 1; }
    if (now || left < 0) game_state = S_MENU_BEGIN;
    eye_set(-800, 200, 1500); camera_set(0); show_turn();
    actors_step(letters);
    map_draw();
    picture_done();
}
