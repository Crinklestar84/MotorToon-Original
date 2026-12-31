/* PC, bonus games: Sony's 3D library, all but the models: the two screens, the view, the light, and the order of what is drawn. */
#include "bonus_pc.h"
#include <stdlib.h>
#include <math.h>
#include <stddef.h>
enum { MOST_X = 1023, MOST_Y = 511, BY_CHIP = 4, KEPT_VIEWS = 20, FOG_FROM = 0x1400000, LINE_CLOCK = 0x1f801110, TURN = 4096, QUARTER = 1024 };
static struct { s32 w, h; int side, by_chip; s16 x[2], y[2]; s16 middle_x, middle_y; Box limits; ScreenShown shown; ScreenDrawn drawn; } screen;
static Matrix views[KEPT_VIEWS]; static int views_kept;
s32 screen_size(int up) { return up ? screen.h : screen.w; }
s32 screen_middle(int up) { return (s16)(gte_readc(up ? 25 : 24) >> 16); }
s32 view_distance_now(void) { return (s32)(gte_readc(26) & 0xffff); }

/* ---- to the chip ---- */
void image_send(const Box *to, const void *data) { image_put(&to->x, data); }
static u32 told(u32 what) { gpu_gp1(0x10000000 | what); return 0xe0000000 | what << 24 | (gpu_read() & 0xffffff); }
/* the chip's own way only knows columns of 16 dots: else a rectangle is drawn, for a moment without limits */
void area_clear(const Box *a, s32 r, s32 g, s32 b) {
    u32 colour = (u32)(b & 255) << 16 | (u32)(g & 255) << 8 | (u32)(r & 255), at = (u16)a->x | (u32)(u16)a->y << 16, size = (u16)a->w | (u32)(u16)a->h << 16, kept[3];
    if (!((a->x | a->w) & 63)) { gpu_gp0(0x02000000 | colour); gpu_gp0(at); gpu_gp0(size); return; }
    for (u32 i = 0; i < 3; i++) kept[i] = told(3 + i);
    gpu_gp0(0xe3000000); gpu_gp0(0xe4000000 | MOST_Y << 10 | MOST_X); gpu_gp0(0xe5000000);
    gpu_gp0(0x60000000 | colour); gpu_gp0(at); gpu_gp0(size);
    for (int i = 0; i < 3; i++) gpu_gp0(kept[i]);
}
static u32 corner(s32 x, s32 y) { x = x < 0 ? 0 : x > MOST_X ? MOST_X : x; y = y < 0 ? 0 : y > MOST_Y ? MOST_Y : y; return (u32)y << 10 | (u32)x; }
void screen_draw_on(const ScreenDrawn *s) {
    const Box *l = &s->limits, *t = &s->texture_window;
    gpu_gp0(0xe3000000 | corner(l->x, l->y)); gpu_gp0(0xe4000000 | corner(l->x + l->w - 1, l->y + l->h - 1));
    gpu_gp0(0xe5000000 | (u32)(s->y & 0x7ff) << 11 | (u32)(s->x & 0x7ff));
    gpu_gp0(0xe1000000 | (s->dither ? 0x200 : 0) | (s->to_shown ? 0x400 : 0) | (s->page & 0x9ff));
    gpu_gp0(0xe2000000 | (u32)(t->y & 255) >> 3 << 15 | (u32)(t->x & 255) >> 3 << 10 | (u32)(-t->h & 255) >> 3 << 5 | (u32)(-t->w & 255) >> 3);
    gpu_gp0(0xe6000000);
    if (s->clear) {
        u32 colour = (u32)s->b << 16 | (u32)s->g << 8 | s->r; int exact = !((l->x | l->w) & 63);         /* the fast way only knows whole 64s */
        gpu_gp0((exact ? 0x02000000u : 0x60000000u) | colour);
        gpu_gp0(exact ? (u16)l->x | (u32)(u16)l->y << 16 : (u16)(l->x - s->x) | (u32)(u16)(l->y - s->y) << 16); gpu_gp0((u16)l->w | (u32)(u16)l->h << 16);
    }
}
void screen_show(const ScreenShown *s) { display_use(&s->shown.x); }
void packets_go(const u32 *first) { chip_draw(first); }

