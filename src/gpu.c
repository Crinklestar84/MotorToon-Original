/* GPU: software renderer in the original resolution, writing the 1024x512 video memory. */
#include "psx.h"
#include "gpu_hi.h"
void hi_read(u32 *o, int sx, int sy, int w, int h);
u16 vram[512 * 1024];
static u32 fb[16]; static int have, need, poly; static u32 stat, rdval;
static int ax0, ay0, ax1, ay1, ox, oy; static u32 tw; static u16 page; static int rflipx, rflipy;
static int up, tx, ty, tw_, th, cx, cy, down; static u32 pvert, pcol; static int pmode, pstate;
static u32 dstart, dx, dy, dmode; static int blank, odd, vbl;
#define PX(x, y) vram[((y) & 511) << 10 | ((x) & 1023)]
#define SX(v) ((s32)((v) << 21) >> 21)
static const s8 dith[4][4] = {{-4,0,-3,1},{2,-2,3,-1},{-3,1,-4,0},{3,-1,2,-2}};

static inline int cl5(int v) { return v < 0 ? 0 : v > 31 ? 31 : v; }
static inline void blend(int x, int y, u16 c, int semi) {
    u16 *p = &PX(x, y); if (stat & 0x1000 && *p & 0x8000) return;
    if (semi) {
        int br = *p & 31, bg = *p >> 5 & 31, bb = *p >> 10 & 31, r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
        switch (page >> 5 & 3) {
        case 0: r = (br + r) >> 1; g = (bg + g) >> 1; b = (bb + b) >> 1; break;
        case 1: r += br; g += bg; b += bb; break;
        case 2: r = br - r; g = bg - g; b = bb - b; break;
        default: r = br + (r >> 2); g = bg + (g >> 2); b = bb + (b >> 2);
        }
        c = (c & 0x8000) | (u16)(cl5(r) | cl5(g) << 5 | cl5(b) << 10);
    }
    *p = c | (stat & 0x800 ? 0x8000 : 0);
}
static inline u16 texel(int u, int v, u32 clut) {
    u &= 255; v &= 255;
    u = (u & ~((tw & 31) << 3)) | ((tw >> 10 & 31) & (tw & 31)) << 3; v = (v & ~((tw >> 5 & 31) << 3)) | ((tw >> 15 & 31) & (tw >> 5 & 31)) << 3;
    int bx = (page & 15) << 6, by = (page >> 4 & 1) << 8, px = (clut & 63) << 4, py = clut >> 6 & 511;
    switch (page >> 7 & 3) {
    case 0: return PX(px + (PX(bx + (u >> 2), by + v) >> (u & 3) * 4 & 15), py);
    case 1: return PX(px + (PX(bx + (u >> 1), by + v) >> (u & 1) * 8 & 255), py);
    default: return PX(bx + u, by + v);
    }
}
/* one pixel: colour 0..255 per channel, texture optional */
static inline void shade(int x, int y, int r, int g, int b, int u, int v, u32 clut, int tex, int rawtex, int semi, int dit) {
    u16 t = 0;
    if (tex) {
        t = texel(u, v, clut); if (!t) return; semi = semi && t & 0x8000;
        if (rawtex) { blend(x, y, t, semi); return; }
        r = r * (t & 31) >> 4; g = g * (t >> 5 & 31) >> 4; b = b * (t >> 10 & 31) >> 4;   /* 128 = unchanged, 8-bit result */
    }
    if (dit) { int d = dith[y & 3][x & 3]; r += d; g += d; b += d; }
    blend(x, y, (u16)(cl5(r >> 3) | cl5(g >> 3) << 5 | cl5(b >> 3) << 10 | (t & 0x8000)), semi);
}
static inline s64 edge(const V *a, const V *b, int x, int y) { return (s64)(b->x - a->x) * (y - a->y) - (s64)(b->y - a->y) * (x - a->x); }
static void tri(V a, V b, V c, u32 clut, int tex, int rawtex, int semi, int gour) {
    int x0 = a.x < b.x ? a.x : b.x, x1 = a.x > b.x ? a.x : b.x, y0 = a.y < b.y ? a.y : b.y, y1 = a.y > b.y ? a.y : b.y;
    if (c.x < x0) x0 = c.x; if (c.x > x1) x1 = c.x; if (c.y < y0) y0 = c.y; if (c.y > y1) y1 = c.y;
    if (x1 - x0 > 1023 || y1 - y0 > 511) return;
    s64 area = edge(&a, &b, c.x, c.y); if (!area) return;
    if (area < 0) { V t = b; b = c; c = t; area = -area; }
    if (x0 < ax0) x0 = ax0; if (y0 < ay0) y0 = ay0; if (x1 > ax1) x1 = ax1; if (y1 > ay1) y1 = ay1;
    if (x0 > x1 || y0 > y1) return;
    /* top-left rule: pixels on right and bottom edges are left out */
#define BIAS(p, q) (((q).y < (p).y || ((q).y == (p).y && (q).x > (p).x)) ? 0 : -1)
    s64 b0 = BIAS(b, c), b1 = BIAS(c, a), b2 = BIAS(a, b);
    int dit = stat >> 9 & 1 && (gour || (tex && !rawtex));
    /* attribute steps with 24 fractional bits */
#define GRAD(f) s64 f##x = (((s64)(b.f - a.f) * (c.y - a.y) - (s64)(c.f - a.f) * (b.y - a.y)) << 24) / area, f##y = (((s64)(c.f - a.f) * (b.x - a.x) - (s64)(b.f - a.f) * (c.x - a.x)) << 24) / area, f##r = ((s64)a.f << 24) + (1 << 23) + f##x * (x0 - a.x) + f##y * (y0 - a.y)
    GRAD(r); GRAD(g); GRAD(b); GRAD(u); GRAD(v);
    for (int y = y0; y <= y1; y++, rr += ry, gr += gy, br += by, ur += uy, vr += vy) {
        s64 w0 = edge(&b, &c, x0, y) + b0, w1 = edge(&c, &a, x0, y) + b1, w2 = edge(&a, &b, x0, y) + b2;
        s64 d0 = -(c.y - b.y), d1 = -(a.y - c.y), d2 = -(b.y - a.y), R_ = rr, G_ = gr, B_ = br, U_ = ur, V_ = vr;
        for (int x = x0; x <= x1; x++, w0 += d0, w1 += d1, w2 += d2, R_ += rx, G_ += gx, B_ += bx, U_ += ux, V_ += vx)
            if ((w0 | w1 | w2) >= 0) shade(x, y, (int)(R_ >> 24), (int)(G_ >> 24), (int)(B_ >> 24), (int)(U_ >> 24), (int)(V_ >> 24), clut, tex, rawtex, semi, dit);
    }
}
/* the same command for the sharper picture */
static HiPrim prim(int kind, int t, int raw, int semi, u32 clut) {
    HiPrim p; memset(&p, 0, sizeof p); p.kind = (u8)kind; p.tex = t != 0; p.raw = raw != 0; p.semi = semi != 0; p.mode = page >> 5 & 3; p.setmask = stat >> 11 & 1; p.chkmask = stat >> 12 & 1;
    p.cx0 = (s16)ax0; p.cy0 = (s16)ay0; p.cx1 = (s16)ax1; p.cy1 = (s16)ay1; p.page = page; p.tw = tw; p.clut = clut; return p;
}
static void sharp(const HiPrim *p) {      /* call before the exact drawing: a texture may lie inside the picture itself */
    hi_add(p); if (!p->tex) return;
    int bx = (p->page & 15) << 6, by = (p->page >> 4 & 1) << 8, w = 64 << (p->page >> 7 & 3); if (w > 256) w = 256;
    if (bx <= ax1 && bx + w > ax0 && by <= ay1 && by + 256 > ay0) hi_flush();
}
static void setpage(u32 p) { page = p & 0x9ff; stat = (stat & ~0x81ffu) | (p & 0x1ff) | (p >> 11 & 1) << 15; }
static void polygon(void) {
    u32 c = fb[0] >> 24; int n = c & 8 ? 4 : 3, g = c >> 4 & 1, t = c >> 2 & 1, k = 0; V v[4]; u32 clut = 0;
    for (int i = 0; i < n; i++) {
        u32 col = i == 0 || g ? fb[k++] : fb[0], p = fb[k++];
        v[i].r = col & 255; v[i].g = col >> 8 & 255; v[i].b = col >> 16 & 255; v[i].x = SX(p) + ox; v[i].y = SX(p >> 16) + oy; v[i].u = v[i].v = 0;
        if (t) { u32 q = fb[k++]; v[i].u = q & 255; v[i].v = q >> 8 & 255; if (i == 0) clut = q >> 16; if (i == 1) setpage((q >> 16 & 0x9ff) | (stat & 0x600)); }
    }
    if (hi_scale > 1) for (int i = 0; i + 2 < n; i++) {
        const V *a = &v[i], *b = &v[i ? 3 : 1], *d = &v[2]; HiPrim h = prim(HI_TRI, t, c & 1, c & 2, clut); h.v[0] = *a; h.v[1] = *b; h.v[2] = *d;
        int x0 = a->x < b->x ? a->x : b->x, x1 = a->x > b->x ? a->x : b->x, y0 = a->y < b->y ? a->y : b->y, y1 = a->y > b->y ? a->y : b->y;
        if (d->x < x0) x0 = d->x; if (d->x > x1) x1 = d->x; if (d->y < y0) y0 = d->y; if (d->y > y1) y1 = d->y; if (x1 - x0 <= 1023 && y1 - y0 <= 511) sharp(&h);
    }
    tri(v[0], v[1], v[2], clut, t, c & 1, c & 2, g); if (n == 4) tri(v[1], v[3], v[2], clut, t, c & 1, c & 2, g);
}
static void rect(void) {
    u32 c = fb[0] >> 24; int t = c >> 2 & 1, k = 2, u = 0, v = 0, w, h; u32 clut = 0; int x = SX(fb[1]) + ox, y = SX(fb[1] >> 16) + oy;
    if (t) { u = fb[2] & 255; v = fb[2] >> 8 & 255; clut = fb[2] >> 16; k = 3; }
    switch (c >> 3 & 3) { case 0: w = fb[k] & 1023; h = fb[k] >> 16 & 511; break; case 1: w = h = 1; break; case 2: w = h = 8; break; default: w = h = 16; }
    if (hi_scale > 1) { HiPrim p = prim(HI_RECT, t, c & 1, c & 2, clut); p.v[0].x = x; p.v[0].y = y; p.v[0].u = u; p.v[0].v = v; p.w = w; p.h = h; p.fx = rflipx ? -1 : 1; p.fy = rflipy ? -1 : 1; p.col = fb[0]; sharp(&p); }
    for (int j = 0; j < h; j++) if (y + j >= ay0 && y + j <= ay1) for (int i = 0; i < w; i++) if (x + i >= ax0 && x + i <= ax1)
        shade(x + i, y + j, fb[0] & 255, fb[0] >> 8 & 255, fb[0] >> 16 & 255, rflipx ? u - i : u + i, rflipy ? v - j : v + j, clut, t, c & 1, c & 2, 0);
}
static void line(u32 v0, u32 c0, u32 v1, u32 c1, int semi, int g) {
    int xa = SX(v0) + ox, ya = SX(v0 >> 16) + oy, xb = SX(v1) + ox, yb = SX(v1 >> 16) + oy, ddx = xb - xa, ddy = yb - ya;
    int n = (ddx < 0 ? -ddx : ddx) > (ddy < 0 ? -ddy : ddy) ? (ddx < 0 ? -ddx : ddx) : (ddy < 0 ? -ddy : ddy);
    if ((ddx < 0 ? -ddx : ddx) > 1023 || (ddy < 0 ? -ddy : ddy) > 511) return;
    for (int i = 0; i <= n; i++) {
        int m = n ? n : 1, x = xa + (2 * ddx * i + (ddx < 0 ? -m : m)) / (2 * m), y = ya + (2 * ddy * i + (ddy < 0 ? -m : m)) / (2 * m), c[3];
        for (int k = 0; k < 3; k++) { int p = c0 >> k * 8 & 255, q = c1 >> k * 8 & 255; c[k] = p + (q - p) * i / m; }
        if (hi_scale > 1) { HiPrim p = prim(HI_RECT, 0, 0, semi, 0); p.v[0].x = x; p.v[0].y = y; p.w = p.h = 1; p.col = (u32)(c[0] | c[1] << 8 | c[2] << 16); hi_add(&p); }
        if (x >= ax0 && x <= ax1 && y >= ay0 && y <= ay1) shade(x, y, c[0], c[1], c[2], 0, 0, 0, 0, 0, semi, g && stat >> 9 & 1);
    }
}
static int length(u32 c) {
    if (c >= 0x20 && c < 0x40) { int n = c & 8 ? 4 : 3; return 1 + n * (1 + (c >> 2 & 1)) + (c & 16 ? n - 1 : 0); }
    if (c >= 0x40 && c < 0x60) return c & 16 ? 4 : 3;
    if (c >= 0x60 && c < 0x80) return 2 + (c >> 2 & 1) + ((c >> 3 & 3) == 0);
    if (c >= 0x80 && c < 0xa0) return 4;
    if (c >= 0xa0 && c < 0xe0) return 3;
    return c == 2 ? 3 : 1;
}
static void exec(void) {
    u32 v = fb[0], c = v >> 24;
    if (c == 2) {
        int x = fb[1] & 0x3f0, y = fb[1] >> 16 & 511, w = ((fb[2] & 0x3ff) + 15) & ~15, h = fb[2] >> 16 & 511; u16 q = (u16)((v >> 3 & 31) | (v >> 11 & 31) << 5 | (v >> 19 & 31) << 10);
        if (hi_scale > 1) { hi_flush(); HiPrim p = prim(HI_FILL, 0, 0, 0, 0); p.v[0].x = x; p.v[0].y = y; p.w = w; p.h = h; p.col = v & 0xffffff; hi_add(&p); }
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) PX(x + i, y + j) = q;
    } else if (c >= 0x20 && c < 0x40) polygon();
    else if (c >= 0x40 && c < 0x60) {
        int g = c >> 4 & 1; line(fb[1], v, g ? fb[3] : fb[2], g ? fb[2] : v, c & 2, g);
        if (c & 8) { poly = 1; pmode = (int)c; pvert = g ? fb[3] : fb[2]; pcol = g ? fb[2] : v; pstate = 0; }
    } else if (c >= 0x60 && c < 0x80) rect();
    else if (c >= 0x80 && c < 0xa0) {
        int xs = fb[1] & 1023, ys = fb[1] >> 16 & 511, xd = fb[2] & 1023, yd = fb[2] >> 16 & 511, w = ((fb[3] - 1) & 1023) + 1, h = (((fb[3] >> 16) - 1) & 511) + 1;
        if (hi_scale > 1) hi_copy(xs, ys, xd, yd, w, h);
        for (int j = 0; j < h; j++) { u16 row[1024]; for (int i = 0; i < w; i++) row[i] = PX(xs + i, ys + j); for (int i = 0; i < w; i++) { u16 *p = &PX(xd + i, yd + j); if (!(stat & 0x1000 && *p & 0x8000)) *p = row[i] | (stat & 0x800 ? 0x8000 : 0); } }
    } else if (c >= 0xa0 && c < 0xe0) {
        tx = fb[1] & 1023; ty = fb[1] >> 16 & 511; tw_ = ((fb[2] - 1) & 1023) + 1; th = (((fb[2] >> 16) - 1) & 511) + 1; cx = cy = 0; if (c < 0xc0) { up = 1; if (hi_scale > 1) hi_flush(); } else down = 1;
    } else switch (c) {
        case 0xe1: setpage(v); stat = (stat & ~0x600u) | (v & 0x600); rflipx = v >> 12 & 1; rflipy = v >> 13 & 1; break;
        case 0xe2: tw = v & 0xfffff; break;
        case 0xe3: hi_flush(); ax0 = v & 1023; ay0 = v >> 10 & 511; break; case 0xe4: hi_flush(); ax1 = v & 1023; ay1 = v >> 10 & 511; break;
        case 0xe5: ox = SX(v); oy = SX(v >> 11); break;
        case 0xe6: stat = (stat & ~0x1800u) | (v & 3) << 11; break;
        case 0x1f: stat |= 1u << 24; hw_irq(1); break;
    }
}
static int step(void) { if (++cx == tw_) { cx = 0; if (++cy == th) return 0; } return 1; }
void gpu_gp0(u32 v) {
    if (up) {
        for (int i = 0; i < 2 && up; i++, v >>= 16) { u16 *p = &PX(tx + cx, ty + cy); if (!(stat & 0x1000 && *p & 0x8000)) *p = (u16)v | (stat & 0x800 ? 0x8000 : 0); up = step(); }
        if (!up && hi_scale > 1) hi_upload(tx, ty, tw_, th);
        return;
    }
    if (poly) {
        if ((v & 0xf000f000) == 0x50005000 && !pstate) { poly = 0; return; }
        if (pmode & 16) { if (!pstate) { fb[8] = v; pstate = 1; return; } pstate = 0; line(pvert, pcol, v, fb[8], pmode & 2, 1); pcol = fb[8]; }
        else line(pvert, pcol, v, pcol, pmode & 2, 0);
        pvert = v; return;
    }
    if (!have) need = length(v >> 24);
    fb[have++] = v; if (have == need) { have = 0; exec(); }
}
u32 gpu_read(void) { if (down) { u32 r = 0; for (int i = 0; i < 2 && down; i++) { r |= (u32)PX(tx + cx, ty + cy) << i * 16; down = step(); } return rdval = r; } return rdval; }
void (*gpu_shown)(u32 where);            /* for tests: told when the game shows another part of the memory */
void gpu_gp1(u32 v) {
    switch (v >> 24) {
    case 0: gpu_reset(); break;
    case 1: have = up = poly = down = 0; break; case 2: stat &= ~(1u << 24); break;
    case 3: blank = v & 1; break; case 4: stat = (stat & ~(3u << 29)) | (v & 3) << 29; break;
    case 5: if (gpu_shown) gpu_shown(v & 0x7ffff); dstart = v & 0x7ffff; break; case 6: dx = v & 0xffffff; break; case 7: dy = v & 0xfffff; break;
    case 8: dmode = v & 255; stat = (stat & ~0x7f4000u) | (v & 63) << 17 | (v >> 6 & 1) << 16 | (v >> 7 & 1) << 14; break;
    case 0x10: switch (v & 15) { case 2: rdval = tw; break; case 3: rdval = (u32)(ax0 | ay0 << 10); break; case 4: rdval = (u32)(ax1 | ay1 << 10); break; case 5: rdval = (ox & 0x7ff) | (oy & 0x7ff) << 11; break; case 7: rdval = 2; } break;
    }
}
int gpu_dma_dir(void) { return stat >> 29 & 3; }
u32 gpu_stat(void) {
    u32 s = (stat & 0x617fffff) | 0x14000000 | (u32)blank << 23 | (down ? 1u << 27 : 0) | 0x2000; int d = gpu_dma_dir();
    if (d == 1 || d == 2 || (d == 3 && down)) s |= 1u << 25;
    int lace = (dmode & 0x24) == 0x24, o = lace ? odd : (int)(hw_now() / (FRAME_CYCLES / LINES) & 1);
    if (!vbl && o) s |= 0x80000000u;
    return s;
}
void gpu_vblank(int on) { vbl = on; if (on) odd ^= 1; }
int gpu_display(u32 *o, int max, int *pw, int *ph) {
    static const int ws[4] = {256, 320, 512, 640}, divs[4] = {10, 8, 5, 4};
    int w0 = dmode & 0x40 ? 368 : ws[dmode & 3], dv = dmode & 0x40 ? 7 : divs[dmode & 3], lace = (dmode & 0x24) == 0x24;
    int w = ((int)((dx >> 12) - (dx & 0xfff)) / dv + 2) & ~3, h = ((int)(dy >> 10 & 1023) - (int)(dy & 1023)) * (lace ? 2 : 1);
    if (w <= 0 || w > w0 + 32) w = w0; if (h <= 0 || h > 512) h = lace ? 480 : 240;
    *pw = w; *ph = h; if (blank || w * h > max) return 0;
    int sx = dstart & 1023, sy = dstart >> 10 & 511;
    if (hi_scale > 1 && !(dmode & 16) && w * h * hi_scale * hi_scale <= max) { hi_read(o, sx, sy, w, h); *pw = w * hi_scale; *ph = h * hi_scale; return 1; }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        u32 r, g, b;
        if (dmode & 16) { const u8 *p = (const u8 *)&vram[((sy + y) & 511) << 10]; int q = (sx * 2 + x * 3) & 2047; r = p[q]; g = p[(q + 1) & 2047]; b = p[(q + 2) & 2047]; }
        else { u16 c = PX(sx + x, sy + y); r = c & 31; g = c >> 5 & 31; b = c >> 10 & 31; r = r << 3 | r >> 2; g = g << 3 | g >> 2; b = b << 3 | b >> 2; }
        *o++ = r << 16 | g << 8 | b;
    }
    return 1;
}
void gpu_reset(void) { stat = 0; have = up = poly = down = 0; blank = 1; page = 0; tw = 0; ax0 = ay0 = ax1 = ay1 = ox = oy = 0; dstart = 0; dx = 0x200 | (0x200 + 256 * 10) << 12; dy = 0x10 | (0x10 + 240) << 10; dmode = 0; }
