/* Lists of 3D polygons, cut where they leave the picture or come too close to the eye (polygons.c draws those that need no cutting) */
#include "clip.h"

/* What a polygon of each kind is made of, in words: corner numbers, colours, places in the texture.
   Kinds 26 and 27 have two sets of those places; the first is used when the polygon is cut up. */
typedef struct { u8 corners, how, uv, size; } Kind;
static const Kind kinds[28] = {
    [10] = { 3, 0, 0, 3 }, [12] = { 3, TEXTURE, 3, 5 }, [14] = { 3, COLOURS, 0, 5 }, [16] = { 3, COLOURS | TEXTURE, 5, 7 },
    [18] = { 4, 0, 0, 3 }, [20] = { 4, TEXTURE, 3, 6 }, [22] = { 4, COLOURS, 0, 6 }, [24] = { 4, COLOURS | TEXTURE, 6, 9 },
    [26] = { 3, TEXTURE | SPLIT, 5, 8 }, [27] = { 4, TEXTURE | SPLIT, 6, 9 } };

/* Corners 0, 1, 2 are the triangle projected first. A quad goes round 0, 1, 2, 3; one with colours goes round 0, 1, 3, 2,
   because it is cut as two triangles: 0, 1, 2 and 1, 2, 3. */
typedef struct { int corners, how, pair, stale; const Vertex *v[4]; u32 colour[4], uv[4], split_uv[4], xy[4]; s32 z[4]; Paint paint; } Polygon;

#define LOW(w) ((u32)(w) & 0xffff)
#define HIGH(w) ((u32)(w) >> 16)
static void read_uv(Polygon *q, const Kind *k, const s32 *p, u32 *uv, int word) {
    uv[0] = (u32)p[word]; uv[1] = (u32)p[word + 1];
    if (q->corners == 4) { uv[2 + q->pair] = LOW(p[word + 2]); uv[3 - q->pair] = HIGH(p[word + 2]); }
    else uv[2] = word + 3 == k->size ? LOW(p[word + 2]) : HIGH(p[1]);           /* the last place is where there is room for it */
}
static void read_polygon(Polygon *q, const Kind *k, const s32 *p, const Vertex *v) {
    q->corners = k->corners; q->how = k->how; q->pair = k->corners == 4 && k->how & COLOURS;
    q->v[0] = &v[LOW(p[0])]; q->v[1] = &v[HIGH(p[0])]; q->v[2 + q->pair] = &v[LOW(p[1])];
    if (q->corners == 4) q->v[3 - q->pair] = &v[HIGH(p[1])];
    q->paint.command = q->colour[0] = (u32)p[2]; q->paint.how = k->how & ~SPLIT;
    if (k->how & COLOURS) for (int i = 1; i < q->corners; i++) q->colour[q->pair && i > 1 ? 5 - i : i] = (u32)p[2 + i];
    if (k->how & TEXTURE) read_uv(q, k, p, q->uv, k->uv);
    if (k->how & SPLIT) read_uv(q, k, p, q->split_uv, 3);
    if (k->how == (COLOURS | TEXTURE) && q->corners == 3) q->colour[0] &= 0xffffff;
}

/* The usual case: nothing to cut */
static void put_plain(const Polygon *q) {
    static const u8 order[2][4] = { { 0, 1, 3, 2 }, { 0, 1, 2, 3 } };
    int n = q->corners, colours = q->how & COLOURS, texture = q->how & TEXTURE;
    s32 words = n * (1 + !!colours + !!texture) + !colours; u32 *o = packet_alloc(words + 1);
    *o = (u32)words << 24; ot_link(&depth_slots[q->paint.depth >> depth_shift], o);
    *++o = q->paint.command; o++;
    for (int j = 0; j < n; j++) {
        int i = n == 4 ? order[q->pair][j] : j;
        if (colours && i) *o++ = q->colour[i];
        *o++ = q->xy[i];
        if (texture) *o++ = q->uv[i];
    }
}

