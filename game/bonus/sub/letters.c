/* Submarine-X: words of solid letters, standing still or flying in. */
#include "sub.h"
static s32 length_of(const char *t) { s32 n = 0; while (t[n]) n++; return n; }
/* 0-9, A-Z, then the arrow (written @); -1 for a space */
static s32 letter_of(u8 c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : -1; }
void letters_draw(const char *text, const Vertex *at, const Vertex *lean) {
    s32 n = length_of(text), to[3];
    if (!n) return;
    matrix_push(); view_reset_again();
    Vertex v = { (s16)(at->x - n * 64 + 64), at->y, at->z, 0 };
    for (; *text; text++, v.x += 128) {
        s32 which = *text == '@' ? 36 : letter_of((u8)*text);
        if (which < 0) continue;
        matrix_push();
        point_seen(&v, to); view_place(to);
        view_turn_x(lean->x); view_turn_y(lean->y); view_turn_z(lean->z);
        model_add(&letter_models[which]);
        matrix_pop();
    }
    matrix_pop();
}
/* the letters come in one after the other, turning, stay for `time` pictures and fly back */
void letters_fly(const char *text, const Vertex *at, const Vertex *turn, s32 time) {
    s32 n = length_of(text), i = 0; s16 x = (s16)(at->x - n * 64 + 64);
    for (; *text; text++, i++, x += 128) {
        s32 which = letter_of((u8)*text); Actor *a;
        if (which < 0 || !(a = actor_new(&letter_kind, letters))) continue;
        a->at.x = x; a->at.y = at->y; a->timer = at->z / 64; a->step_timer = i * 3; a->model = which; a->at.z = 0; a->out = time;
        a->size.x = (s16)(turn->x + a->timer * 64); a->size.y = (s16)(turn->y + a->timer * 64); a->size.z = (s16)(turn->z + a->timer * 64);      /* here: how it is turned */
    }
}
static void letter_turn(Actor *a, s32 by) { a->size.x += by; a->size.y += by; a->size.z += by; }
void letter_step(void *state) {
    Actor *a = state; s32 to[3];
    enum { WAITS, COMES, STAYS, GOES };
    if (a->phase == WAITS && --a->step_timer <= 0) a->phase = COMES;
    if (a->phase == COMES) { letter_turn(a, -0x40); a->at.z += 0x40; if (--a->timer <= 0) a->phase = STAYS; }
    if (a->phase == STAYS && --a->out < 0) a->phase = GOES;
    if (a->phase == GOES) { letter_turn(a, 0x40); a->at.z -= 0x40; if (a->at.z < 100) { a->flags |= A_GONE; return; } }
    matrix_push(); view_reset();
    point_seen(&a->at, to); view_place(to);
    view_turn_x(a->size.x); view_turn_y(a->size.y); view_turn_z(a->size.z);
    if (to[2] >= 16) model_add(&letter_models[a->model]);
    matrix_pop();
}
