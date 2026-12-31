/* Sound processor: 24 ADPCM voices, envelopes, noise, reverb, streamed XA audio. 44100 Hz stereo. */
#include "psx.h"
#include <math.h>
static u16 reg[0x200]; static u8 sram[0x80000]; static u32 taddr, endx, irq_flag;
typedef struct { u32 cur, rep, pos; s16 s[28 + 3]; s16 h1, h2; int phase, level, wait, on, last; u8 flags; } Voice;
static Voice vo[24]; static s16 kernel[4][256];
static u32 noise_t; static u16 noise = 1; static u32 rvb;
#define CTRL reg[0xd5]
#define SAT(x) ((x) < -32768 ? -32768 : (x) > 32767 ? 32767 : (x))
#define VBIT(r, v) ((reg[r] | (u32)reg[(r) + 1] << 16) >> (v) & 1)
static const s16 K0[5] = {0, 60, 115, 98, 122}, K1[5] = {0, 0, -52, -55, -60};

/* ---- XA / CD input: ring of 44100 Hz stereo ---- */
#define RING 32768
static s16 ring[RING][2]; static u32 rd_, wr_; static s16 xh[2][2]; static double xfrac; static s16 xprev[2]; static u8 cdv[4] = {128, 0, 128, 0}; static int cdmute;
void spu_xa_reset(void) { memset(xh, 0, sizeof xh); xprev[0] = xprev[1] = 0; xfrac = 0; }
void spu_cd_volume(const u8 v[4], int m) { memcpy(cdv, v, 4); cdmute = m; }
void spu_xa_sector(const u8 *raw) {
    const u8 *g = raw + 24; int c = raw[19], st = c & 3, half = c >> 2 & 1, eight = c >> 4 & 1; if (eight || st > 1) return;
    double step = (half ? 18900.0 : 37800.0) / 44100.0;
    for (int b = 0; b < 18; b++, g += 128) {
        s16 o[8][28];
        for (int u = 0; u < 8; u++) {
            int h = g[4 + u], sh = h & 15, f = h >> 4 & 3; s16 *p = xh[st ? u & 1 : 0]; if (sh > 12) sh = 9;
            for (int i = 0; i < 28; i++) { int n = g[16 + i * 4 + u / 2] >> (u & 1) * 4 & 15; int t = (s16)(n << 12) >> sh; t += (p[0] * K0[f] + p[1] * K1[f] + 32) >> 6; t = SAT(t); p[1] = p[0]; o[u][i] = p[0] = (s16)t; }
        }
        for (int u = 0; u < 8; u += st ? 2 : 1) for (int i = 0; i < 28; i++) {
            s16 l = o[u][i], r = st ? o[u + 1][i] : l;
            for (; xfrac < 1; xfrac += step) { if (wr_ - rd_ < RING) { s16 *d = ring[wr_++ % RING]; d[0] = (s16)(xprev[0] + (l - xprev[0]) * xfrac); d[1] = (s16)(xprev[1] + (r - xprev[1]) * xfrac); } }
            xfrac -= 1; xprev[0] = l; xprev[1] = r;
        }
    }
}
/* ---- voices ---- */
static void check_irq(u32 a, u32 n) { u32 q = reg[0xd2] * 8u; if (CTRL & 0x40 && !irq_flag && q >= a && q < a + n) { irq_flag = 1; hw_irq(9); } }
static void block(Voice *v) {
    v->s[0] = v->s[28]; v->s[1] = v->s[29]; v->s[2] = v->s[30];
    const u8 *b = sram + (v->cur & 0x7fff0); int sh = b[0] & 15, f = b[0] >> 4 & 7; if (f > 4) f = 4; if (sh > 12) sh = 9; v->flags = b[1];
    check_irq(v->cur & 0x7fff0, 16); if (v->flags & 4) v->rep = v->cur;
    for (int i = 0; i < 28; i++) { int t = (s16)((b[2 + i / 2] >> (i & 1) * 4 & 15) << 12) >> sh; t += (v->h1 * K0[f] + v->h2 * K1[f] + 32) >> 6; t = SAT(t); v->h2 = v->h1; v->h1 = (s16)t; v->s[3 + i] = (s16)t; }
}
static void next_block(Voice *v, int n) {
    if (v->flags & 1) { endx |= 1u << n; v->cur = v->rep; if (!(v->flags & 2) && !VBIT(0xca, n)) { v->level = 0; v->on = 0; } } else v->cur = (v->cur + 16) & 0x7ffff;
    block(v);
}
static void env(Voice *v, u32 a) {
    int rate, down = 0, expo = 0, goal = 0x7fff;
    switch (v->phase) {
    case 0: rate = a >> 8 & 127; expo = a >> 15 & 1; break;
    case 1: rate = (a >> 4 & 15) << 2; down = expo = 1; goal = ((a & 15) + 1) << 11; break;
    case 2: rate = a >> 22 & 127; down = a >> 30 & 1; expo = a >> 31; goal = -1; break;
    default: rate = (a >> 16 & 31) << 2; down = 1; expo = a >> 21 & 1; goal = 0;
    }
    if (rate == 127 && v->phase != 1) return;
    if (v->wait > 0) { v->wait--; return; }
    int sh = rate >> 2, st = down ? -8 + (rate & 3) : 7 - (rate & 3), cyc = 1 << (sh > 11 ? sh - 11 : 0); st *= 1 << (sh < 11 ? 11 - sh : 0);
    if (expo && !down && v->level > 0x6000) cyc *= 4; if (expo && down) st = st * v->level >> 15;
    v->wait = cyc - 1; v->level += st; if (v->level < 0) v->level = 0; if (v->level > 0x7fff) v->level = 0x7fff;
    if (v->phase == 0 && v->level >= 0x7fff) { v->phase = 1; v->wait = 0; } else if (v->phase == 1 && v->level <= goal) { v->phase = 2; v->wait = 0; } else if (v->phase == 3 && !v->level) v->on = 0;
}
static int volume(u16 r) { return r & 0x8000 ? ((r & 0x2000) ? 0 : 0x3fff) : (s16)(r << 1) >> 1; }   /* sweeps: end value */
static void key(u32 m, int on) {
    for (int n = 0; n < 24; n++) if (m >> n & 1) { Voice *v = &vo[n];
        if (on) { memset(v, 0, sizeof *v); v->cur = v->rep = reg[n * 8 + 3] * 8u; v->on = 1; endx &= ~(1u << n); block(v); } else if (v->phase < 3) { v->phase = 3; v->wait = 0; } }
}
/* ---- reverb, runs at half rate ---- */
static s16 *rm(u32 a) { u32 b = reg[0xd1] * 8u, n = 0x80000 - b; if (!n) n = 1; return (s16 *)(sram + ((b + (rvb + a) % n) & 0x7fffe)); }
#define RA(i) (reg[0xe0 + (i)] * 8u)
#define RV(i) ((s16)reg[0xe0 + (i)])
#define MUL(a, b) ((int)(a) * (b) >> 15)
static void reverb(int inl, int inr, int *ol, int *or_) {
    int wr = CTRL >> 7 & 1, out[2];
    for (int c = 0; c < 2; c++) {
        int in = MUL(c ? inr : inl, RV(30 + c)), ap1 = RA(0), ap2 = RA(1);
        int same = RA(10 + c), diff = RA(18 + c), ds = RA(16 + c), dd = RA(24 + (c ^ 1));
        int a = *rm(same - 2 + 0x80000 * (same < 2)), b = *rm(diff - 2 + 0x80000 * (diff < 2));
        int x = SAT(MUL(in + MUL(*rm(ds), RV(7)) - a, RV(2)) + a), y = SAT(MUL(in + MUL(*rm(dd), RV(7)) - b, RV(2)) + b);
        if (wr) { *rm(same) = (s16)x; *rm(diff) = (s16)y; }
        int o = MUL(*rm(RA(12 + c)), RV(3)) + MUL(*rm(RA(14 + c)), RV(4)) + MUL(*rm(RA(20 + c)), RV(5)) + MUL(*rm(RA(22 + c)), RV(6));
        u32 m1 = RA(26 + c), m2 = RA(28 + c); int t;
        t = *rm(m1 - ap1); o = SAT(o - MUL(t, RV(8))); if (wr) *rm(m1) = (s16)o; o = SAT(MUL(o, RV(8)) + t);
        t = *rm(m2 - ap2); o = SAT(o - MUL(t, RV(9))); if (wr) *rm(m2) = (s16)o; o = SAT(MUL(o, RV(9)) + t);
        out[c] = o;
    }
    rvb = (rvb + 2) & 0x7ffff; *ol = MUL(out[0], (s16)reg[0xc2]); *or_ = MUL(out[1], (s16)reg[0xc3]);
}
void spu_event(void) {
    s16 mix[64][2]; static int half, il, ir, rl, rr;
    for (int k = 0; k < 64; k++) {
        int L = 0, R_ = 0, vl = 0, vr = 0, prev = 0;
        int nsh = CTRL >> 10 & 15, nst = (CTRL >> 8 & 3) + 4; noise_t += nst;
        if (noise_t >= (0x20000u >> nsh)) { noise_t = 0; int p = (noise >> 15 ^ noise >> 12 ^ noise >> 11 ^ noise >> 10 ^ 1) & 1; noise = (u16)(noise << 1 | p); }
        if (CTRL & 0x8000) for (int n = 0; n < 24; n++) {
            Voice *v = &vo[n]; int amp = 0;
            if (v->on) {
                u32 i = v->pos >> 12, f = v->pos >> 4 & 255; const s16 *s = v->s + i;
                int x = VBIT(0xca, n) ? (s16)noise : (s[0] * kernel[0][f] + s[1] * kernel[1][f] + s[2] * kernel[2][f] + s[3] * kernel[3][f]) >> 15;
                amp = x * v->level >> 15; env(v, reg[n * 8 + 4] | (u32)reg[n * 8 + 5] << 16);
                int st = reg[n * 8 + 2]; if (n && VBIT(0xc8, n)) st = (int)((s16)st * (prev + 0x8000) >> 15) & 0xffff; if (st > 0x4000) st = 0x4000;
                v->pos += st; while (v->pos >= 28u << 12) { v->pos -= 28u << 12; next_block(v, n); if (!v->on) break; }
            }
            prev = v->last = amp; int l = amp * volume(reg[n * 8]) >> 14, r = amp * volume(reg[n * 8 + 1]) >> 14;
            L += l; R_ += r; if (VBIT(0xcc, n)) { vl += l; vr += r; }
        }
        if (!(CTRL & 0x4000)) L = R_ = vl = vr = 0;
        if (rd_ != wr_) { s16 *s = ring[rd_++ % RING]; if (!cdmute && CTRL & 1) {
            int a = SAT((s[0] * cdv[0] + s[1] * cdv[3]) >> 7), b = SAT((s[1] * cdv[2] + s[0] * cdv[1]) >> 7); a = a * (s16)reg[0xd8] >> 15; b = b * (s16)reg[0xd9] >> 15;
            L += a; R_ += b; if (CTRL & 4) { vl += a; vr += b; } } }
        il += SAT(vl); ir += SAT(vr); if (half ^= 1) { reverb(il / 2, ir / 2, &rl, &rr); il = ir = 0; }
        L = SAT(L + rl); R_ = SAT(R_ + rr);
        L = L * volume(reg[0xc0]) >> 14; R_ = R_ * volume(reg[0xc1]) >> 14; mix[k][0] = (s16)SAT(L); mix[k][1] = (s16)SAT(R_);
    }
    host_audio(mix[0], 64);
}
/* ---- registers ---- */
u32 spu_read(u32 a) {
    a = (a - 0x1f801c00) >> 1 & 0x1ff;
    if (a < 0xc0 && (a & 7) == 6) return (u32)vo[a >> 3].level;
    if (a < 0xc0 && (a & 7) == 7) return vo[a >> 3].rep >> 3;
    if (a == 0xce) return endx & 0xffff; if (a == 0xcf) return endx >> 16;
    if (a == 0xd7) return (CTRL & 0x3f) | irq_flag << 6;
    return reg[a];
}
void spu_write(u32 a, u16 v) {
    a = (a - 0x1f801c00) >> 1 & 0x1ff; reg[a] = v;
    if (a < 0xc0) { if ((a & 7) == 7) vo[a >> 3].rep = v * 8u; if ((a & 7) == 6) vo[a >> 3].level = v & 0x7fff; return; }
    switch (a) {
    case 0xc4: key(v, 1); break; case 0xc5: key((u32)v << 16, 1); break; case 0xc6: key(v, 0); break; case 0xc7: key((u32)v << 16, 0); break;
    case 0xd1: rvb = 0; break; case 0xd3: taddr = v * 8u; break; case 0xd5: if (!(v & 0x40)) irq_flag = 0; break;
    case 0xd4: check_irq(taddr, 2); memcpy(sram + taddr, &v, 2); taddr = (taddr + 2) & 0x7fffe; break;
    }
}
void spu_dma(u32 a, u32 n, int to) { check_irq(taddr, n * 4); for (u32 i = 0; i < n * 4; i++, taddr = (taddr + 1) & 0x7ffff) { if (to) sram[taddr] = (u8)rd8(a + i); else wr8(a + i, sram[taddr]); } }
void spu_reset(void) {
    memset(reg, 0, sizeof reg); memset(vo, 0, sizeof vo); endx = irq_flag = 0; rd_ = wr_ = 0;
    for (int f = 0; f < 256; f++) {      /* smooth 4-point interpolation with the hardware's soft, slightly dull response */
        double t = f / 256.0, w[4], s = 0; for (int i = 0; i < 4; i++) { double d = i - 1 - t; w[i] = exp(-d * d / (2 * 0.62 * 0.62)); s += w[i]; } for (int i = 0; i < 4; i++) kernel[i][f] = (s16)(w[i] / s * 32600);
    }
}
