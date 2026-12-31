/* Polygons cut off where they leave the picture or come too close to the eye.
   The corners are in clip_points; cutting goes back and forth between that list and a second one. */
#include "clip.h"

u32 colour_spread(u32 c) { return (c & 0xff0000) << 2 | (c & 0xff00) << 1 | (c & 0xff); }
u32 colour_packed(u32 c) { return (c >> 2 & 0xff0000) | (c >> 1 & 0xff00) | (c & 0xff); }
u32 uv_spread(u32 uv) { return ((uv & 0xff00) << 8 | (uv & 0xff)) << 7; }
u32 uv_packed(u32 uv) { return (uv >> 15 & 0xff00) | (uv >> 7 & 0xff); }
void mix_middle(Mix *to, const Mix *a, const Mix *b) {
    for (int i = 0; i < 2; i++) to->v[i] = (a->v[i] + b->v[i]) >> 1;
    to->packed[0] = (a->packed[0] + b->packed[0]) >> 1 & 0x03fdfeff;
    to->packed[1] = (a->packed[1] + b->packed[1]) >> 1 & 0x7fff7fff;
}
/* Finds by halving the place between a and b where the distance, da at one end and db at the other, is 0. The answer is left in a. */
static void mix_cross(Mix *a, Mix *b, s32 da, s32 db) {
    s32 half, last = 0;
    while ((half = (da + db) >> 1) != 0 && half != last) {
        if ((half ^ da) > 0) { da = half; mix_middle(a, a, b); } else { db = half; mix_middle(b, a, b); }
        last = half;
    }
    mix_middle(a, a, b);
}

/* ---- corners ---- */
void corner_copy(ClipPoint *to, const ClipPoint *from, int how) {
    to->x = from->x; to->y = from->y;
    if (how & COLOURS) to->colour = from->colour;
    if (how & TEXTURE) { to->uv = from->uv; to->depth = from->depth; }
}
static s32 on_screen(s32 at, s32 scale, int axis) { return (s32)((s64)at * scale >> 12) + screen_centre[axis]; }
static void place(ClipPoint *to, const ViewPoint *p) {
    if (p->flags >> 31) {
        s32 scale = p->at[2] ? (screen_distance << 12) / p->at[2] : -1;
        to->x = on_screen(p->at[0], scale, 0); to->y = on_screen(p->at[1], scale, 1);
    } else { to->x = (s16)p->xy; to->y = (s16)(p->xy >> 16); }
}
void corner_view(ViewPoint *to, const Vertex *v) {
    project_corner(v);
    projected_from(to->at); to->xy = projected_xy(2); to->flags = project_flags();
}
void corner_place(ClipPoint *to, const Vertex *v) { ViewPoint p; corner_view(&p, v); place(to, &p); }

s32 near_cut(s32 n, int how) {
    ClipPoint *to = clip_points; const ViewPoint *a = &view_points[n - 1];
    for (const ViewPoint *b = view_points; b < view_points + n; a = b++) {
        s32 da = a->at[2] - near_limit, db = b->at[2] - near_limit;
        if (da >= 0) {
            place(to, a);
            if (how & COLOURS) to->colour = a->colour;
            if (how & TEXTURE) { to->uv = a->uv; to->depth = (u16)a->at[2]; }
            to++;
        }
        if ((da < 0 && db > 0) || (da > 0 && db < 0)) {
            Mix m = { { a->at[0], a->at[1] }, { colour_spread(a->colour), uv_spread(a->uv) } }, o = { { b->at[0], b->at[1] }, { colour_spread(b->colour), uv_spread(b->uv) } };
            mix_cross(&m, &o, da, db);
            to->x = on_screen(m.v[0], near_scale, 0); to->y = on_screen(m.v[1], near_scale, 1);
            if (how & COLOURS) to->colour = colour_packed(m.packed[0]) | (how & TEXTURE ? 0 : to->colour & 0xff000000);
            if (how & TEXTURE) { to->uv = (u16)uv_packed(m.packed[1]); to->depth = (u16)near_limit; }
            to++;
        }
    }
    return (s32)(to - clip_points);
}

s32 polygon_area(s32 n) {
    s64 sum = 0; const ClipPoint *p = clip_points;
    for (int i = 1; i + 1 < n; i++) sum += (s64)(p[i].x - p->x) * (p[i + 1].y - p->y) - (s64)(p[i].y - p->y) * (p[i + 1].x - p->x);
    return sum < -0x7fffffff - 1 ? -0x7fffffff - 1 : sum > 0x7fffffff ? 0x7fffffff : (s32)sum;
}

/* ---- the edges of the picture ---- */
void bounds_start(Bounds *b) { b->left = b->top = 0x7fffffff; b->right = b->bottom = -0x7fffffff - 1; }
void bounds_add(Bounds *b, s32 x, s32 y) {
    if (x < b->left) b->left = x;
    if (x > b->right) b->right = x;
    if (y < b->top) b->top = y;
    if (y > b->bottom) b->bottom = y;
}
s32 bounds_edges(const Bounds *b) {
    if (b->right < picture.left || b->bottom < picture.top || b->left >= picture.right || b->top >= picture.bottom) return -1;
    return (b->left < picture.left ? CUT_LEFT : 0) | (b->right > picture.right ? CUT_RIGHT : 0) | (b->top < picture.top ? CUT_TOP : 0) | (b->bottom > picture.bottom ? CUT_BOTTOM : 0);
}

