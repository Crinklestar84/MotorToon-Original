/* What is under the cars, and how the wheels rest on it */
#include "game.h"
#define KIND(k) ((k) & 15)


s32 is_rough(s32 kind) { return KIND(kind) >= 1 && KIND(kind) <= 4; }

/* Height of the floor at (x, z) for something at height y. Under a bridge, *bridge is the bridge's height. */
s32 find_floor(s32 x, s32 z, s32 y, s32 *kind, s32 *bridge) {
    s32 k, h = ground_query(x, z, y + 400, &k);
    *bridge = NO_GROUND;
    if (h == NO_GROUND) { *kind = 0; return h; }
    *kind = k;
    if (KIND(k) == GROUND_PIT) return h;
    if (h > y + 400) { *kind = 0; return NO_GROUND; }
    if (KIND(k) == GROUND_WALL) return NO_GROUND;
    if (KIND(k) != GROUND_BRIDGE) return h;

    if (h < y) return NO_GROUND;
    *bridge = h;
    h = ground_query(x, z, h - 10, &k);
    if (h == *bridge) { *kind = 0; *bridge = NO_GROUND; return NO_GROUND; }
    *kind = k;
    if (KIND(k) == GROUND_WALL) { *bridge = NO_GROUND; return NO_GROUND; }
    return h;
}

void contact_expire(Wheel *w) {
#ifdef GP_R
    w->kind = 0;
#else
    if (w->state < 0) w->kind = KIND(w->kind) == GROUND_PIT ? GROUND_PIT : 0;
#endif
}

void contact_side(const Wheel *w, s32 *first, s32 *second, s32 *third) {
    *first = *second = *third = 0;
    if (w->state < 0) return;
    switch ((u32)w->kind >> 4) {
    case 1: *first = 1; break;
    case 2: *second = 1; break;
    case 3: *third = 1; break;
    }
}

/* Decides whether a wheel at height y touches the ground found below it */
void contact_update(Car *car, Wheel *w, s32 body_y, s32 ground, s32 y) {
    if (ground == NO_GROUND) { w->state = 1; w->height = y; return; }
    s32 h = fixed_mul(ground, 0x28f5c);                     /* track units to car units: 40.96 */
    if (KIND(w->kind) == GROUND_PIT) {
        w->height = -1000 * ONE;
        if (h < y) w->kind &= 0xf0;
        w->state = 0;
        return;
    }
    s32 wheel_gap = fixed_mul(h - y, car->up_y), body_gap = fixed_mul(h - body_y, body->up_y);
    w->height = h;
    if (body_gap > ONE * 30 / PER_SECOND && wheel_gap > ONE * 30 / PER_SECOND) { w->kind = 0; w->state = 1; }
    else w->state = 0;
}

/* Spring and damper of one wheel */
s32 suspension_force(Car *car, Wheel *w, s32 y) {
    const CarType *t = &car_types[car->type];
    if (y > t->spring_max) {
        w->travel = t->spring_max; w->state = -1; springs_at_stop++;
        return -gravity / 4;
    }
    s32 speed = (y - w->travel) * PER_SECOND;
    s32 force = fixed_mul(y, t->spring_rate) - fixed_mul(speed, t->spring_damping) + t->spring_rest;
    w->state = 0; w->travel = y;
    return force;
}

/* Where the four wheels are around the car's centre, for the direction it points in */
void place_wheels(Car *car, s32 angle) {
    const CarType *t = &car_types[car->type];
    s32 s = sine[angle & 4095], c = sine[(angle + 1024) & 4095];
    s32 front = car->size * t->front >> 12, rear = car->size * t->rear >> 12, half = (car->size * t->width >> 12) / 2;
    s32 side_x = half * c >> 12, side_z = half * s >> 12;
    s32 front_x = -(front * s >> 12), front_z = front * c >> 12, rear_x = rear * s >> 12, rear_z = -(rear * c >> 12);
    Wheel *w = car->wheel;
    w[0].x = (s16)(front_x - side_x); w[0].z = (s16)(front_z - side_z);
    w[1].x = (s16)(front_x + side_x); w[1].z = (s16)(front_z + side_z);
    w[2].x = (s16)(rear_x - side_x);  w[2].z = (s16)(rear_z - side_z);
    w[3].x = (s16)(rear_x + side_x);  w[3].z = (s16)(rear_z + side_z);
}