static ClipPoint *place_of(const Polygon *q, int i) { return q->pair && i == 3 ? &clip_spare[3] : &clip_points[i]; }
static s32 edges_crossed(const Polygon *q) {
    Bounds b; bounds_start(&b);
    for (int i = 0; i < q->corners; i++) bounds_add(&b, place_of(q, i)->x, place_of(q, i)->y);
    return bounds_edges(&b);
}
static void place_projected(const Polygon *q) {
    for (int i = 0; i < q->corners; i++) { ClipPoint *c = place_of(q, i); c->x = (s16)q->xy[i]; c->y = (s16)(q->xy[i] >> 16); }
}

/* The original sets the depths before it knows whether the polygon is outside, and forgets them for textured triangles in
   draw_wide: those are cut with the depths of an earlier polygon. Texture places near the edges are a little off, as on the PS1. */
static void set_depths(const Polygon *q) { if (q->how & TEXTURE) for (int i = 0; i < q->corners; i++) place_of(q, i)->depth = (u16)q->z[i]; }

/* Draws the polygon that place_of has the corners of. edges: -1 to find out again which are crossed. */
static void draw(const Polygon *q, s32 edges) {
    const Paint *paint = &q->paint; const u32 *uv = q->how & SPLIT && (q->corners == 4 || paint->how & SPLIT) ? q->split_uv : q->uv;
    for (int i = 0; i < q->corners; i++) {
        ClipPoint *c = place_of(q, i);
        if (q->how & COLOURS) c->colour = q->colour[i];
        if (q->how & TEXTURE) c->uv = (u16)uv[i];
    }
    if (!q->stale) set_depths(q);
    if (!q->pair) { if (edges < 0) polygon_draw(q->corners, paint); else polygon_cut(q->corners, paint, edges); return; }
    corner_copy(&clip_spare[1], &clip_points[1], q->how); corner_copy(&clip_spare[2], &clip_points[2], q->how);
    if (edges < 0) polygon_draw(3, paint); else polygon_cut(3, paint, edges);
    for (int i = 0; i < 3; i++) corner_copy(&clip_points[i], &clip_spare[i + 1], q->how);
    if (edges < 0) polygon_draw(3, paint); else polygon_cut(3, paint, edges);
}

static s32 clip_cross(int a, int b, int c) { return cross_product((const Point *)&clip_points[a], (const Point *)&clip_points[b], (const Point *)&clip_points[c]); }

/* Some corners too wide for the quick projection. unknown: whether it is seen from the front */
static void draw_wide(Polygon *q, int unknown) {
    int textured = q->corners == 3 && q->how & TEXTURE, find = q->how == (COLOURS | TEXTURE) || (q->how & SPLIT && unknown); s32 edges = -1;
    if (textured && q->how == TEXTURE) q->stale = 1; else set_depths(q);
    if (!find && !(q->how & SPLIT)) { place_projected(q); edges = edges_crossed(q); if (edges < 0) return; }
    for (int i = 0; i < q->corners; i++) corner_place(place_of(q, i), q->v[i]);
    if (unknown && clip_cross(0, 1, 2) >= !!textured) return;
    if (!find && q->how & SPLIT) { edges = edges_crossed(q); if (edges < 0) return; }
    draw(q, edges);
}

/* Some corners too close to the eye, or behind it */
static void draw_near(const Polygon *q, int unknown) {
    const Paint *paint = &q->paint; const u32 *uv = q->how & SPLIT ? q->split_uv : q->uv; s32 n = q->corners;
    for (int i = 0; i < n; i++) {
        ViewPoint *p = &view_points[i];
        if (q->how & COLOURS) p->colour = q->colour[i];
        if (q->how & TEXTURE) p->uv = (u16)uv[i];
        corner_view(p, q->v[i]);
    }
    if (q->pair) {
        s32 kept = near_cut(3, q->how);
        if (kept < 3 || polygon_area(kept) >= 0) kept = 0;
        for (int i = 0; i < kept; i++) corner_copy(&clip_spare[i], &clip_points[i], q->how);
        view_points[0] = view_points[3];
        n = near_cut(3, q->how);
        if (n >= 3 && polygon_area(n) > 0) polygon_draw(n, paint);
        for (int i = 0; i < kept; i++) corner_copy(&clip_points[i], &clip_spare[i], q->how);
        polygon_draw(kept, paint);
        return;
    }
    n = near_cut(n, q->how);
    if (q->how == (COLOURS | TEXTURE)) { if (clip_cross(0, 1, 2) > 0 && (n < 4 || clip_cross(0, 2, 3) > 0)) return; }
    else if (unknown && polygon_area(n) >= 0) return;
    polygon_draw(n, paint);
}

