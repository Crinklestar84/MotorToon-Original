/* Bonus games: directions, chance, and turning the view step by step. */
#include "bonus_game.h"
/* the next number of a chain both consoles of a linked game follow */
u32 chance_next(void) {
    u32 v = (chance * 5 + 1) * 7 + 1;
    return chance = v >> 16 | v << 16;
}
/* which way b lies from a, 4096 = all the way round; 0 is towards larger first numbers, 1024 towards larger second ones */
s32 direction(s16 first_a, s16 second_a, s16 first_b, s16 second_b) {
    s16 first = (s16)(first_b - first_a), second = (s16)(second_b - second_a);
    s32 back = first < 0, down = second < 0, long_, angle;
    if (back) first = (s16)-first;
    if (down) second = (s16)-second;
    if (first >= second) {
        long_ = second ? directions[(second << 11) / first] : 0;
        angle = back ? (down ? 0x800 + long_ : 0x800 - long_) : down ? 0x1000 - long_ : long_;
    } else {
        long_ = first ? directions[(first << 11) / second] : 0;
        angle = back ? (down ? 0xc00 - long_ : 0x400 + long_) : down ? 0xc00 + long_ : 0x400 - long_;
    }
    return angle & 0xfff;
}
static s16 limited(s32 v) { return (s16)(v < -0x8000 ? -0x8000 : v > 0x7fff ? 0x7fff : v); }
static void view_multiply(const s16 by[3][3]) {
    Matrix v, now;
    view_get(&v); now = v;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) now.m[i][j] = limited((v.m[i][0] * by[0][j] + v.m[i][1] * by[1][j] + v.m[i][2] * by[2][j]) >> 12);
    view_set(&now);
}
void view_turn_x(s16 angle) {
    s16 s = (s16)sine(angle & 0xfff), c = (s16)cosine(angle & 0xfff), by[3][3] = {{0x1000, 0, 0}, {0, c, (s16)-s}, {0, s, c}};
    view_multiply(by);
}
void view_turn_y(s16 angle) {
    s32 a = -(angle & 0xfff) & 0xfff; s16 s = (s16)sine(a), c = (s16)cosine(a), by[3][3] = {{c, 0, (s16)-s}, {0, 0x1000, 0}, {s, 0, c}};
    view_multiply(by);
}
void view_turn_z(s16 angle) {
    s16 s = (s16)sine(angle & 0xfff), c = (s16)cosine(angle & 0xfff), by[3][3] = {{c, (s16)-s, 0}, {s, c, 0}, {0, 0, 0x1000}};
    view_multiply(by);
}
/* seen from the front, with up at the top; Submarine-X's screen has half as many lines */
void view_reset(void) {
    static const Matrix front = {{{0x1000, 0, 0}, {0, VIEW_HEIGHT, 0}, {0, 0, 0x1000}}, 0, {0, 0, 0}};
    view_set(&front);
}
void view_turn(const Matrix *m) { Matrix v; view_get(&v); for (int i = 0; i < 3; i++) v.at[i] = m->at[i]; Matrix to = *m; for (int i = 0; i < 3; i++) to.at[i] = v.at[i]; view_set(&to); }
void view_place(const s32 at[3]) { Matrix v; view_get(&v); for (int i = 0; i < 3; i++) v.at[i] = at[i]; view_set(&v); }
/* where a point is, seen from the eye */
void point_seen(const Vertex *p, s32 to[3]) {
    Matrix v; view_get(&v);
    for (int i = 0; i < 3; i++) to[i] = (s32)((((s64)v.at[i] << 12) + v.m[i][0] * p->x + v.m[i][1] * p->y + v.m[i][2] * p->z) >> 12);
}
/* the same with another turn, and without a place */
void point_turned(s32 to[3], const Vertex *p, const Matrix *turn) {
    for (int i = 0; i < 3; i++) to[i] = (turn->m[i][0] * p->x + turn->m[i][1] * p->y + turn->m[i][2] * p->z) >> 12;
}
