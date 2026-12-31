/* The cameras along the track when a race is shown again. The car goes through gates; each gate has its camera. */
#include "game.h"
#define SIN(a) sine[(a) & 4095]
enum { SHOT_FIXED, SHOT_TURNS, SHOT_ZOOMS, SHOT_WITH_CAR, SHOT_MOVES };
enum { APART, CROSS, SAME_WAY };

static int apart(s32 a, s32 b, s32 c, s32 d) {
    s32 low = a < b ? a : b, high = a < b ? b : a;
    return c > d ? high < d || c < low : high < c || d < low;
}
static s32 divide_nearest(s32 a, s32 b) { return (a + ((a ^ b) >= 0 ? b / 2 : -b / 2)) / b; }
/* Does the line from a to b cross the line from c to d? */
s32 lines_cross(const Place2 *a, const Place2 *b, const Place2 *c, const Place2 *d, Place2 *where) {
    if (apart(a->x, b->x, c->x, d->x) || apart(a->z, b->z, c->z, d->z)) return APART;
    s32 x = b->x - a->x, z = b->z - a->z, other_x = c->x - d->x, other_z = c->z - d->z, from_x = a->x - c->x, from_z = a->z - c->z;
    s32 whole = z * other_x - x * other_z, part = other_z * from_x - other_x * from_z, other_part = x * from_z - z * from_x;
    if (whole > 0 ? part < 0 || part > whole : part > 0 || part < whole) return APART;
    if (whole > 0 ? other_part < 0 || other_part > whole : other_part > 0 || other_part < whole) return APART;
    if (whole == 0) return SAME_WAY;
    if (where) { where->x = a->x + divide_nearest(part * x, whole); where->z = a->z + divide_nearest(part * z, whole); }
    return CROSS;
}
/* How far along the track each gate is */
void gates_measure(ReplayCameras *f, const TrackPath *path) {
    Place2 at[2], where; s32 part = 0, value, distance; int side = 0;
    at[0].x = path->part[0].x; at[0].z = path->part[0].z;
    for (s32 i = 0; i < f->count; i++) {
        Gate *g = &f->gates[i];
        do {
            part++; side ^= 1;
            if (part >= path->count) part = 0;
            at[side].x = path->part[part].x; at[side].z = path->part[part].z;
        } while (lines_cross(&at[0], &at[1], &g->left, &g->right, &where) != CROSS);
        path_find(path, part, where.x, where.z, &value, &distance);
        g->distance = distance;
    }
}
void replay_cameras_load(ReplayCameras *f, const TrackPath *path) {
    if (f->magic != 0x45544147) { replay.gates = 0; return; }             /* "GATE" */
    s32 moved = (s32)((size_t)f - f->self);
    f->self = (u32)(size_t)f; f->gates = (Gate *)((u8 *)f->gates + moved); f->shots = (Shot *)((u8 *)f->shots + moved);
    for (s32 i = 0, n = f->count; i < n; i++) { f->gates[i].next = &f->gates[i + 1 < n ? i + 1 : 0]; f->gates[i].before = &f->gates[i ? i - 1 : n - 1]; }
    replay.file = f; replay.gates = f->gates;
    gates_measure(f, path);
}
void replay_start(const Car *car) {
    replay.at.x = car->draw_x; replay.at.z = car->draw_z; replay.shot = 0; replay.step = 0; replay.started = 0; replay.now = replay.gates;
}
/* How near: the farther, the closer the picture */
s32 shot_zoom(const Position *a, const Position *b, s32 size, s32 least, s32 most) {
    s32 x = b->x - a->x, z = b->z - a->z, y = b->y - a->y, zoom = size * 450 / square_root_whole(x * x + z * z + y * y);
    if (zoom > most) zoom = most;
    return zoom < least ? least : zoom;
}

/* Is a car at this distance outside the stretch from one gate to another? */
static int outside(s32 from, s32 to, s32 at) { return from < to ? at < from || at >= to : to < from && at < from && at >= to; }
static Gate *gate_find(Gate *g, const Car *car, const Place2 *at) {
#define CROSSED(gate) (lines_cross(&replay.at, at, &(gate)->left, &(gate)->right, 0) == CROSS)
    if (CROSSED(g)) { do g = g->next; while (CROSSED(g)); return g; }
    if (CROSSED(g->before)) { do g = g->before; while (CROSSED(g->before)); return g; }      /* going backwards */
    s32 to = g->next->distance, from = g->before->before->distance, d = car->distance;
    if (from < to ? d >= from && d <= to : !(to < from && d < from && d > to)) return g;
    /* it was put back somewhere else */
    s32 back = from - d < 0 ? d - from : from - d, ahead = to - d < 0 ? d - to : to - d;
    if (ahead < back) do g = g->next; while (outside(g->before->distance, g->distance, d));
    else do g = g->before; while (outside(g->before->distance, g->distance, d));
    return g;
}
static void step_on(const Shot *shot) { if (replay.step < shot->steps) replay.step += 60 / PER_SECOND; }
/* Where the camera is for this car. Returns how near it looks, 0: no camera */
u16 replay_camera(Position *out, const Car *car) {
    Gate *g = replay.now; Place2 at; const Position *to = (const Position *)&car->draw_x; Position from; u16 zoom;
    if (!g) return 0;
    at.x = car->draw_x; at.z = car->draw_z;
    if (!replay.started) {
        if (lines_cross(&replay.at, &at, &replay.gates->left, &replay.gates->right, 0) != CROSS) { replay.at = at; return 0; }
        replay.started = 1;
    }
    g = gate_find(g, car, &at);
    replay.at = at;
    const Position *place = &g->before->place; const Shot *shot = replay.shot = &replay.file->shots[g->before->shot];
    if (g != replay.now) { replay.now = g; replay.step = 0; }
    zoom = shot->zoom;
    switch (shot->kind) {
    case SHOT_FIXED: *out = *place; return zoom;
    case SHOT_TURNS: look_at(out, place, to); return zoom;
    case SHOT_ZOOMS: look_at(out, place, to); return (u16)shot_zoom(to, place, zoom, shot->least, shot->most);
    case SHOT_WITH_CAR: sweep_look(out, &shot->path, car, (SIN((replay.step << 11) / shot->steps - 1024) + 4096) >> 1); step_on(shot); return zoom;
    case SHOT_MOVES: {
        s32 part = (replay.step << 12) / shot->steps;
        from.x = place->x + (shot->move_x * part >> 12); from.z = place->z + (shot->move_z * part >> 12); from.y = place->y + (shot->move_y * part >> 12);
        look_at(out, &from, to); step_on(shot); return zoom;
    }
    }
    return 0;
}
u8 replay_shot_kind(void) { return replay.shot ? replay.shot->kind : 3; }
