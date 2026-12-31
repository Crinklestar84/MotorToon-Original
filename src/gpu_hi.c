/* Sharper picture: the same drawing commands at 2-4 times the resolution and in 24-bit colour. Textures come from
   the exact video memory. Commands are collected, then drawn by several threads, each doing its own lines. */
#include "psx.h"
#include "gpu_hi.h"
#include <stdlib.h>
int hi_scale = 1; static u32 *hi; static HiPrim q[4096]; static int qn;
#define HP(x, y) hi[(size_t)((y) & (512 * S - 1)) * (1024 * S) + ((x) & (1024 * S - 1))]
#define T8(c) ((c) << 3 | (c) >> 2)
#define VPX(x, y) vram[((y) & 511) << 10 | ((x) & 1023)]
static u32 wide(u16 c) { u32 r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31; return T8(r) | T8(g) << 8 | T8(b) << 16 | (c & 0x8000u) << 16; }
static inline int c8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static inline u16 texel(const HiPrim *p, int u, int v) {
    u32 tw = p->tw; u &= 255; v &= 255;
    if (tw) { u = (u & ~((tw & 31) << 3)) | ((tw >> 10 & 31) & (tw & 31)) << 3; v = (v & ~((tw >> 5 & 31) << 3)) | ((tw >> 15 & 31) & (tw >> 5 & 31)) << 3; }
    int bx = (p->page & 15) << 6, by = (p->page >> 4 & 1) << 8, px = (p->clut & 63) << 4, py = p->clut >> 6 & 511;
    switch (p->page >> 7 & 3) {
    case 0: return VPX(px + (VPX(bx + (u >> 2), by + v) >> (u & 3) * 4 & 15), py);
    case 1: return VPX(px + (VPX(bx + (u >> 1), by + v) >> (u & 1) * 8 & 255), py);
    default: return VPX(bx + u, by + v);
    }
}
static inline void shade(const HiPrim *p, u32 *d, int r, int g, int b, int u, int v) {
    if (p->chkmask && *d >> 31) return;
    int semi = p->semi; u32 top = 0;
    if (p->tex) {
        u16 t = texel(p, u, v); if (!t) return; semi = semi && t & 0x8000; top = (t & 0x8000u) << 16;
        int tr = t & 31, tg = t >> 5 & 31, tb = t >> 10 & 31; tr = T8(tr); tg = T8(tg); tb = T8(tb);
        if (p->raw) { r = tr; g = tg; b = tb; } else { r = r * tr >> 7; g = g * tg >> 7; b = b * tb >> 7; }
    }
    r = c8(r); g = c8(g); b = c8(b);
    if (semi) {
        int br = *d & 255, bg = *d >> 8 & 255, bb = *d >> 16 & 255;
        switch (p->mode) {
        case 0: r = (br + r) >> 1; g = (bg + g) >> 1; b = (bb + b) >> 1; break;
        case 1: r = c8(r + br); g = c8(g + bg); b = c8(b + bb); break;
        case 2: r = c8(br - r); g = c8(bg - g); b = c8(bb - b); break;
        default: r = c8(br + (r >> 2)); g = c8(bg + (g >> 2)); b = c8(bb + (b >> 2));
        }
    }
    *d = (u32)r | (u32)g << 8 | (u32)b << 16 | top | (u32)p->setmask << 31;
}
static s64 fdiv(s64 a, s64 b) { s64 k = a / b; return a % b && (a < 0) != (b < 0) ? k - 1 : k; }
static void tri(const HiPrim *p, int id, int n) {
    int S = hi_scale; V a = p->v[0], b = p->v[1], c = p->v[2];
    s64 area = (s64)(b.x - a.x) * (c.y - a.y) - (s64)(b.y - a.y) * (c.x - a.x); if (!area) return;
    if (area < 0) { V t = b; b = c; c = t; area = -area; }
    int x0 = a.x < b.x ? a.x : b.x, x1 = a.x > b.x ? a.x : b.x, y0 = a.y < b.y ? a.y : b.y, y1 = a.y > b.y ? a.y : b.y;
    if (c.x < x0) x0 = c.x; if (c.x > x1) x1 = c.x; if (c.y < y0) y0 = c.y; if (c.y > y1) y1 = c.y;
    if (x0 < p->cx0) x0 = p->cx0; if (y0 < p->cy0) y0 = p->cy0; if (x1 > p->cx1 + 1) x1 = p->cx1 + 1; if (y1 > p->cy1 + 1) y1 = p->cy1 + 1;
    x0 *= S; y0 *= S; x1 = x1 * S - 1; y1 = y1 * S - 1; if (x0 > x1 || y0 > y1) return;
#define G(f) s64 f##x = (((s64)(b.f - a.f) * (c.y - a.y) - (s64)(c.f - a.f) * (b.y - a.y)) << 24) / (area * S), f##y = (((s64)(c.f - a.f) * (b.x - a.x) - (s64)(b.f - a.f) * (c.x - a.x)) << 24) / (area * S), f##0 = ((s64)a.f << 24) + (1 << 23) / S + f##x * (x0 - a.x * S) + f##y * (y0 - a.y * S)
    G(r); G(g); G(b); G(u); G(v);
    const V *e[4] = {&b, &c, &a, &b}; int y = y0 + ((id - y0) % n + n) % n;
    for (; y <= y1; y += n) {
        s64 l = x0, h = x1;
        for (int i = 0; i < 3; i++) {       /* where the line crosses the three edges; right and bottom edges are left out */
            const V *s = e[i], *t = e[i + 1]; s64 dx = t->x - s->x, dy = t->y - s->y;
            s64 w = dx * (y - s->y * S) - dy * (x0 - s->x * S) + (dy < 0 || (dy == 0 && dx > 0) ? 0 : -1), d = -dy;
            if (d > 0) { s64 m = x0 - fdiv(w, d); if (m > l) l = m; } else if (d < 0) { s64 m = x0 + fdiv(w, -d); if (m < h) h = m; } else if (w < 0) h = l - 1;
        }
        if (l > h) continue;
        s64 kx = l - x0, ky = y - y0, R_ = r0 + rx * kx + ry * ky, G_ = g0 + gx * kx + gy * ky, B_ = b0 + bx * kx + by * ky, U_ = u0 + ux * kx + uy * ky, V_ = v0 + vx * kx + vy * ky;
        u32 *o = &HP(0, y);
        for (s64 x = l; x <= h; x++, R_ += rx, G_ += gx, B_ += bx, U_ += ux, V_ += vx) shade(p, o + (x & (1024 * S - 1)), (int)(R_ >> 24), (int)(G_ >> 24), (int)(B_ >> 24), (int)(U_ >> 24), (int)(V_ >> 24));
    }
}
static void rect(const HiPrim *p, int id, int n) {
    int S = hi_scale, r = p->col & 255, g = p->col >> 8 & 255, b = p->col >> 16 & 255, x0 = p->v[0].x, y0 = p->v[0].y;
    for (int j = 0; j < p->h; j++) if (y0 + j >= p->cy0 && y0 + j <= p->cy1) for (int k = 0; k < S; k++) {
        int y = (y0 + j) * S + k; if (y % n != id) continue; u32 *o = &HP(0, y);
        for (int i = 0; i < p->w; i++) { int x = x0 + i; if (x < p->cx0 || x > p->cx1) continue; for (int m = 0; m < S; m++) shade(p, o + ((x * S + m) & (1024 * S - 1)), r, g, b, p->v[0].u + i * p->fx, p->v[0].v + j * p->fy); }
    }
}
static void fill(const HiPrim *p, int id, int n) {
    int S = hi_scale;
    for (int y = p->v[0].y * S; y < (p->v[0].y + p->h) * S; y++) if (y % n == id) for (int x = p->v[0].x * S; x < (p->v[0].x + p->w) * S; x++) HP(x, y) = p->col;
}
static void work(int id, int n) { for (int i = 0; i < qn; i++) { const HiPrim *p = &q[i]; if (p->kind == HI_TRI) tri(p, id, n); else if (p->kind == HI_RECT) rect(p, id, n); else fill(p, id, n); } }
void hi_flush(void) { if (!qn) return; host_parallel(work); qn = 0; }
void hi_add(const HiPrim *p) { q[qn++] = *p; if (qn == 4096) hi_flush(); }
void hi_upload(int x, int y, int w, int h) {
    int S = hi_scale; hi_flush();
    for (int j = 0; j < h; j++) { for (int i = 0; i < w; i++) { u32 c = wide(VPX(x + i, y + j)); for (int m = 0; m < S; m++) HP((x + i) * S + m, (y + j) * S) = c; }
        for (int k = 1; k < S; k++) for (int i = 0; i < w * S; i++) HP(x * S + i, (y + j) * S + k) = HP(x * S + i, (y + j) * S); }
}
void hi_copy(int xs, int ys, int xd, int yd, int w, int h) {
    static u32 row[1024 * HI_MAX]; int S = hi_scale; hi_flush();
    for (int j = 0; j < h * S; j++) { for (int i = 0; i < w * S; i++) row[i] = HP(xs * S + i, ys * S + j); for (int i = 0; i < w * S; i++) HP(xd * S + i, yd * S + j) = row[i]; }
}
int gpu_set_scale(int s) {
    if (s < 1) s = 1; if (s > HI_MAX) s = HI_MAX; qn = 0; free(hi); hi = 0; hi_scale = 1;
    if (s > 1 && (hi = malloc((size_t)1024 * 512 * s * s * 4))) { hi_scale = s; hi_upload(0, 0, 1024, 512); }
    return hi_scale;
}
void hi_read(u32 *o, int sx, int sy, int w, int h) {
    int S = hi_scale; hi_flush();
    for (int y = 0; y < h * S; y++) for (int x = 0; x < w * S; x++) { u32 c = HP(sx * S + x, sy * S + y); *o++ = (c & 255) << 16 | (c & 0xff00) | (c >> 16 & 255); }
}
