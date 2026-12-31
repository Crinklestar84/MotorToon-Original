#include "game.h"

s32 wrap_angle(s32 a) {
    while (a <= -2048) a += 4096;
    while (a > 2048) a -= 4096;
    return a;
}

/* a / b in fixed point, limited when the whole part does not fit */
s32 fixed_div(s32 a, s32 b) {
    if (b == 0) return a < 0 ? 1 : -1;                  /* as the PS1 does; must not stop the program */
    if (a >= -(1 << 19) && a < 1 << 19) return a * 4096 / b;
    s32 whole = a / b;
    if (whole < -(1 << 19)) return -NO_GROUND;
    if (whole >= 1 << 19) return NO_GROUND;
    return (s32)((int64_t)a * 4096 / b);
}

u32 random16(void) {
    random_seed = random_seed * 0x5d588b65u + 1;
    return random_seed >> 16;
}

/* Angle of (x, y) in radians, 4096 = 1.0. Turns the vector onto the x axis by ever smaller known angles. */
s32 arctan2(s32 y, s32 x) {
    const s32 *step = arctan_steps;
    s32 angle = 0;
    if (x < 0) {
        angle = y < 0 ? -0x3243f6a8 : 0x3243f6a8;      /* half a turn: pi, 28 fraction bits */
        x = -x; y = -y;
    }
    for (int shift = -1; shift <= 28; shift++, step++) {
        s32 dx = shift < 0 ? x * 2 : x >> shift, dy = shift < 0 ? y * 2 : y >> shift;
        if (y < 0) { y += dx; x -= dy; angle -= *step; }
        else       { y -= dx; x += dy; angle += *step; }
    }
    return angle >> 16;
}

/* x where the line crosses height y, found by halving */
s32 line_x_at(s32 x0, s32 y0, s32 x1, s32 y1, s32 y) {
    s32 last = 0;
    y0 -= y; y1 -= y;
    if (y0 == 0) return x0;
    if (y1 == 0) return x1;
    for (;;) {
        s32 mx = (x0 + x1) >> 1, my = (y0 + y1) >> 1;
        if (my == 0 || my == last) return mx;
        last = my;
        if ((my ^ y0) > 0) { x0 = mx; y0 = my; } else { x1 = mx; y1 = my; }
    }
}

/* Which side of the line a-b point c lies on (twice the triangle's area), limited to 32 bits */
s32 cross_product(const Point *a, const Point *b, const Point *c) {
    int64_t v = (int64_t)(b->x - a->x) * (c->y - a->y) - (int64_t)(b->y - a->y) * (c->x - a->x);
    return v > INT32_MAX ? INT32_MAX : v < INT32_MIN ? INT32_MIN : (s32)v;
}

/* The three axes of an object turned by roll, pitch and yaw */
void rotation_axes(s32 *right, s32 *forward, s32 *up, s32 roll, s32 pitch, s32 yaw) {
    s32 sr = sine[roll & 4095], cr = sine[(roll + 1024) & 4095];
    s32 sp = sine[pitch & 4095], cp = sine[(pitch + 1024) & 4095];
    s32 sy = sine[yaw & 4095], cy = sine[(yaw + 1024) & 4095];
    s32 cy_sp = cy * sp >> 12, sy_sp = sy * sp >> 12;
    forward[0] = cy * cp >> 12;
    forward[1] = sy * cp >> 12;
    forward[2] = -sp;
    right[0] = (cy_sp * sr >> 12) - (sy * cr >> 12);
    right[1] = (sy_sp * sr >> 12) + (cy * cr >> 12);
    right[2] = cp * sr >> 12;
    up[0] = (cy_sp * cr >> 12) + (sy * sr >> 12);
    up[1] = (sy_sp * cr >> 12) - (cy * sr >> 12);
    up[2] = cp * cr >> 12;
}

/* Copies from the first byte on, also when the two places overlap */
void *memory_copy(void *to, const void *from, s32 size) { u8 *t = to; const u8 *f = from; while (size-- > 0) *t++ = *f++; return to; }
void *mem_fill(void *to, s32 value, s32 size) {
    u8 *p = to;
    while (size-- > 0) *p++ = (u8)value;
    return to;
}

/* a * b in fixed point, limited to 32 bits */
s32 fixed_mul(s32 a, s32 b) {
    int64_t v = (int64_t)a * b >> 12;
    return v > INT32_MAX ? NO_GROUND : v < INT32_MIN ? -NO_GROUND : (s32)v;
}

char *text_copy(char *to, const char *from) {
    char *p = to;
    while ((*p++ = *from++) != 0) ;
    return to;
}

s32 square_root_whole(s32 a) {
    if (a < 2) return a;
    s32 x = 2, last;
    for (s32 half = a >> 1; x < half; half >>= 1) x <<= 1;
    do { last = x; x = (a / x + x) >> 1; } while (x < last);
    return last;
}

s32 square_root(s32 a) {
    if (a <= 0) return a;
    s32 x = square_root_whole(a) * 64 + 63, last;
    do { last = x; x = (fixed_div(a, x) + x) >> 1; } while (x < last);
    return last;
}

/* The value of a curve given by points; between them it is a straight line */
s32 curve_at(const Curve *c, s32 at) {
    const s32 *x = c->at, *y = c->value;
    s32 end = c->count - 1, i = 1;
    if (at <= x[0]) {
        if (at == x[0] || !c->open_low) return y[0];
        return fixed_div(fixed_mul(y[0] - y[1], at - x[1]), x[0] - x[1]) + y[1];
    }
    if (at >= x[end]) {
        if (at == x[end] || !c->open_high) return y[end];
        return fixed_div(fixed_mul(y[end] - y[end - 1], at - x[end - 1]), x[end] - x[end - 1]) + y[end - 1];
    }
    while (x[i] <= at) i++;
    if (at == x[i - 1]) return y[i - 1];
    return fixed_div(fixed_mul(x[i] - at, y[i - 1]) + fixed_mul(at - x[i - 1], y[i]), x[i] - x[i - 1]);
}

/* About the distance between two places: the largest part and a quarter of the others */
s32 rough_distance(s32 dx, s32 dz, s32 dy) {
    s32 d[3] = { dx < 0 ? -dx : dx, dz < 0 ? -dz : dz, dy < 0 ? -dy : dy }, most = d[0];
    for (int i = 1; i < 3; i++) if (d[i] > most) most = d[i];
    return ((d[0] + d[1] + d[2] - most) >> 2) + most;
}