/* ---- two screens: one is shown while the other is drawn ---- */
void screen_shown_make(ScreenShown *s, s32 x, s32 y, s32 w, s32 h) { memset(s, 0, sizeof *s); s->shown.x = (s16)x; s->shown.y = (s16)y; s->shown.w = (s16)w; s->shown.h = (s16)h; }
void screen_drawn_make(ScreenDrawn *s, s32 x, s32 y, s32 w, s32 h) {
    memset(s, 0, offsetof(ScreenDrawn, list));
    s->limits.x = (s16)x; s->limits.y = (s16)y; s->limits.w = (s16)w; s->limits.h = (s16)h; s->x = (s16)x; s->y = (s16)y; s->page = 10; s->dither = 1;
}
static void limits_use(void) {
    screen.drawn.limits = screen.limits;
    screen.drawn.limits.x = (s16)(screen.limits.x + screen.x[screen.side]); screen.drawn.limits.y = (s16)(screen.limits.y + screen.y[screen.side]);
    screen_draw_on(&screen.drawn);
}
static void middle_use(void) {
    if (screen.by_chip) {
        screen.drawn.x = (s16)(screen.middle_x + screen.x[screen.side]); screen.drawn.y = (s16)(screen.middle_y + screen.y[screen.side]);
        view_centre(0, 0); screen_draw_on(&screen.drawn);
    } else view_centre(screen.middle_x + screen.x[screen.side], screen.middle_y + screen.y[screen.side]);
}
void screens_start(s32 w, s32 h, s32 interlaced, s32 dither, s32 colours_24) {
    chip_reset(0);
    memset(&screen.shown, 0, sizeof screen.shown); memset(&screen.drawn, 0, sizeof screen.drawn);
    screen.drawn.dither = (u8)dither; screen_draw_on(&screen.drawn);
    screen.shown.shown.w = (s16)w; screen.shown.shown.h = (s16)h; screen.shown.interlaced = interlaced & 1; screen.shown.colours_24 = (u8)colours_24; screen.by_chip = interlaced & BY_CHIP;
    screen_show(&screen.shown);
    geometry_start(); fog_colour(0, 0, 0); view_centre(0, 0);
    views_kept = 0; screen.side = 0; screen.w = (u16)w; screen.h = (u16)h; screen.middle_x = screen.middle_y = 0; memset(screen.x, 0, sizeof screen.x); memset(screen.y, 0, sizeof screen.y);
    screen.limits.x = screen.limits.y = 0; screen.limits.w = (s16)w; screen.limits.h = (s16)h;
    limits_use(); middle_use();
}
void screens_at(s32 x0, s32 y0, s32 x1, s32 y1) { screen.x[0] = (s16)x0; screen.x[1] = (s16)x1; screen.y[0] = (s16)y0; screen.y[1] = (s16)y1; limits_use(); middle_use(); }
void screens_limits(const Box *b) { screen.limits = *b; limits_use(); }
s32 screen_drawn(void) { return screen.side; }
void screen_swap(void) {
    screen.shown.shown.x = screen.x[screen.side]; screen.shown.shown.y = screen.y[screen.side];
    screen_show(&screen.shown); display_mask(1);
    screen.side ^= 1; limits_use(); middle_use();
}
void lines_start(void) { clock_set(0xf2000001u, -1, 0x2000); clock_start(0xf2000001u); }
void lines_restart(void) { wr32(LINE_CLOCK, 0); }
s32 lines_passed(void) { return ticks_low(0xf2000001u); }
s32 messages_open(s32 x, s32 y, s32 w, s32 h, s32 clear, s32 most) { (void)x; (void)y; (void)w; (void)h; (void)clear; (void)most; return 0; }         /* only for the makers */

/* ---- what is drawn, sorted by distance ---- */
void order_clear_from(s32 from, s32 depth, Order *o) {
    u32 n = 1u << o->bits;
    o->from = (u32)from & 0xffff; o->depth = (u32)depth & 0xffff; o->first = o->slots + n - 1;
    o->slots[0] = 0xffffff; for (u32 i = 1; i < n; i++) o->slots[i] = (u32)(size_t)&o->slots[i - 1] & 0xffffff;
}
void order_draw(Order *o) { chip_draw(o->first); }