/* Twice the area of a triangle, by its corners as packed words */
static s32 packed_area(u32 a, u32 b, u32 c) {
    s32 ax = (s16)a, ay = (s16)(a >> 16), bx = (s16)b, by = (s16)(b >> 16), cx = (s16)c, cy = (s16)(c >> 16);
    return ax * (by - cy) + bx * (cy - ay) + cx * (ay - by);
}
static u32 packed(const Vertex *v) { return (u16)v->x | (u32)(u16)v->y << 16; }

/* The first of the pieces that lies above or below a point */
const GroundPiece *ground_piece_at(u32 at, const GroundPiece *from, const GroundPiece *end, const Vertex *corners) {
    for (const GroundPiece *p = from; p != end; p++) {
        int n = p->corner[3] == 0xffff ? 3 : 4, i = 0;
        while (i < n && packed_area(at, packed(&corners[p->corner[i]]), packed(&corners[p->corner[(i + 1) % n]])) >= 0) i++;
        if (i == n) return p;
    }
    return 0;
}

/* Two edges of a piece crossed the line through the point: the height at the point itself */
s32 crossing_height(void) {
    s32 x0 = crossing_x[0], x1 = crossing_x[1], h0 = crossing_c[0], h1 = crossing_c[1], last = x0;
    if (x0 == 0) return h0;
    if (x1 == 0) return h1;
    if ((x0 ^ x1) >= 0) return (x0 < 0 ? -x0 : x0) < (x1 < 0 ? -x1 : x1) ? h0 : h1;
    for (;;) {
        s32 x = (x0 + x1) >> 1, h = (h0 + h1) >> 1;
        if (x == 0 || x == last) return h;
        last = x;
        if ((x0 ^ x) > 0) { x0 = x; h0 = h; } else { x1 = x; h1 = h; }
    }
}

static s32 piece_height(u32 at, const Vertex *const *v, int n) {
    s32 x[4], y[4], h[4];
    for (int i = 0; i < n; i++) { x[i] = v[i]->x - (s16)at; y[i] = v[i]->y - (s16)(at >> 16); h[i] = v[i]->z << 12; }
    crossings = 0;
    for (int i = 0; i < n && (i < 2 || crossings < 2); i++) { int j = (i + 1) % n; edge_cross(x[i], x[j], y[i], y[j], h[i], h[j]); }
    return crossings == 0 ? h[0] : crossings == 1 ? crossing_c[0] : crossing_height();
}
s32 triangle_height(u32 at, const Vertex *a, const Vertex *b, const Vertex *c) { const Vertex *v[3] = { a, b, c }; return piece_height(at, v, 3); }
s32 quad_height(u32 at, const Vertex *a, const Vertex *b, const Vertex *c, const Vertex *d) { const Vertex *v[4] = { a, b, c, d }; return piece_height(at, v, 4); }

/* The track is divided in 32 by 32 squares of 4096 units; its middle is at 0, 0 */
#define SQUARES 32
#define SQUARE(a) (((a) + SQUARES / 2 * 4096) / 4096)

/* Height at (x, z) of the highest surface below y, or else of the lowest one above it, and what it is made of */
s32 ground_query(s32 x, s32 z, s32 y, s32 *kind) {
    s32 above = NO_GROUND, above_kind = 0, above_special = 0, below = -NO_GROUND - 1, below_kind = 0, below_special = 0;
    s32 sx = SQUARE(x), sz = SQUARE(z);
    if (sx < 0 || sx >= SQUARES || sz < 0 || sz >= SQUARES) return NO_GROUND;
    const Vertex *corners = ground_map->corners;
    u32 at = ((u32)(x - sx * 4096 - 2048) & 0xffff) | (u32)(z - sz * 4096 - 2048) << 16;   /* relative to the square's middle */
    y *= 4096;

    /* each group: a count, then its pieces; a count of 0 ends the list */
    for (const u32 *group = ground_map->squares[sz][sx]; *group; ) {
        const GroundPiece *p = (const GroundPiece *)(group + 1), *end = p + (*group & 0xffff);
        while ((p = ground_piece_at(at, p, end, corners)) != 0) {
            const Vertex *a = &corners[p->corner[0]], *b = &corners[p->corner[1]], *c = &corners[p->corner[2]];
            s32 h = p->corner[3] == 0xffff ? triangle_height(at, a, b, c) : quad_height(at, a, b, c, &corners[p->corner[3]]);
            s32 special = p->kind & 0x7ffffff0;
            if (special) { if (h < y) below_special = special; else above_special = special; }
            else if (h < y) { if (h > below) { below = h; below_kind = KIND(p->kind); } }
            else if (h < above) { above = h; above_kind = KIND(p->kind); }
            if (p->kind < 0) goto found;                    /* nothing else can be here */
            p++;
        }
        group = (const u32 *)end;
    }
found:
    if (below != -NO_GROUND - 1) { if (kind) *kind = below_special | below_kind; return below >> 12; }
    if (above != NO_GROUND) { if (kind) *kind = above_special | above_kind; return above >> 12; }
    return NO_GROUND;
}

