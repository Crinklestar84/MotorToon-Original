/* A new record: the player turns a spiral of letters and picks three of them. */
#include "game.h"
#include "callback.h"
#define ONE_LETTER 227                                             /* 32 letters go round the spiral; this is the angle between two */
enum { LETTERS = 32, NAME = 3, FAREWELL = 8960 };                  /* FAREWELL: how far the spiral turns at the end */
enum { STILL, RIGHT_1, RIGHT_2, RIGHT_3, RIGHT_4, LEFT_1, LEFT_2, LEFT_3, LEFT_4, FLYING_OFF, GONE };
static const char wheel[LETTERS + 1] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ?!/.<>";      /* < erases, > ends */

/* The file has a table (which model is which character) and the models. Returns the free room behind them */
void *name_letters_load(void) {
    u8 *p = (u8 *)video_room; s32 size;
    file_load(p, "name-entry/data");
    size = *(const s32 *)p; name_letters = (s8 *)(p + 4); p += 4 + size;
    size = *(const s32 *)p; name_model = model_prepare((Model *)(p + 4));
    return p + 4 + size;
}
void name_letters_drop(void) { name_letters = 0; name_model = 0; }
/* Each character has two models: plain, and quick to draw while the spiral turns */
void name_letter_draw(s32 letter, s32 quick) {
    s32 n = name_letters[letter];
    if (n >= 0) model_draw(name_model, n * 2 + (quick != 0), 0);
}
void name_wheel_draw(s32 turn, s32 distance, s32 moving) {
    s32 at = turn / ONE_LETTER, rest = turn % ONE_LETTER, lift = -(rest * 120 / ONE_LETTER), n;
    at &= LETTERS - 1;
    matrix_push(); matrix_turn_y(-rest); matrix_move(0, lift, distance); name_letter_draw(wheel[at], moving); matrix_pop();
    for (int i = 1; i <= 15; i++) {
        n = (at + i) & (LETTERS - 1);
        matrix_push(); matrix_turn_y(-rest + i * ONE_LETTER); matrix_move(0, lift + i * 120, distance); name_letter_draw(wheel[n], 1); matrix_pop();
    }
    for (int i = 1; i <= 15; i++) {
        n = (at - i) & (LETTERS - 1);
        matrix_push(); matrix_turn_y(-rest - i * ONE_LETTER); matrix_move(0, lift - i * 120, distance); name_letter_draw(wheel[n], 1); matrix_pop();
    }
}
void name_letters_draw(const char *name, s32 count, s32 tilt) {
    for (s32 i = 0; i < count; i++) {
        matrix_push(); matrix_move((370 - count * 370) / 2 + i * 370, 0, 0); matrix_turn_x(tilt); name_letter_draw((u8)name[i], 0); matrix_pop();
    }
}

void name_entry_clear(NameEntry *e) { e->kind = e->at = e->want = e->turn = e->moves = e->done = e->count = e->wave = 0; }
void name_add(NameEntry *e, s32 letter) { if (e->count < NAME) { e->name[e->count] = (char)letter; e->name[e->count + 1] = 0; e->count++; } }
void name_erase(NameEntry *e) { if (e->count) e->count--; }
/* With the name full, the spiral goes to > by the shorter way */
void name_go_to_end(NameEntry *e) {
    s32 right = LETTERS - 1 - e->at;
    if (right < LETTERS / 2) { e->want += right * ONE_LETTER; e->moves = RIGHT_4; }
    else { e->want -= (e->at + 1) * ONE_LETTER; e->moves = LEFT_4; }
    e->at = LETTERS - 1;
}
s32 name_turn_right(NameEntry *e, s32 speed) {
    e->turn += speed;
    if (e->turn < e->want) return 1;
    e->turn = e->want; e->moves = STILL; return 0;
}
s32 name_turn_left(NameEntry *e, s32 speed) {
    e->turn -= speed;
    if (e->turn > e->want) return 1;
    e->turn = e->want; e->moves = STILL; return 0;
}

