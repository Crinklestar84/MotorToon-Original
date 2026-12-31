/* Large textured polygons, cut up into small pieces: the PS1 draws textures without regard to distance, which shows on large ones.
   The polygon is walked from its first and last corners at once. Each side is divided into 1, 2, 4 or 8 parts, and strips
   are drawn between rows of points that go from one side to the other. */
#include "clip.h"

/* Divides the line a-b, writing the points to `to`. Returns the number of parts. */
static s32 divide(SplitPoint *to, const SplitPoint *a, const SplitPoint *b) {
    s32 w = a->x - b->x, h = a->y - b->y, parts = 1;
    if (w < 0) w = -w;
    if (h < 0) h = -h;
    s32 length = w + h - ((w < h ? w : h) >> 1);
    for (; length > split_near && parts < 8; length >>= 1) parts *= 2;
    to[0] = *a; to[parts] = *b;
    for (s32 step = parts >> 1; step; step >>= 1)
        for (SplitPoint *p = to; p < to + parts; p += 2 * step) {
            /* the middle on the screen; its place in the texture depends on the depths of both ends */
            const SplitPoint *q = p + 2 * step; SplitPoint *m = p + step;
            Mix x = { { p->depth }, { 0, uv_spread(p->uv) } }, y = { { q->depth }, { 0, uv_spread(q->uv) } };
            s32 dx = p->depth, dy = -q->depth, half, last = 0;
            while ((half = (dx + dy) >> 1) != 0 && half != last) {
                if ((half ^ (s32)y.packed[1]) > 0) { dx = half; mix_middle(&x, &x, &y); } else { dy = half; mix_middle(&y, &x, &y); }   /* the original compares with the texture place, not the depth */
                last = half;
            }
            mix_middle(&x, &x, &y);
            m->x = (s16)((p->x + q->x) >> 1); m->y = (s16)((p->y + q->y) >> 1); m->uv = (u16)uv_packed(x.packed[1]); m->depth = (u16)x.v[0];
        }
    return parts;
}

#define XY(p) ((u32)(u16)(p)->y << 16 | (u16)(p)->x)
static void put(const Paint *paint, const SplitPoint *a, const SplitPoint *b, const SplitPoint *c, const SplitPoint *d) {     /* d: 0 for three corners */
    u32 *o = packet_alloc(d ? 10 : 8);
    *o = d ? 0x09000000 : 0x07000000; ot_link(depth_slots + ((u32)paint->depth >> depth_shift), o);
    o[1] = d ? paint->command | 0x08000000 : paint->command & ~0x08000000u;
    o[2] = XY(a); o[3] = (paint->uv0 & 0xffff0000) | a->uv;
    o[4] = XY(b); o[5] = (paint->uv1 & 0xffff0000) | b->uv;
    o[6] = XY(c); o[7] = c->uv;
    if (d) { o[8] = XY(d); o[9] = d->uv; }
}
/* Fills the sliver between a divided line and the straight one, which a neighbour that is not divided may have */
static void put_sliver(const Paint *paint, const SplitPoint *p, s32 parts) {
    if (parts < 2 || p[0].x == p[parts].x || p[0].y == p[parts].y) return;
    const SplitPoint *b = p + 1;
    for (s32 i = 2; i <= parts; i += 2) {
        if (i == parts) put(paint, p, b, p + i, 0); else put(paint, p, b, p + i + 1, p + i);
        b = p + i + 1;
    }
}
/* Between two rows, which may have different numbers of points */
static void put_strip(const Paint *paint, const SplitPoint *a, s32 na, const SplitPoint *b, s32 nb) {
    if (nb < na) { const SplitPoint *t = a; s32 n = na; a = b; b = t; na = nb; nb = n; }
    s32 rest = nb >> 1;
    for (s32 i = 0; i < nb; i++, b++) {
        rest -= na;
        if (rest >= 0) put(paint, a, b + 1, b, 0);
        else { put(paint, a, a + 1, b, b + 1); a++; rest += nb; }
    }
}

void split_draw(s32 n, const Paint *paint) {
    const SplitPoint *first = split_points, *last = split_points + n - 1, *left = split_left, *right;
    SplitPoint *row = split_rows[0], *next = split_rows[1];
    if (n < 3) return;
    s32 rights = divide(split_right, last - 1, last); put_sliver(paint, split_right, rights);
    last--; right = split_right + rights;                   /* this side is used from its far end */
    s32 lefts = divide(split_left, first, first + 1); put_sliver(paint, split_left, lefts);
    first++;
    s32 count = divide(row, left, right); put_sliver(paint, row, count);
    for (;;) {
        left++; lefts--; right--; rights--;
        if (!rights) {
            if (last == first) { put_strip(paint, row, count, left, lefts); return; }
            rights = divide(split_right, last - 1, last); put_sliver(paint, split_right, rights);
            last--; right = split_right + rights;
        }
        if (!lefts) {
            if (last == first) { put_strip(paint, row, count, split_right, rights); return; }
            lefts = divide(split_left, first, first + 1); put_sliver(paint, split_left, lefts);
            first++; left = split_left;
        }
        s32 below = divide(next, left, right);
        put_strip(paint, row, count, next, below);
        SplitPoint *t = row; row = next; next = t; count = below;
    }
}