/* ---- the view and the light: the 3D chip's own numbers ---- */
void models_start(void) { screen.middle_x = (s16)(screen.w / 2); screen.middle_y = (s16)(screen.h / 2); middle_use(); }
void models_near(s32 depth) { (void)depth; }                                  /* the original keeps it, and never looks at it for these models */
void matrix_push(void) { if (views_kept < KEPT_VIEWS) view_get(&views[views_kept++]); }
void matrix_pop(void) { if (views_kept) view_set(&views[--views_kept]); }
void lights_colours(const Matrix *m) { u32 c[5]; memcpy(c, m, sizeof c); for (int i = 0; i < 5; i++) gte_writec(16 + i, c[i]); }
static void colour_put(int first, s32 r, s32 g, s32 b) { gte_writec(first, (u32)r << 4); gte_writec(first + 1, (u32)g << 4); gte_writec(first + 2, (u32)b << 4); }
void light_back(s32 r, s32 g, s32 b) { colour_put(13, r, g, b); }
void fog_colour(s32 r, s32 g, s32 b) { colour_put(21, r, g, b); }
void fog_near(s32 near_, s32 screen_) { gte_writec(27, (u32)(-near_ * 320 / screen_)); gte_writec(28, FOG_FROM); }
void fog_far(s32 far_, s32 screen_) { gte_writec(27, (u32)(-far_ * 64 / screen_)); gte_writec(28, FOG_FROM); }
u32 light_on(const Vertex *normal, u32 colour) { u32 xy; memcpy(&xy, normal, 4); gte_write(6, colour); gte_write(0, xy); gte_write(1, (u32)(s32)normal->z); gte_cmd(0x108041b); return gte_read(22); }
void points_mix(Vertex *to, const Vertex *by, s32 count, s32 how_much) {
    s32 m = (s16)how_much;
    for (; count > 0; count--, to++, by++) { to->x = (s16)(to->x + (m * by->x >> 12)); to->y = (s16)(to->y + (m * by->y >> 12)); to->z = (s16)(to->z + (m * by->z >> 12)); }
}
void frame_start(Frame *above, Frame *f) {
    static const Matrix one = {{{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}}, 0, {0, 0, 0}};
    f->done = 0; f->m = one; f->above = above;
    if ((size_t)above > 1) above->below = f;
}

/* ---- directions: 4096 is all the way round ---- */
static s32 quarter(s32 i) { static s16 table[QUARTER + 1]; if (!table[QUARTER]) for (int k = 0; k <= QUARTER; k++) table[k] = (s16)lrint(4096 * sin(k * 3.14159265358979323846 / 2048)); return table[i]; }
s32 sine(s32 a) { a &= TURN - 1; s32 part = a & 1023, v = quarter(a & 1024 ? 1024 - part : part); return a & 2048 ? -v : v; }
s32 cosine(s32 a) { return sine(a + QUARTER); }
/* the original turns things by another table, whose second and fourth quarter are one step off */
static s32 turn_sine(s32 a) { s32 part = a & 1023, v = quarter(a & 1024 ? 1023 - part : part); return a & 2048 ? -v : v; }
void matrix_turn(const Vertex *turn, Matrix *to) {
    s32 s[3], c[3], t; const s16 by[3] = {turn->x, turn->y, turn->z};
    for (int i = 0; i < 3; i++) { s32 a = abs(by[i]) & 4095; s[i] = by[i] < 0 ? -turn_sine(a) : turn_sine(a); c[i] = turn_sine(a + QUARTER); }
#define X 0
#define Y 1
#define Z 2
    to->m[0][2] = (s16)s[Y]; to->m[1][2] = (s16)(-(c[Y] * s[X]) >> 12); to->m[2][2] = (s16)((c[Y] * c[X]) >> 12);
    to->m[0][0] = (s16)((c[Z] * c[Y]) >> 12); to->m[0][1] = (s16)(-(s[Z] * c[Y]) >> 12);
    t = (c[Z] * -s[Y]) >> 12; to->m[1][0] = (s16)(((s[Z] * c[X]) >> 12) - ((t * s[X]) >> 12)); to->m[2][0] = (s16)(((s[Z] * s[X]) >> 12) + ((t * c[X]) >> 12));
    t = (s[Z] * -s[Y]) >> 12; to->m[1][1] = (s16)(((c[Z] * c[X]) >> 12) + ((t * s[X]) >> 12)); to->m[2][1] = (s16)(((c[Z] * s[X]) >> 12) - ((t * c[X]) >> 12));
}