/* Which squares a shape covers: for every row, the first and last column its outline touches */
void extent_of(Extent *e, const Point *p, s32 count) {
    s8 *left = (s8 *)e + 4, *right = left + SQUARES;        /* rows can lie outside the map, see ViewWork */
    extent_clear(e);
    Point from = p[count - 1];
    s32 max = from.y, min = from.y;
    for (s32 i = 0; i < count; i++) {
        Point to = p[i];
        if (from.y > max) max = from.y;
        if (from.y < min) min = from.y;
        s32 row = SQUARE(from.y), last = SQUARE(to.y), column = SQUARE(from.x), edge = row * 4096 - SQUARES / 2 * 4096, end = SQUARE(to.x);
        if (to.y < from.y) {                                /* going down: a left edge */
            for (; row > last; row--, edge -= 4096) {
                s32 next = SQUARE(line_x_at(from.x, from.y, to.x, to.y, edge)), least = next < column ? next : column;
                if (least < left[row]) left[row] = (s8)least;
                column = next;
            }
            if (end < column) column = end;
            if (column < left[row]) left[row] = (s8)column;
        } else if (to.y > from.y) {                         /* going up: a right edge */
            for (; row < last; row++) {
                edge += 4096;
                s32 next = SQUARE(line_x_at(from.x, from.y, to.x, to.y, edge)), most = next > column ? next : column;
                if (most > right[row]) right[row] = (s8)most;
                column = next;
            }
            if (end > column) column = end;
            if (column > right[row]) right[row] = (s8)column;
        }
        from = to;
    }
    max = SQUARE(max); min = SQUARE(min);
    e->max = (s16)(max >= SQUARES ? SQUARES - 1 : max); e->min = (s16)(min < 0 ? 0 : min);
}

/* ---- a value inside a four-sided piece, found by halving ---- */
typedef struct { s32 x, z, value; } Sample;
static Sample middle(Sample a, Sample b) { Sample m = { (a.x + b.x) / 2, (a.z + b.z) / 2, (a.value + b.value) / 2 }; return m; }
static int same_place(Sample a, Sample b) { return a.x == b.x && a.z == b.z; }
static s32 side_of(Sample a, Sample b, s32 x, s32 z) { return (b.x - a.x) * (z - a.z) - (b.z - a.z) * (x - a.x); }

/* Corners 0-3 and 1-2 are the two long sides. Finds the line across the piece through (x, z), then the place on
   that line: *value is the corners' value there, *across how far along it is, between across_range[0] and [1]. */
void quad_sample(s32 x, s32 z, s32 *value, s32 *across, const s32 *xs, const s32 *zs, const s32 *values, const s32 *across_range) {
    Sample c[4], a, b;
    for (int i = 0; i < 4; i++) { c[i].x = xs[i]; c[i].z = zs[i]; c[i].value = values[i]; }
    s32 side_a = side_of(c[0], c[3], x, z), side_b = 0;
    a = c[0]; b = c[3];
    if (side_a != 0) { a = c[1]; b = c[2]; side_b = side_of(a, b, x, z); }
    if (side_a != 0 && side_b != 0) for (;;) {
        a = middle(c[0], c[1]); b = middle(c[2], c[3]);
        if ((same_place(a, c[0]) || same_place(a, c[1])) && (same_place(b, c[2]) || same_place(b, c[3]))) break;
        s32 side = side_of(a, b, x, z);
        if (side == 0) break;
        if ((side ^ side_a) < 0) { c[1] = a; c[2] = b; side_b = side; }
        else if ((side ^ side_b) < 0) { c[0] = a; c[3] = b; side_a = side; }
        else break;
    }

    s32 from = across_range[0], to = across_range[1];
    if (x == a.x && z == a.z) { *value = a.value; *across = from; return; }
    if (x == b.x && z == b.z) { *value = b.value; *across = to; return; }
    for (;;) {
        Sample m = middle(a, b);
        s32 half = (from + to) / 2, ahead = 0;
        if (!same_place(m, a) && !same_place(m, b)) ahead = (b.x - a.x) * (x - m.x) + (b.z - a.z) * (z - m.z);
        if (ahead == 0) { *value = m.value; *across = half; return; }
        if (ahead > 0) { a = m; from = half; } else { b = m; to = half; }
    }
}

