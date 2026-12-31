/* Tank Combat: words of solid letters, standing still or flying in. */
#include "tank.h"
static s32 length_of(const char *t) { s32 n = 0; while (t[n]) n++; return n; }
/* 0-9, A-Z, then the arrow (written @); -1 for a space */
static s32 letter_of(u8 c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : -1; }
void letters_draw(const char *text, const Vertex *at, const s16 *lean) {
    s32 n = length_of(text), to[3];
    if (!n) return;
    matrix_push(); view_reset();
    Vertex v = { (s16)(at->x - n * 64 + 64), at->y, at->z, 0 };
    for (; *text; text++, v.x += 128) {
        s32 which = *text == '@' ? 36 : letter_of((u8)*text);
        if (which < 0) continue;
        matrix_push();
        point_seen(&v, to); view_place(to); view_turn_x(*lean);
        model_add(&letter_models[at->pad ? which + 37 : which]);
        matrix_pop();
    }
    matrix_pop();
}
/* the letters come in one after the other, turning, stay for `time` pictures and fly on */
void letters_fly(const char *text, const Vertex *at, const Vertex *turn, s32 time) {
    s32 n = length_of(text), i = 0; s16 x = (s16)(at->x - n * 64 + 64);
    for (; *text; text++, i++, x += 128) {
        s32 which = letter_of((u8)*text); Actor *a;
        if (which < 0 || !(a = actor_new(&letter_kind, letters))) continue;
        a->at.x = x; a->at.y = at->y; a->timer = at->z / 64; a->step_timer = i * 3; a->at.z = 0; a->out = time;
        a->picture = (s16)(at->pad ? which + 37 : which);
        a->turn.x = (s16)(turn->x + a->timer * 128); a->turn.y = (s16)(turn->y + a->timer * 128); a->turn.z = (s16)(turn->z + a->timer * 128);
    }
}
void letter_step(void *state) {
    Actor *a = state; s32 to[3];
    enum { WAITS, COMES, STAYS, GOES };
    if (a->phase == WAITS && --a->step_timer <= 0) a->phase = COMES;
    if (a->shots && (game_flags & F_NEW_WORDS)) a->out = 0;
    a->shots++;            /* here: how long the letter has been there */
    if (a->phase == COMES) {
        a->turn.x -= 0x80; a->turn.z -= 0x80; a->turn.y -= 0x80; a->at.z += 0x40;
        if (--a->timer <= 0) a->phase = STAYS;
    }
    if (a->phase == STAYS) {
        if (a->out < 9000) a->out--;
        if (a->out < 0) a->phase = GOES;
    }
    if (a->phase == GOES) {
        a->at.z -= 0x80; a->turn.y += 0x80; a->turn.x += 0x80; a->turn.z += 0x40;
        if (a->at.z < 100) { a->flags |= A_GONE; return; }
    }
    matrix_push(); view_reset();
    point_seen(&a->at, to); view_place(to);
    view_turn_x(a->turn.x);
    if (a->turn.y) { view_turn_y(a->turn.y); view_turn_z(a->turn.z); }
    if (to[2] >= 16) model_add(&letter_models[a->picture]);
    matrix_pop();
}
