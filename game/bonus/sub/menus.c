/* Submarine-X: the states of the game: title, dice, placing, the two attacks, the end, and the menu around them. */
#include "sub.h"
static const Box all = { 0, 0, 640, 480 };
static const Vertex upright = { 0x400, 0, 0, 0 };        /* letters */
static u32 either(void) { return linked ? pads_new | pads_new >> 16 : pads_new; }
static void waits(s32 count) { while (count-- > 0) frame_wait(3); }
void lists_begin(void) { actors_begin(); extras = list_new(); firsts = list_new(); seconds = list_new(); letters = list_new(); }
void state_begin(void) { pads = 0; view_begin(); }
static void words(const char *text, s16 y, s16 z, s32 time) { Vertex at = { 0, y, z, 0 }; letters_fly(text, &at, &upright, time); }
static void word_show(const char *text, s16 x, s16 y, s16 z) { Vertex at = { x, y, z, 0 }; letters_draw(text, &at, &upright); }

/* ---- a test of pictures and models by the makers; the game does not come here ---- */
void test_begin(void) {
    state_begin(); game_state = S_TEST; lists_begin();
    actors_begin(); firsts = list_new(); seconds = list_new(); extras = list_new(); letters = list_new();
}
void test_step(void) {
    static const s16 at[2] = { 200, 100 };
    picture_begin();
    if (halted) return;
    sea_draw(); mark_draw(10, (s16)(test_row * 8 + 32));
    if (pads_new & P_LEFT) --*test_rows[test_row];
    if (pads_new & P_RIGHT) ++*test_rows[test_row];
    if (pads_new & P_UP) test_row--;
    if (pads_new & P_DOWN) test_row++;
    if (pads_new & 0x80) sound_a = test_sound;
    if (pads_new & 0x20) music_play(&musics[test_music]);
    if (test_row < 0) test_row = 11;
    if (test_row >= 12) test_row = 0;
    if (pads_new & P_START) game_state = S_TITLE_BEGIN;
    sprite_near(at, &pictures[test_picture], 0x200);
    model_add(&models[test_model]);
    picture_end();
}

/* ---- the players put down their units ---- */
void place_begin(void) {
    Actor *a; Unit *u = units[0];
    lists_begin(); state_begin();
    game_state = S_PLACE; state_kept = S_PLACE;
    fields_clear();
    squares_first = 0; squares_second = 0; test_view = 0; placed_first = 0; placed_second = 0;
    if ((a = actor_new(&place_kind, firsts)) != 0) { a->second = 0; a->x = 4; a->y = 4; a->stock = units_each; }
    end_time = 30;
    players_placing = 1;
    if (!alone && (a = actor_new(&place_kind, seconds)) != 0) { a->second = 1; a->x = 4; a->y = 4; players_placing = 2; a->stock = units_each; }
    attack_x = 4; attack_y = 4; rival_x = 4; rival_y = 4;
    turn_time = 60; game_flags = 0;
    u->which = 0; u->x = (s16)test_x; u->y = (s16)test_y; u->turned = unit_kinds[0][0].turned; u->w = unit_kinds[0][0].w; u->h = unit_kinds[0][0].h; u->left = u->h * u->w;
    words("PUT YOUR UNITS", 0, 0x480, 90);
    music_play(&musics[0]);
}
void place_step(void) {
    picture_begin();
    if (halted) return;
    quit_look(); sea_draw();
    if (linked && game_flags & F_WAIT) word_show("WAIT", 0, 128, 0x480);
    if (players_placing == 0 && --turn_time < 0) {
        game_state = dice_first < dice_second ? S_RIVAL_BEGIN : S_ATTACK_BEGIN;
        if (alone) units_put_all();
        squares_first = (s16)squares_count(fields[0]); squares_second = (s16)squares_count(fields[1]);
    }
    actors_step(letters); actors_step(seconds); actors_step(firsts); actors_draw(firsts);
    units_draw(placed_first, units[0]);
    picture_end();
}