static void title_wave(NameEntry *e, const char *t) {
    text_style(2); set_shade(star_colours[e->wave >> 2]); text_centred(160, 54, t);
    if (++e->wave >= 32) e->wave = 0;
}
void name_entry_draw(NameEntry *e) {
    static const char *const titles[3] = { "A NEW RECORD!", "THE FASTEST LAP!", "A NEW RECORD and FASTEST LAP!" };
    if (e->moves == FLYING_OFF || e->moves == GONE) {            /* the spiral flies off and the name comes to the middle */
        s32 gone = FAREWELL - (e->want - e->turn), rise, near, tilt;
        title_wave(e, "CONGRATULATIONS!");
        matrix_push(); matrix_move(0, 0, -2200); name_wheel_draw(e->turn, e->distance, 0); matrix_pop();
        rise = gone * 4800 / FAREWELL - 600; near = gone * 1600 / FAREWELL; tilt = 341 - gone * 2728 / FAREWELL;
        matrix_push(); matrix_move(0, rise > 0 ? 0 : rise, (near > 200 ? 200 : near) - 1200); name_letters_draw(e->name, e->count, tilt < 0 ? 0 : tilt); matrix_pop();
    } else {
        title_wave(e, titles[e->kind]);
        matrix_push(); matrix_move(0, 0, -2200); name_wheel_draw(e->turn, 1200, e->moves != STILL); matrix_pop();
        matrix_push(); matrix_move(0, -600, -1200); name_letters_draw(e->name, e->count, 341); matrix_pop();
    }
    stars_draw();
}
s32 name_entry_step(NameEntry *e, u32 first, u32 second) {
    static const u8 speed[4] = { 25, 50, 100, 200 };
    u32 pressed = first | second;
    stars_step();
    if (e->moves >= RIGHT_1 && e->moves <= RIGHT_4) name_turn_right(e, speed[e->moves - RIGHT_1]);
    else if (e->moves >= LEFT_1 && e->moves <= LEFT_4) name_turn_left(e, speed[e->moves - LEFT_1]);
    else if (e->done && e->moves == STILL) { e->moves = FLYING_OFF; e->want = e->turn + FAREWELL; e->distance = 1200; e->speed = 0; }
    else if (e->done && e->moves == FLYING_OFF) { e->turn += 70; e->distance += e->speed; e->speed -= 5; }
    if (e->done) {
        if (e->moves == GONE) return 0;
        if (e->turn == e->want) e->moves = FLYING_OFF;
        if (e->moves == FLYING_OFF && e->turn >= e->want) e->moves = GONE;
        return 1;
    }
    if (pressed & 0x8000) { if (--e->at < 0) e->at = LETTERS - 1; e->moves = LEFT_1; e->want -= ONE_LETTER; play_sound(SOUND_MOVE); }
    if (pressed & 0x2000) { if (++e->at >= LETTERS) e->at = 0; e->moves = RIGHT_1; e->want += ONE_LETTER; play_sound(SOUND_MOVE); }
    if (pressed & 0x90) name_erase(e);
    if (pressed & 0x60) {
        char letter = wheel[e->at];
        if (letter == '<') name_erase(e);
        else if (letter == '>') { if (e->turn == e->want) { e->done = 1; play_sound(5); play_sound(6); } }
        else { play_sound(5); name_add(e, letter); if (e->count >= NAME) name_go_to_end(e); }
    }
    return 1;
}
/* what: 1 a new record, 2 the fastest lap, 3 both */
void name_enter(char *to, s32 what) {
    NameEntry e;
    name_entry_clear(&e); e.kind = what - 1;
    menu_loop(MENU_ONE, &e, (MenuStep)name_entry_step, (MenuDraw)name_entry_draw);
    if (to) { memory_copy(to, e.name, e.count); to[e.count] = 0; }
    name_letters_drop();
}