static s32 screen_area(u32 a, u32 b, u32 c) {
    s32 ax = (s16)a, ay = (s16)(a >> 16);
    return ((s16)b - ax) * ((s16)(c >> 16) - ay) - ((s16)c - ax) * ((s16)(b >> 16) - ay);
}
static void draw_one(Polygon *q) {
    s32 area = -0x7fffffff - 1, near = 0, depth = 0, edges = 0; u32 all = 0; int n = q->corners, cut = 0;
    project_triangle(q->v[0], q->v[1], q->v[2]);
    u32 flags = project_flags(); int unknown = flags >> 31, wide = unknown;
    if (unknown) { if ((n == 3 || !q->how) && flags >> 16 & 0x7fc0) return; }
    else { area = projected_area(); if (area >= 0) return; }
    for (int i = 0; i < 3; i++) { q->xy[i] = projected_xy(i); q->z[i] = projected_depth(i); }
    if (n == 4) {
        project_corner(q->v[3]); q->xy[3] = projected_xy(2); q->z[3] = projected_depth(2); wide |= (int)(project_flags() >> 31);
        if (unknown && !q->how) near = (s32)((u32)(u16)q->v[3]->y << 16 | (u16)q->v[3]->x) - (q->z[0] < near_limit);     /* the original counts this place instead of corner 0 */
    }
    for (int i = 0; i < n; i++) { if (q->z[i] > depth) depth = q->z[i]; near += q->z[i] < near_limit; all |= q->xy[i]; }
    if (depth > far_limit) return;
    q->paint.depth = depth; q->stale = 0;
    if (!wide && all & outside_bits) {
        if (n == 4 || q->how == TEXTURE) set_depths(q);
        place_projected(q); edges = edges_crossed(q);
        if (edges < 0) return;
        cut = edges || n == 4;
        if (q->pair && q->how & TEXTURE) edges = -1;        /* each half finds its own */
    }
    if (q->how & SPLIT) {                                   /* near and large: cut up, or the texture would bend */
        if (n == 4 && !wide) area += screen_area(q->xy[0], q->xy[2], q->xy[3]);
        if (unknown || (depth < split_depth && (wide || area < split_area))) q->paint.how |= SPLIT;
        const u32 *uv = q->paint.how & SPLIT || n == 4 ? q->split_uv : q->uv;
        q->paint.uv0 = uv[0]; q->paint.uv1 = uv[1];
    } else if (q->how & TEXTURE) { q->paint.uv0 = q->uv[0]; q->paint.uv1 = q->uv[1]; }

    if (wide) { if (!near) draw_wide(q, unknown); else if (near != n) draw_near(q, unknown); }
    else if (cut) draw(q, edges);
    else if (q->paint.how & SPLIT) {
        for (int i = 0; i < n; i++) { SplitPoint *s = &split_points[i]; s->x = (s16)q->xy[i]; s->y = (s16)(q->xy[i] >> 16); s->uv = (u16)q->split_uv[i]; s->depth = (u16)q->z[i]; }
        split_draw(n, &q->paint);
    } else put_plain(q);
}

/* Draws a list of n polygons of one kind and returns the end of the list */
const s32 *polygons_cut(int kind, const s32 *p, s32 n, const Vertex *v) {
    const Kind *k = &kinds[kind]; Polygon q = { 0 };
    for (; n; n--, p += k->size) { read_polygon(&q, k, p, v); draw_one(&q); }
    return p;
}