/* ---- the other one attacks ---- */
void rival_begin(void) {
    Actor *a;
    unused_df8 = 0; squares_first = (s16)squares_count(fields[0]);
    state_begin();
    a = actor_new(alone ? &computer_kind : &rival_kind, extras);
    game_state = S_RIVAL; state_kept = S_RIVAL; turn_time = 60; game_flags = 0;
    if (a) { a->second = 1; a->stock = shots_each; a->x = rival_x; a->y = rival_y; }
    words("RIVAL ATTACK", 128, 0x480, 90);
}
/* TURN END, until a button or a second has gone by */
static s32 turn_ended(u32 done, u32 buttons) {
    if (!(game_flags & done) || squares_first == 0 || squares_second == 0) return 0;
    word_show("TURN END", 0, 0, 1000);
    turn_time--;
    return (buttons & P_YES) || turn_time < 0;
}
static void list_step(Actor *list) { actors_step(list); actors_draw(list); }
void rival_step(void) {
    u32 buttons;
    picture_begin();
    if (halted) return;
    buttons = pads_new >> 16 | pads_new;
    quit_look(); end_look(); sea_draw();
    units_draw(placed_first, units[0]);
    if (turn_ended(F_RIVAL_DONE, buttons)) game_state = S_ATTACK_BEGIN;
    actors_step(letters); list_step(extras); list_step(firsts);
    picture_end();
}

/* ---- the player attacks ---- */
void attack_begin(void) {
    Actor *a;
    if (unused_d90 == 0) unused_d78 = shots_each;
    squares_second = (s16)squares_count(fields[1]);
    state_begin();
    game_state = S_ATTACK; state_kept = S_ATTACK; game_flags = 0; turn_time = 60;
    if ((a = actor_new(&attack_kind, extras)) != 0) { a->second = 0; a->stock = shots_each; a->x = attack_x; a->y = attack_y; }
    words("YOUR TURN", 128, 0x400, 60);
}
void attack_step(void) {
    u32 buttons;
    picture_begin();
    if (halted) return;
    quit_look(); buttons = pads_new | pads_new >> 16;
    end_look();
    if (cheat || game_flags & F_OVER) units_draw(placed_first, units[1]);
    sea_draw();
    if (turn_ended(F_ATTACK_DONE, buttons)) game_state = S_RIVAL_BEGIN;
    actors_step(letters); list_step(extras); list_step(seconds);
    picture_end();
}

/* when one side has nothing left: who has won, and then both fields in turn */
static void end_say(const char *what, s16 sound, const Music *m) {
    game_flags |= F_OVER;
    if ((u32)--end_time < 32) {                              /* not below 0 */
        s32 time = end_time == 0 ? 100000 : 100;
        if (!(end_time & 3)) { words("YOU ARE", 192, 0x300, time); words("THE", 0, 0x300, time); words(what, -192, 0x300, time); }
    }
    if (end_time == 0) { sound_d = sound; music_play(m); }
}
void end_look(void) {
    u32 buttons = pads_new | pads_new >> 16; s32 over = 0;
    if (squares_second == 0) { over = 1; end_say("WINNER", 4, &musics[1]); }
    if (squares_first == 0) { over = 1; end_say("LOSER", 5, &musics[2]); }
    if (end_time < -40) game_state = end_time & 0x40 ? S_RIVAL : S_ATTACK;
    if (!over) return;
    view_turns[0].y += 8; if (view_turns[0].x < -350) view_turns[0].x++;
    if ((buttons && end_time < -50) || end_time < -1000) { game_state = S_TITLE_BEGIN; music_stop(); }
}

