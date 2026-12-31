/* Motion decoder (movies). */
#include "psx.h"
#include <math.h>
static u32 cmd, left; static u16 in[0x20000]; static u32 nin, want;
static u8 qy[64], qc[64]; static s16 cosm[64];
static u8 *out; static u32 on, opos, ocap; static u32 ctl;
#include <stdlib.h>
static const u8 zz[64] = {0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};
static void emit(const void *p, u32 n) { if (on + n > ocap) { ocap = (on + n) * 2; out = realloc(out, ocap); } memcpy(out + on, p, n); on += n; }
static void idct(const s32 *b, s32 *o) {
    s64 t[64];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { s64 s = 0; for (int u = 0; u < 8; u++) s += (s64)b[u * 8 + x] * cosm[u * 8 + y]; t[y * 8 + x] = s; }
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { s64 s = 0; for (int u = 0; u < 8; u++) s += t[y * 8 + u] * cosm[u * 8 + x];
        s32 v = (s32)((s + 0x7fffffffll) >> 32); o[y * 8 + x] = v < -128 ? -128 : v > 127 ? 127 : v; }
}
static int block(u32 *p, const u8 *q, s32 *o) {
    s32 b[64] = {0}; while (*p < nin && in[*p] == 0xfe00) ++*p;
    if (*p >= nin) return 0;
    u16 w = in[(*p)++]; int k = 0, qs = w >> 10; s32 v = (s32)((w & 0x3ff) ^ 0x200) - 0x200; v *= qs ? q[0] : 2;
    for (;;) {
        if (v < -0x400) v = -0x400; if (v > 0x3ff) v = 0x3ff;
        b[qs ? zz[k] : k] = v;
        if (*p >= nin) break;
        w = in[(*p)++]; k += (w >> 10) + 1; if (k > 63) break;
        v = (s32)((w & 0x3ff) ^ 0x200) - 0x200; v = qs ? (v * q[k] * qs + 4) >> 3 : v * 2;
    }
    idct(b, o); return 1;
}
static void decode(void) {
    int depth = cmd >> 27 & 3, sgn = cmd >> 26 & 1; u16 b15 = cmd >> 25 & 1 ? 0x8000 : 0; u32 p = 0;
    if (opos == on) opos = on = 0;
    if (depth < 2) {
        s32 y[64]; while (block(&p, qy, y)) { u8 o[64]; for (int i = 0; i < 64; i++) o[i] = (u8)(y[i] + (sgn ? 0 : 128)); if (depth) emit(o, 64); else { u8 h[32]; for (int i = 0; i < 32; i++) h[i] = o[i*2] >> 4 | (o[i*2+1] & 0xf0); emit(h, 32); } }
        return;
    }
    for (;;) {
        s32 cr[64], cb[64], y[4][64]; u8 o[768];
        if (!block(&p, qc, cr) || !block(&p, qc, cb)) break;
        for (int i = 0; i < 4; i++) if (!block(&p, qy, y[i])) return;
        for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) {
            s32 Y = y[(j >> 3) * 2 + (i >> 3)][(j & 7) * 8 + (i & 7)], r = cr[(j >> 1) * 8 + (i >> 1)], b = cb[(j >> 1) * 8 + (i >> 1)];
            s32 c[3] = { Y + ((r * 359 + 128) >> 8), Y - ((b * 88 + r * 183 + 128) >> 8), Y + ((b * 454 + 128) >> 8) };
            for (int k = 0; k < 3; k++) { s32 v = c[k] < -128 ? -128 : c[k] > 127 ? 127 : c[k]; if (!sgn) v += 128; c[k] = v & 255; }
            if (depth == 2) { u8 *d = o + (j * 16 + i) * 3; d[0] = (u8)c[0]; d[1] = (u8)c[1]; d[2] = (u8)c[2]; }
            else { u16 v = (u16)(c[0] >> 3 | c[1] >> 3 << 5 | c[2] >> 3 << 10 | b15); memcpy(o + (j * 16 + i) * 2, &v, 2); }
        }
        emit(o, depth == 2 ? 768 : 512);
    }
}
static void word(u32 v) {
    if (!left) {
        cmd = v; nin = 0; switch (v >> 29) { case 1: left = v & 0xffff; break; case 2: left = v & 1 ? 32 : 16; break; case 3: left = 32; break; }
        want = left; return;
    }
    in[nin++] = (u16)v; in[nin++] = (u16)(v >> 16);
    if (--left) return;
    if (cmd >> 29 == 1) { decode(); dma_mdec_ready(); }
    else if (cmd >> 29 == 2) { memcpy(qy, in, 64); if (cmd & 1) memcpy(qc, (u8 *)in + 64, 64); }
    else memcpy(cosm, in, 128);
}
void mdec_dma_in(u32 a, u32 n) { for (u32 i = 0; i < n; i++) word(rd32(a + i * 4)); }
int mdec_dma_out(u32 a, u32 n) {
    if (on - opos < n * 4) { if (on == opos || left) return 0; }
    for (u32 i = 0; i < n * 4; i++) wr8(a + i, opos < on ? out[opos++] : 0);
    return 1;
}
/* The real chip makes about 9000 blocks of 16x16 dots a second. If it is much faster, a strip of a movie is overwritten before it has gone to the screen */
u32 mdec_time(u32 words) { int depth = cmd >> 27 & 3; return words * 4 / (depth == 2 ? 768u : depth == 3 ? 512u : 384u) * (CPU_HZ / 9000); }
u32 mdec_read(u32 a) {
    if (!(a & 4)) { u32 v = 0; if (opos + 4 <= on) { memcpy(&v, out + opos, 4); opos += 4; } return v; }
    return (on == opos) << 31 | (left != 0) << 29 | (ctl >> 30 & 1) << 28 | (ctl >> 29 & 1 && on != opos) << 27 | (cmd >> 25 & 15) << 23 | ((left - 1) & 0xffff);
}
void mdec_write(u32 a, u32 v) { if (!(a & 4)) word(v); else { ctl = v; if (v & 0x80000000u) { left = 0; on = opos = 0; cmd = 0; } } }
void mdec_reset(void) { left = on = opos = 0; }
