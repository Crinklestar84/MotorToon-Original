/* The polygons of 3D models. A model lists them by kind; each kind has its own record:
     word 0 and 1  the numbers of the corners, 16 bits each
     word 2...     one colour, or one for each corner (smooth)
     word uv...    where in the texture the corners are: two whole words (with palette and page), then 16 bits for each other corner */
#include "game.h"

static const s32 *polygons(const s32 *p, s32 n, const Vertex *v, int corners, int smooth, int uv, int size) {
    static const u8 order[2][4] = { { 0, 1, 2 }, { 0, 1, 3, 2 } };           /* the PS1 wants four corners in the shape of a Z */
    u32 *out = packet_next;
    for (; n; n--, p += size) {
        u32 a = (u32)p[0], b = (u32)p[1], xy[4];
        project_triangle(v + (a & 0xffff), v + (a >> 16), v + (b & 0xffff));
        if ((s32)project_flags() < 0 || projected_area() >= 0) continue;    /* too near, or seen from behind */
        for (int i = 0; i < 3; i++) xy[i] = projected_xy(i);
        if (corners == 4 || (smooth && uv)) out[1] = (u32)p[2];              /* like the original, also when it is not drawn after all */
        if (corners == 4) {
            out[2] = xy[0];
            project_corner(v + (b >> 16));
            if ((s32)project_flags() < 0) continue;
            xy[3] = projected_xy(2); out[3 + smooth + (uv != 0)] = xy[1];
        }
        s32 depth = projected_average(corners);
        if (depth > far_limit) continue;
        u32 *o = out + 1;
        for (int i = 0; i < corners; i++) {
            int c = order[corners - 3][i];
            if (i == 0 || smooth) *o++ = (u32)p[2 + c];
            *o++ = xy[c];
            if (!uv) continue;
            if (c < 2) *o++ = (u32)p[uv + c];
            else if (uv + 2 >= size) *o++ = b >> 16;                         /* no word left for it: it is beside corner 2 */
            else *o++ = c == 3 ? (u32)p[uv + 2] >> 16 : (u32)p[uv + 2] & 0xffff;
        }
        *out = (u32)(o - out - 1) << 24;
        ot_link(depth_slots + (depth >> depth_shift), out);
        out = o;
    }
    packet_next = out;
    return p;
}
#define KIND(number, corners, smooth, uv, size) const s32 *polygons_##number(const s32 *p, s32 n, const Vertex *v) { return polygons(p, n, v, corners, smooth, uv, size); }
KIND(10, 3, 0, 0, 3)
KIND(12, 3, 0, 3, 5)
KIND(14, 3, 1, 0, 5)
KIND(16, 3, 1, 5, 7)
KIND(18, 4, 0, 0, 3)
KIND(20, 4, 0, 3, 6)
KIND(22, 4, 1, 0, 6)
KIND(24, 4, 1, 6, 9)
KIND(26, 3, 0, 5, 8)                                                        /* 26 and 27 also have directions for lighting, which are not used here */
KIND(27, 4, 0, 6, 9)