/* ---- the title ---- */
void title_begin(void) { lists_begin(); game_state = S_TITLE; view_begin(); turns_done = 0; }
void title_step(void) {
    u32 buttons; Vertex at = { 0, 0, 0x400, 0 }; MenuRow *row;
    picture_begin(); background_set(0, 0, 0); waves_draw(16);
    buttons = either();
    if (buttons & P_YES) {
        if (menu_row == 0) { game_state = S_DICE_BEGIN; sound_a = 12; sound_b = 13; }
        if (menu_row == 2) game_state = -1;
    }
    unused_d58 += 8;
    alone = !linked;
    if (buttons & P_NO) game_state = S_RULES_BEGIN;
    if (buttons & P_YES) { ++*menu_rows[menu_row].value; sound_a = 11; }
    if (buttons & P_UP) { sound_a = 11; menu_row--; }
    if (buttons & P_DOWN) { sound_a = 11; menu_row++; }
    if (linked) alone = 0;
    if (menu_row < 0) menu_row = 2;
    if (menu_row > 2) menu_row = 0;
    alone &= 1; link_wanted &= 1;
    for (int i = 0; i < 3; i++, at.y -= 153) {
        row = &menu_rows[i];
        if (*row->value < 0) *row->value = (s16)(row->count - 1);
        if (row->count - 1 < *row->value) *row->value = 0;
        letters_draw(*row->value * 32 + row->text, &at, &upright);
    }
    row = &menu_rows[menu_row];
    at.x = (s16)-((s16)text_length(*row->value * 32 + row->text) * 64 + 64); at.y = (s16)(menu_row * -153);
    letters_draw("@", &at, &upright);
    at.x = 0; at.y = 320;
    letters_draw(alone ? "1 PLAYER GAME" : "2 PLAYERS BATTLE", &at, &upright);
    if (!link_wanted) { linked = 0; link_now = 0; link_greeted = 0; link_get = 0; link_put = 0; link_order[6] = 0; alone = 1; is_second = 0; }
    else if (!linked) { link_late = 0; game_state = S_WAIT_BEGIN; }
    picture_end();
}

/* ---- dice: the higher number begins ---- */
enum { D_FIRST = 1, D_SECOND = 2 };                       /* dice_flags: thrown */
void dice_begin(void) {
    game_state = S_DICE; dice_first = 5; dice_second = 5;
    dice_time = (s16)((chance_next() & 63) + 60); dice_flags = 0;
    words("PUSH BUTTON", 384, 0x300, 1000000);
    state_time = 0; view_begin();
}
void dice_step(void) {
    u32 other; char number[2] = { 0, 0 };
    picture_begin(); background_set(0, 0, 0); waves_draw(16);
    other = pads_new >> 16;
    if (dice_flags == (D_FIRST | D_SECOND)) {
        if (state_time == 0) words(dice_first == dice_second ? "DRAW" : dice_second < dice_first ? "WON" : "LOST", 128, 0x300, 90);
        if (++state_time > 120) {
            if (dice_first == dice_second) { state_time = 0; dice_flags = 0; }
            else { game_state = S_PLACE_BEGIN; sound_a = 12; sound_b = 13; }
        }
    }
    if (!(dice_flags & D_FIRST) && pads_new & P_YES) { dice_flags |= D_FIRST; sound_a = 12; sound_b = 13; }
    if (!(dice_flags & D_SECOND)) {
        if (!linked) {
            if (--dice_time < 0) { dice_time = (s16)((chance_next() & 63) + 60); sound_a = 12; sound_b = 13; dice_flags |= D_SECOND; }
        } else if (other & P_YES) { dice_flags |= D_SECOND; sound_a = 12; sound_b = 13; }
    }
    if (!(dice_flags & D_FIRST)) dice_first++;
    if (!(dice_flags & D_SECOND)) dice_second++;
    if (dice_first >= 10) dice_first = 0;
    if (dice_second >= 10) dice_second = 0;
    number[0] = (char)(dice_first + '0'); word_show(number, -256, -128, 0x300);
    number[0] = (char)(dice_second + '0'); word_show(number, 256, -128, 0x300);
    word_show("VS", 0, -128, 0x300);
    actors_step(letters);
    picture_end();
}