/* Where the line a-b crosses the limit. da, db: how far a and b are from it. */
static void side_cross(ClipPoint *to, const ClipPoint *a, const ClipPoint *b, s32 da, s32 db, int vertical, s32 limit, int how) {
    if (how & TEXTURE) {                                    /* the texture shrinks with distance, so depth has a say in where its middle is */
        Mix m = { { a->depth }, { 0, uv_spread(a->uv) } }, o = { { b->depth }, { 0, uv_spread(b->uv) } };
        mix_cross(&m, &o, da * a->depth, db * b->depth);
        to->uv = (u16)uv_packed(m.packed[1]); to->depth = (u16)m.v[0];
    }
    Mix m = { { vertical ? a->x : a->y }, { colour_spread(a->colour) } }, o = { { vertical ? b->x : b->y }, { colour_spread(b->colour) } };
    mix_cross(&m, &o, da, db);
    if (vertical) { to->y = limit; to->x = m.v[0]; } else { to->x = limit; to->y = m.v[0]; }
    if (how & COLOURS) to->colour = colour_packed(m.packed[0]);
}

/* Keeps what is on the right side of one edge. Returns the number of corners left. */
static s32 edge_cut(const ClipPoint *from, ClipPoint *to, s32 n, int edge, int how) {
    const s32 limits[4] = { picture.left, picture.right, picture.top, picture.bottom };
    int vertical = edge >= 2, upper = edge & 1; s32 limit = limits[edge];
    ClipPoint *start = to; const ClipPoint *a = from + n - 1;
    for (const ClipPoint *b = from; b < from + n; a = b++) {
        s32 da = (vertical ? a->y : a->x) - limit, db = (vertical ? b->y : b->x) - limit;
        if (upper ? da <= 0 : da >= 0) corner_copy(to++, a, how);
        if ((da < 0 && db > 0) || (da > 0 && db < 0)) side_cross(to++, a, b, da, db, vertical, limit, how);
    }
    return (s32)(to - start);
}

/* ---- drawing ---- */
static u32 *put_corner(u32 *o, const ClipPoint *p, const Paint *paint, u32 uv_upper) {
    *o++ = (u32)p->y << 16 | ((u32)p->x & 0xffff);
    if (paint->how & TEXTURE) *o++ = (uv_upper & 0xffff0000) | p->uv;
    return o;
}
static void put(const ClipPoint *p, s32 n, const Paint *paint) {
    int colours = paint->how & COLOURS, texture = paint->how & TEXTURE, size = 1 + !!colours + !!texture;
    u32 *slot = depth_slots + ((u32)paint->depth >> depth_shift), command = paint->command;
    int first = colours && !texture ? n - 1 : 0;
#define P(i) (&p[(first + (i)) % n])
    if (colours) command = (command & 0xff000000) | (P(0)->colour & 0xffffff);
    const ClipPoint *b = P(1);
    for (int i = 2; i < n; i += 2) {                        /* in pieces of four corners, or three at the end */
        int four = i + 1 < n; s32 words = (four ? 4 : 3) * size + !colours; u32 *o = packet_alloc(words + 1);
        *o = (u32)words << 24; ot_link(slot, o);
        o[1] = four ? command | 0x08000000 : command & ~0x08000000u;
        o = put_corner(o + 2, P(0), paint, paint->uv0);
        if (colours) *o++ = b->colour;
        o = put_corner(o, b, paint, paint->uv1);
        if (four) { b = P(i + 1); if (colours) *o++ = b->colour; o = put_corner(o, b, paint, 0); }
        if (colours) *o++ = P(i)->colour;
        put_corner(o, P(i), paint, 0);
    }
#undef P
}

void polygon_cut(s32 n, const Paint *paint, s32 edges) {
    ClipPoint *from = clip_points, *to = clip_points_2;
    if (n < 3) return;
    for (int i = 0; i < 4; i++) {
        if (!(edges >> i & 1)) continue;
        n = edge_cut(from, to, n, i, paint->how);
        if (n < 3) return;
        ClipPoint *t = from; from = to; to = t;
    }
    if (!(paint->how & SPLIT)) { put(from, n, paint); return; }
    for (int i = 0; i < n; i++) {
        ClipPoint p = from[i];
        split_points[i].x = (s16)p.x; split_points[i].y = (s16)p.y; split_points[i].uv = p.uv; split_points[i].depth = p.depth;
    }
    split_draw(n, paint);
}
void polygon_draw(s32 n, const Paint *paint) {
    Bounds b;
    if (n < 3) return;
    bounds_start(&b);
    for (int i = 0; i < n; i++) bounds_add(&b, clip_points[i].x, clip_points[i].y);
    s32 edges = bounds_edges(&b);
    if (edges >= 0) polygon_cut(n, paint, edges);
}

/* Four corners on the screen, in the current depth slot */
static void set_corners(const Point *a, const Point *b, const Point *c, const Point *d) {
    const Point *p[4] = { a, b, c, d };
    for (int i = 0; i < 4; i++) { clip_points[i].x = p[i]->x; clip_points[i].y = p[i]->y; }
}
void quad_flat(const Point *a, const Point *b, const Point *c, const Point *d, u32 colour) {
    Paint paint = { fixed_depth, (colour & 0xffffff) | 0x20000000 };
    set_corners(a, b, c, d);
    polygon_draw(4, &paint);
}
void quad_smooth(const Point *a, const Point *b, const Point *c, const Point *d, u32 ca, u32 cb, u32 cc, u32 cd) {
    Paint paint = { fixed_depth, 0x30000000, 0, 0, COLOURS };
    set_corners(a, b, c, d);
    clip_points[0].colour = ca; clip_points[1].colour = cb; clip_points[2].colour = cc; clip_points[3].colour = cd;
    polygon_draw(4, &paint);
}