void extent_clip(Extent *e) {
    for (s32 r = e->min; r <= e->max; r++) {
        if (e->right[r] < 0 || e->left[r] >= SQUARES) { e->left[r] = 127; e->right[r] = -128; continue; }
        if (e->left[r] < 0) e->left[r] = 0;
        if (e->right[r] >= SQUARES) e->right[r] = SQUARES - 1;
    }
}

void extent_merge(Extent *to, const Extent *e) {
    if (e->max < e->min) return;
    if (to->max < to->min) { *to = *e; return; }
    for (s32 r = e->min; r <= e->max; r++) {
        int new_row = r > to->max || r < to->min;
        if (new_row || e->left[r] < to->left[r]) to->left[r] = e->left[r];
        if (new_row || e->right[r] > to->right[r]) to->right[r] = e->right[r];
    }
    if (e->max > to->max) to->max = e->max;
    if (e->min < to->min) to->min = e->min;
}

/* Adds the squares under one face of the space that can be seen, if the face looks up */
static void view_add(Extent *to, const s32 *n, s32 count) {
    ViewWork *w = &view_work; const Corner *c = view_corners;
    if (cross_product((const Point *)&c[n[0]], (const Point *)&c[n[1]], (const Point *)&c[n[2]]) <= 0) return;
    for (s32 i = 0; i < count; i++) { w->outline[i].x = c[n[i]].x; w->outline[i].y = c[n[i]].y; }
    extent_of(&w->one, w->outline, count);
    if (w->one.max >= w->one.min) extent_merge(to, &w->one);
}
void view_add_3(Extent *to, s32 a, s32 b, s32 c) { s32 n[3] = { a, b, c }; view_add(to, n, 3); }
void view_add_4(Extent *to, s32 a, s32 b, s32 c, s32 d) { s32 n[4] = { a, b, c, d }; view_add(to, n, 4); }

/* The space that can be seen: corner 0 is the eye, 1-4 the near and 5-8 the far rectangle */
void view_update(const View *v) {
    Extent *e = &view_work.total;
    matrix_push(); matrix_clear();
    matrix_move(v->x, v->y, v->z); matrix_turn_z(v->turn_z); matrix_turn_y(v->turn_y); matrix_turn_x(v->turn_x);
    for (int i = 0; i < 9; i++) matrix_apply(&view_corners[i], &view_shape[i]);
    matrix_pop();
    extent_clear(e);
    for (s32 i = 1; i <= 4; i++) view_add_3(e, 0, i, i % 4 + 1);
    for (s32 i = 1; i <= 4; i++) view_add_4(e, i, i + 4, i % 4 + 5, i % 4 + 1);
    view_add_4(e, 8, 7, 6, 5);
    extent_clip(e);
    view_extent = *e;
}

s32 in_view(s32 x, s32 z) {
    s32 row = SQUARE(z), column = SQUARE(x);
    return row <= view_extent.max && row >= view_extent.min && column >= view_extent.left[row] && column <= view_extent.right[row];
}

/* Floor at or below y; bridges and walls do not count */
s32 floor_below(s32 x, s32 z, s32 y, s32 *kind) {
    s32 k, h = ground_query(x, z, y, &k);
    if (h == NO_GROUND) { if (kind) *kind = 0; return h; }
    if (kind) *kind = k;
    if (KIND(k) != GROUND_PIT && h > y) return NO_GROUND;
    return KIND(k) == GROUND_WALL || KIND(k) == GROUND_BRIDGE ? NO_GROUND : h;
}

/* Searches downwards for something that can be driven on */
s32 road_height(s32 x, s32 z) {
    s32 y = 100000, k;
    for (int tries = 1; ; tries++) {
        s32 h = ground_query(x, z, y, &k);
        if (h == NO_GROUND || h > y) return NO_GROUND;
        if (KIND(k) == 0 || KIND(k) == 5) return h;
        if (tries == 20) return NO_GROUND;
        y = h - 10;
    }
}
