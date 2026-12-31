/* Submarine-X: the two fields and the units on them. fields[0] is the first player's, fields[1] the other one's. */
#include "sub.h"
enum { SIDE_LEFT = 1, SIDE_UP = 2, SIDE_RIGHT = 4, SIDE_DOWN = 8 };
void fields_clear(void) {
    for (int x = 0; x < 32; x++) for (int y = 0; y < 32; y++) for (int f = 0; f < 2; f++) { fields[f][x][y].flags = 0; fields[f][x][y].unit = 0; }
}
/* the sides of a marked square that have not been hit yet */
s32 sides_open(Column *f, s16 x, s16 y) {
    s32 open = 0;
    if (!(f[x][y].flags & Q_EDGE)) return 0;
    if (x > 0 && !(f[x - 1][y].flags & Q_HIT)) open |= SIDE_LEFT;
    if (x + 1 < field_w && !(f[x + 1][y].flags & Q_HIT)) open |= SIDE_RIGHT;
    if (y > 0 && !(f[x][y - 1].flags & Q_HIT)) open |= SIDE_UP;
    if (y + 1 < field_h && !(f[x][y + 1].flags & Q_HIT)) open |= SIDE_DOWN;
    return open;
}
/* the sides on which a unit is */
s32 sides_taken(Column *f, s16 x, s16 y) {
    s32 taken = 0;
    if (x > 0 && f[x - 1][y].unit) taken |= SIDE_LEFT;
    if (x + 1 < field_w && f[x + 1][y].unit) taken |= SIDE_RIGHT;
    if (y > 0 && f[x][y - 1].unit) taken |= SIDE_UP;
    if (y + 1 < field_h && f[x][y + 1].unit) taken |= SIDE_DOWN;
    return taken;
}
/* the computer aims beside a square where it has nearly hit; 0 when there is none */
s32 aim_beside(s16 *to_x, s16 *to_y) {
    for (s16 x = 0; x < field_w; x++) for (s16 y = 0; y < field_h; y++) {
        s32 open = sides_open(fields[0], x, y), which;
        if (!open) continue;
        which = (s32)(chance_next() & 3);
        while (!(open >> which & 1)) which = (which + 1) & 3;
        *to_x = (s16)(x + (which == 2) - (which == 0)); *to_y = (s16)(y + (which == 3) - (which == 1));
        return 1;
    }
    return 0;
}
/* else anywhere it has not aimed at yet */
s32 aim_choose(s16 *to_x, s16 *to_y) {
    s16 x, y; s32 beside = aim_beside(&x, &y);
    if (!beside) do { x = (s16)(chance_next() % (u32)field_w); y = (s16)(chance_next() % (u32)field_h); } while (fields[0][x][y].flags & Q_HIT);
    *to_x = x; *to_y = y;
    return beside;
}
/* counts the squares with units and takes away marks beside units that are gone */
s32 squares_count(Column *f) {
    s16 count = 0;
    for (s16 x = 0; x < field_w; x++) for (s16 y = 0; y < field_h; y++) {
        Square *q = &f[x][y];
        q->flags &= ~Q_TAKEN;
        if (q->unit) { q->flags |= Q_TAKEN; count++; }
        else if (q->flags & Q_HIT && !sides_taken(f, x, y)) q->flags &= ~Q_EDGE;
    }
    return count;
}
/* puts a unit down if there is room */
s32 unit_put(Column *f, const UnitKind *k, s32 x, s32 y, u16 which) {
    s16 w = k->turned ? k->h : k->w, h = k->turned ? k->w : k->h;
    for (s16 i = 0; i < w; i++) for (s16 j = 0; j < h; j++) if (f[x + i][y + j].unit) return 0;
    for (s16 i = 0; i < w; i++) for (s16 j = 0; j < h; j++) { f[x + i][y + j].unit = (u8)(which + 1); f[x + i][y + j].flags |= Q_TAKEN; }
    return 1;
}
void unit_set(Unit *u, const UnitKind *kinds, s16 which, s16 x, s16 y) {
    const UnitKind *k = &kinds[which];
    u->which = which; u->x = x; u->y = y; u->turned = k->turned; u->w = k->w; u->h = k->h; u->left = k->h * k->w;
}
s32 unit_try(const Actor *a, Column *f, s16 which, const UnitKind *kinds) {
    if (!unit_put(f, &kinds[which], a->x, a->y, (u16)which)) return 0;
    squares_first++;
    return 1;
}
/* the computer puts down as many units as the player has */
void units_put_all(void) {
    for (u16 left = (u16)placed_first; left; ) {
        s16 which = units[0][left - 1].which; UnitKind *k = &unit_kinds[1][which]; u32 x, y;
        k->turned = (s32)(chance_next() & 1);
        x = chance_next() % (u32)(field_w + 1 - (k->turned ? k->h : k->w));
        y = chance_next() % (u32)(field_h + 1 - (k->turned ? k->w : k->h));
        if (unit_put(fields[1], k, (u16)x, (u16)y, (u16)which)) { unit_set(&units[1][which], unit_kinds[1], which, (s16)x, (s16)y); left--; }
    }
}
/* moves a mark of w by h squares with the buttons, within the field */
void mark_move(Actor *a, s16 w, s16 h) {
    u32 b = a->second ? pads_new >> 16 : pads_new; s16 sound = a->second ? -1 : 11;
    if (b & P_LEFT) { a->x--; sound_a = sound; }
    if (b & P_RIGHT) { a->x++; sound_a = sound; }
    if (b & P_UP) { a->y++; sound_a = sound; }
    if (b & P_DOWN) { a->y--; sound_a = sound; }
    if (a->x >= field_w - w) a->x = (s16)(field_w - w);
    if (a->x < 0) a->x = 0;
    if (a->y >= field_h - h) a->y = (s16)(field_h - h);
    if (a->y < 0) a->y = 0;
}