/* ---- the picture with the rules ---- */
void rules_begin(void) {
    chip_wait(0);
    if (!screens_new) { display_mask(0); chip_wait(0); screens_make(1); graphics_start(); }
    screens_new = 0;
    file_get(work_rooms[0], "s_man.tim"); image_send(&all, work_rooms[0] + 5);
    waits(5);
    game_state = S_RULES; display_mask(1);
}
void rules_step(void) {
    picture_begin();
    if (!((linked ? pads_new + (pads_new >> 16) : pads_new) & P_YES)) { picture_end(); return; }
    picture_end(); chip_wait(0);
    area_clear(&all, 0, 0, 0); chip_wait(0); frame_wait(0); display_mask(0);
    area_clear(&all, 0, 0, 0); chip_wait(0);
    waits(5);
    game_state = S_TITLE_BEGIN;
    screens_make(0); graphics_start(); display_mask(0); frame_wait(0);
    picture_begin(); picture_end(); display_mask(0);
    waits(5);
    pads_read(); frame_wait(0);
}

/* ---- looking for another console ---- */
void wait_begin(void) {
    state_time = 300; game_state = S_WAIT; dice_flags = 0;
    words("WAIT FOR", 192, 0x380, 10000); words("ANOTHER", 0, 0x380, 10000); words("HOST", -192, 0x380, 10000);
}
void wait_step(void) {
    picture_begin(); background_set(0, 0, 0);
    if (pads_new & P_NO) { game_state = S_TITLE_BEGIN; actors_step(letters); picture_end(); link_wanted = 0; }
    else if (link_state() == 1) {
        frame_wait(2); is_second = link_draw_lots() != 0; frame_wait(2);
        pad_now = (u16)pad_read(1); link_send(pad_now);
        chance = 0xa7888621;                                /* both consoles go on with the same numbers */
        linked = 1; pads = 0; pads_changed = 0; pads_new = 0; pads_before = 0; pad_told = 0; music_time = 0;
        game_state = S_TITLE_BEGIN; actors_step(letters);
        for (int i = 0; i < 5; i++) { unit_kinds[0][i].turned = 0; unit_kinds[1][i].turned = 0; }
        chip_reset(1);
        return;
    } else { actors_step(letters); picture_end(); }
    link_step();
}

/* ---- CONTINUE or EXIT, during a battle ---- */
void quit_look(void) { if (either() & P_START) game_state = S_QUIT_BEGIN; }
void quit_begin(void) { game_state = S_QUIT; quit_row = 0; }
void quit_step(void) {
    u32 buttons;
    picture_begin(); background_set(0, 0, 0);
    buttons = either();
    if (buttons & P_YES) { if (quit_row == 1) game_state = S_TITLE_BEGIN; if (quit_row == 0) game_state = state_kept; }
    if (buttons & P_UP) { sound_a = 16; quit_row++; }
    if (buttons & P_DOWN) { sound_a = 16; quit_row--; }
    quit_row &= 1;
    word_show("CONTINUE", 0, 128, 0x400); word_show("EXIT", 0, -128, 0x400);
    word_show("@", quit_row ? -384 : -640, quit_row ? -128 : 128, 0x400);
    picture_end();
}

/* ---- the other console is gone ---- */
void link_error_begin(void) {
    if (link_lost) { chip_wait(0); waits(5); screens_make(0); graphics_start(); chip_wait(0); }
    game_state = S_LINK_GONE; quit_row = 0; game_flags = 0; state_time = 120; link_wanted = 0; is_second = 0;
}
void link_error_step(void) {
    picture_begin(); background_set(0, 0, 0);
    if (--state_time <= 0) game_state = S_TITLE_BEGIN;
    word_show("LINK ERROR", 0, 0, 0x400);
    picture_end();
}
