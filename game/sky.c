/* The sky: a picture or bands of colour that turn with the camera, and far away hills */
#include "game.h"
#define SIN(a) sine[(a) & 4095]
#define COS(a) sine[((a) + 1024) & 4095]
enum { SKY_PICTURE = 3, SKY_BANDS = 4 };
enum { MODEL_STORM = 24, MODEL_QUAKE = 25 };
#define HALF_WIDTH 224                       /* the sky is wider than the screen: it can lean over */
#define PIECE 32

typedef struct { s32 x, y, sin, cos; } Lean;   /* where the horizon is on screen, and how it leans */
static Point lean_point(const Lean *l, s32 x, s32 y) {
    Point p; p.x = ((x * l->cos - y * l->sin) >> 12) + l->x; p.y = ((x * l->sin + y * l->cos) >> 12) + l->y; return p;
}

/* mode: 0 with 16 colours, 1 with 256 */
static void sky_picture(const Position *c, const Sky *sky, const Lean *l, s32 mode) {
    u32 palette = (u32)(sky->palette_y << 6 | sky->palette_x >> 4) << 16; s32 turned = ((-c->heading & 4095) >> 2) - HALF_WIDTH;
    for (s32 x = -HALF_WIDTH; x < HALF_WIDTH; x += PIECE, turned += PIECE) {
        s32 at = turned & (sky->width - 1), into = at & (PIECE - 1), column = at - into, u, page, w = column + PIECE == sky->width ? PIECE - 1 : PIECE;
        if (mode) { u = sky->u * 2 + column; page = u >> 7; u &= 127; } else { u = sky->u * 4 + column; page = u >> 8; u &= 255; }
        s32 left = x - into, top = sky->bottom - sky->height; u32 v = (sky->v & 255) << 8, v_end = ((sky->v & 255) + sky->height - 1) << 8, *p = packet_alloc(10);
        Point a = lean_point(l, left, top), b = lean_point(l, left, sky->bottom), d = lean_point(l, left + PIECE, top), e = lean_point(l, left + PIECE, sky->bottom);
        p[0] = 0x09000000; p[1] = 0x2d000000;
        p[2] = POINT_XY(a); p[3] = palette | v | (u32)u;
        p[4] = POINT_XY(b); p[5] = (u32)(mode << 7 | sky->v >> 8 << 4 | page) << 16 | v_end | (u32)u;
        p[6] = POINT_XY(d); p[7] = v | (u32)(u + w);
        p[8] = POINT_XY(e); p[9] = v_end | (u32)(u + w);
        packet_put_here(p);
    }
}
static void band(const Lean *l, s32 y0, s32 y1, u32 c0, u32 c1) {
    Point a = lean_point(l, 512, y0), b = lean_point(l, -512, y0), c = lean_point(l, -512, y1), d = lean_point(l, 512, y1);
    if (c0 == c1) quad_flat(&a, &b, &c, &d, c0); else quad_smooth(&a, &b, &c, &d, c0, c0, c1, c1);
}
static void band_smooth(const Lean *l, s32 y0, s32 y1, u32 c0, u32 c1) {
    Point a = lean_point(l, 512, y0), b = lean_point(l, -512, y0), c = lean_point(l, -512, y1), d = lean_point(l, 512, y1);
    quad_smooth(&a, &b, &c, &d, c0, c0, c1, c1);
}
/* Four colours: high up, at the horizon from above and from below, and deep down */
static void sky_bands(const Position *c, const Sky *sky, const Lean *l) {
    s32 up = c->nose & 4095; const u32 *colour = sky->colours; u32 rest = up > 1024 && up < 3072 ? colour[0] : colour[3];
    area_clear(rest);
    if (rest != colour[0]) band(l, -512, -120, colour[0], colour[0]);
    if (colour[0] != colour[1] || rest != colour[0]) band_smooth(l, -120, 0, colour[0], colour[1]);
    if (colour[3] != colour[2] || rest != colour[2]) band_smooth(l, 0, 120, colour[2], colour[3]);
    if (rest != colour[3]) band(l, 120, 512, colour[3], colour[3]);
}

static void turn_to(const Position *c) { matrix_turn_x(-c->nose); matrix_turn_y(-c->bank); matrix_turn_z(-c->heading); }
static void turning_sky(s32 time, s32 model) {
    matrix_push();
    matrix_turn_z(time * (4096 / storm_length)); matrix_turn_x(time * (3072 / storm_length)); matrix_turn_y(time * (2048 / storm_length));
    model_draw(models, model, 0);
    matrix_pop();
}
/* Where two far points on the horizon are on screen */
static void find_horizon(const Position *c, Lean *l) {
    static const Vertex origin = { 0, 0, 0, 0 };
    s32 back = SIN(c->heading + 2048) * 32767 >> 12, side = COS(c->heading) * 32767 >> 12, front = SIN(c->heading) * 32767 >> 12;
    matrix_push();
    matrix_use(16383); turn_to(c); matrix_move(-c->x, -c->z, -c->y);
    matrix_push(); matrix_move(c->x + back, c->z + side, 0); project_corner(&origin); u32 a = projected_xy(2); matrix_pop();
    matrix_move(c->x + back + side, c->z + side + front, 0); project_corner(&origin); u32 b = projected_xy(2);
    matrix_pop();
    s32 lean = ANGLE(((s32)b >> 16) - ((s32)a >> 16), (s16)b - (s16)a);
    l->x = (s16)a; l->y = (s32)a >> 16; l->sin = SIN(lean); l->cos = COS(lean);
}
void sky_draw(const Position *c) {
    if (storm_time) { turning_sky(storm_time, MODEL_STORM); return; }
    if (quake_time) { turning_sky(quake_time, MODEL_QUAKE); return; }
    const Sky *sky = ground_places->sky; Lean l;
    if (sky->flags & (SKY_PICTURE | SKY_BANDS)) {
        find_horizon(c, &l);
        if (sky->flags & SKY_PICTURE) sky_picture(c, sky, &l, (sky->flags & SKY_PICTURE) - 1);
        if (sky->flags & SKY_BANDS) sky_bands(c, sky, &l);
    }
    if (!sky->hills) return;
    matrix_push();
    turn_to(c); matrix_move(-c->x * sky->move_x >> 12, -c->z * sky->move_z >> 12, -c->y * sky->move_y >> 12);
    model_draw(sky->hills, 0, 0);
    for (s32 n = 1; n < sky->hills->count; n++) model_draw_cut(sky->hills, n, 0);
    matrix_pop();
}
