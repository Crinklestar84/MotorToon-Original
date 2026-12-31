/* Geometry coprocessor, from the public hardware documentation. */
#include "psx.h"
static u32 D[32], C[32]; static u32 flag;
#define S16(x) ((s32)(s16)(x))
#define IR(i) S16(D[8 + (i)])
static s32 mac[4];
static int sf, lm;
static s32 mrow(int m, int r, int c) { int i = r * 3 + c; return S16(C[m * 8 + i / 2] >> (i & 1) * 16); }   /* 0 rot, 1 light, 2 colour */
static s32 vec(int v, int c) { return c == 2 ? S16(D[v * 2 + 1]) : S16(D[v * 2] >> c * 16); }
static s64 chk(int i, s64 v) {             /* 44-bit accumulator */
    if (v > 0x7ffffffffffll) flag |= 1u << (31 - i); if (v < -0x80000000000ll) flag |= 1u << (28 - i);
    return (s64)((u64)v << 20) >> 20;
}
static s64 chk0(s64 v) { if (v > 0x7fffffffll) flag |= 1u << 16; if (v < -0x80000000ll) flag |= 1u << 15; return v; }
static void setir(int i, s32 v, int l) {
    s32 lo = l ? 0 : -0x8000;
    if (v < lo) { v = lo; flag |= 1u << (25 - i); } else if (v > 0x7fff) { v = 0x7fff; flag |= 1u << (25 - i); }
    D[8 + i] = (u32)v;
}
static void setmac(int i, s64 v) { mac[i] = (s32)(chk(i, v) >> sf); D[24 + i] = (u32)mac[i]; }
static void macir(int i, s64 v) { setmac(i, v); setir(i, mac[i], lm); }
static void push_rgb(void) {
    u32 c = D[6] & 0xff000000u;
    for (int i = 1; i <= 3; i++) { s32 v = mac[i] >> 4; if (v < 0) { v = 0; flag |= 1u << (22 - i); } else if (v > 255) { v = 255; flag |= 1u << (22 - i); } c |= (u32)v << (i - 1) * 8; }
    D[20] = D[21]; D[21] = D[22]; D[22] = c;
}
static void push_sz(s32 v) { if (v < 0) { v = 0; flag |= 1u << 18; } else if (v > 0xffff) { v = 0xffff; flag |= 1u << 18; } D[16] = D[17]; D[17] = D[18]; D[18] = D[19]; D[19] = (u32)v; }
static s32 satxy(s64 v, int bit) { if (v < -0x400) { flag |= 1u << bit; return -0x400; } if (v > 0x3ff) { flag |= 1u << bit; return 0x3ff; } return (s32)v; }
static u32 divide(u32 h, u32 z) {
    if (h >= z * 2) { flag |= 1u << 17; return 0x1ffff; }
    int s = 0; while (!(z << s & 0x8000)) s++;
    u64 n = (u64)h << s; u32 d = z << s, i = ((d & 0x7fff) + 0x40) >> 7;
    s32 t = (0x40000 / (s32)(i + 0x100) + 1) / 2 - 0x101; if (t < 0) t = 0;
    u32 u = (u32)t + 0x101;
    d = (0x2000080 - d * u) >> 8; d = (0x80 + d * u) >> 8;
    u64 q = (n * d + 0x8000) >> 16; return q > 0x1ffff ? 0x1ffff : (u32)q;
}
static void rtp(int v, int last) {
    s64 z = 0;
    for (int i = 1; i <= 3; i++) {
        s64 t = (s64)(s32)C[4 + i] << 12;
        for (int k = 0; k < 3; k++) t = chk(i, t + (s64)mrow(0, i - 1, k) * vec(v, k));
        mac[i] = (s32)(t >> sf); D[24 + i] = (u32)mac[i];
        if (i == 3) z = t;
    }
    setir(1, mac[1], lm); setir(2, mac[2], lm);
    s32 z12 = (s32)(z >> 12); if (z12 < -0x8000 || z12 > 0x7fff) flag |= 1u << 22;
    s32 l = lm ? 0 : -0x8000; D[11] = (u32)(mac[3] < l ? l : mac[3] > 0x7fff ? 0x7fff : mac[3]);
    push_sz(z12);
    s64 q = divide(C[26] & 0xffff, D[19]);
    s64 x = chk0(q * IR(1) + (s32)C[24]), y = chk0(q * IR(2) + (s32)C[25]);
    s32 sx = satxy(x >> 16, 14), sy = satxy(y >> 16, 13);
    D[12] = D[13]; D[13] = D[14]; D[14] = ((u32)sx & 0xffff) | (u32)sy << 16;
    if (last) {
        s64 m = chk0(q * S16(C[27]) + (s32)C[28]); D[24] = (u32)m; s64 p = m >> 12;
        if (p < 0) { p = 0; flag |= 1u << 12; } else if (p > 0x1000) { p = 0x1000; flag |= 1u << 12; }
        D[8] = (u32)p;
    } else D[24] = (u32)y;
}
static void light(int v) { for (int i = 1; i <= 3; i++) { s64 t = 0; for (int k = 0; k < 3; k++) t += (s64)mrow(1, i - 1, k) * vec(v, k); setmac(i, t); } for (int i = 1; i <= 3; i++) setir(i, mac[i], lm); }
static void color(void) {                  /* background + colour matrix * IR */
    s32 a[3] = { IR(1), IR(2), IR(3) };
    for (int i = 1; i <= 3; i++) { s64 t = (s64)(s32)C[12 + i] << 12; for (int k = 0; k < 3; k++) t = chk(i, t + (s64)mrow(2, i - 1, k) * a[k]); setmac(i, t); }
    for (int i = 1; i <= 3; i++) setir(i, mac[i], lm);
}
static void depth(const s64 in[3]) {       /* in + (far - in) * IR0 */
    for (int i = 1; i <= 3; i++) { s64 t = chk(i, ((s64)(s32)C[20 + i] << 12) - in[i - 1]); setir(i, (s32)(t >> sf), 0); }
    for (int i = 1; i <= 3; i++) macir(i, in[i - 1] + (s64)IR(i) * IR(0));
}
static s64 rgb(int i, u32 c) { return (s64)(c >> i * 8 & 255); }
static void modulate(int cue) {
    s64 in[3]; for (int i = 0; i < 3; i++) in[i] = (rgb(i, D[6]) * IR(i + 1)) << 4;
    if (cue) depth(in); else for (int i = 1; i <= 3; i++) macir(i, in[i - 1]);
}
void gte_cmd(u32 op) {
    flag = 0; sf = op & 0x80000 ? 12 : 0; lm = op >> 10 & 1;
    switch (op & 63) {
    case 0x01: rtp(0, 1); break;
    case 0x30: rtp(0, 0); rtp(1, 0); rtp(2, 1); break;
    case 0x06: { s64 x0 = S16(D[12]), y0 = S16(D[12] >> 16), x1 = S16(D[13]), y1 = S16(D[13] >> 16), x2 = S16(D[14]), y2 = S16(D[14] >> 16);
        D[24] = (u32)chk0(x0 * y1 + x1 * y2 + x2 * y0 - x0 * y2 - x1 * y0 - x2 * y1); break; }
    case 0x0c: { s64 a = IR(1), b = IR(2), c = IR(3), d1 = S16(C[0]), d2 = S16(C[2]), d3 = S16(C[4]);
        macir(1, d2 * c - d3 * b); macir(2, d3 * a - d1 * c); macir(3, d1 * b - d2 * a); break; }
    case 0x10: { s64 in[3]; for (int i = 0; i < 3; i++) in[i] = rgb(i, D[6]) << 16; depth(in); push_rgb(); break; }
    case 0x2a: for (int n = 0; n < 3; n++) { s64 in[3]; for (int i = 0; i < 3; i++) in[i] = rgb(i, D[20]) << 16; depth(in); push_rgb(); } break;
    case 0x11: { s64 in[3]; for (int i = 0; i < 3; i++) in[i] = (s64)IR(i + 1) << 12; depth(in); push_rgb(); break; }
    case 0x12: {
        int m = op >> 17 & 3, v = op >> 15 & 3, t = op >> 13 & 3; s32 in[3]; s64 r[3];
        for (int k = 0; k < 3; k++) in[k] = v == 3 ? IR(k + 1) : vec(v, k);
        for (int i = 1; i <= 3; i++) {
            s32 e[3]; for (int k = 0; k < 3; k++) e[k] = m < 3 ? mrow(m, i - 1, k) : i == 1 ? (k == 0 ? -(s32)((D[6] & 255) << 4) : k == 1 ? (s32)((D[6] & 255) << 4) : IR(0)) : S16(i == 2 ? C[1] : C[2]);
            s64 tr = t == 3 ? 0 : (s64)(s32)C[(t == 0 ? 4 : t == 1 ? 12 : 20) + i] << 12;
            if (t == 2) { s64 f = chk(i, tr + (s64)e[0] * in[0]); s32 q = (s32)(f >> sf), lo = 0; (void)lo; if (q < -0x8000 || q > 0x7fff) flag |= 1u << (25 - i); r[i-1] = chk(i, chk(i, (s64)e[1] * in[1]) + (s64)e[2] * in[2]); }
            else { s64 a = tr; for (int k = 0; k < 3; k++) a = chk(i, a + (s64)e[k] * in[k]); r[i-1] = a; }
        }
        for (int i = 1; i <= 3; i++) macir(i, r[i - 1]);
        break; }
    case 0x13: light(0); color(); modulate(1); push_rgb(); break;
    case 0x16: for (int v = 0; v < 3; v++) { light(v); color(); modulate(1); push_rgb(); } break;
    case 0x14: color(); modulate(1); push_rgb(); break;
    case 0x1b: light(0); color(); modulate(0); push_rgb(); break;
    case 0x3f: for (int v = 0; v < 3; v++) { light(v); color(); modulate(0); push_rgb(); } break;
    case 0x1c: color(); modulate(0); push_rgb(); break;
    case 0x1e: light(0); color(); push_rgb(); break;
    case 0x20: for (int v = 0; v < 3; v++) { light(v); color(); push_rgb(); } break;
    case 0x28: for (int i = 1; i <= 3; i++) setmac(i, (s64)IR(i) * IR(i)); for (int i = 1; i <= 3; i++) setir(i, mac[i], lm); break;
    case 0x29: modulate(1); push_rgb(); break;
    case 0x2d: case 0x2e: { s64 t = (op & 63) == 0x2d ? (s64)S16(C[29]) * (D[17] + D[18] + D[19]) : (s64)S16(C[30]) * (D[16] + D[17] + D[18] + D[19]);
        D[24] = (u32)chk0(t); t >>= 12; if (t < 0) { t = 0; flag |= 1u << 18; } else if (t > 0xffff) { t = 0xffff; flag |= 1u << 18; } D[7] = (u32)t; break; }
    case 0x3d: for (int i = 1; i <= 3; i++) macir(i, (s64)IR(0) * IR(i)); push_rgb(); break;
    case 0x3e: for (int i = 1; i <= 3; i++) macir(i, ((s64)(s32)D[24 + i] << sf) + (s64)IR(0) * IR(i)); push_rgb(); break;
    default: logf_("GTE command %02x?", op & 63);
    }
    if (flag & 0x7f87e000) flag |= 0x80000000u;
    C[31] = flag;
}
void gte_state(u32 *d, u32 *c, int put) { if (put) { memcpy(D, d, sizeof D); memcpy(C, c, sizeof C); } else { memcpy(d, D, sizeof D); memcpy(c, C, sizeof C); } }
u32 gte_read(int n) {
    switch (n) {
    case 1: case 3: case 5: case 8: case 9: case 10: case 11: return (u32)S16(D[n]);
    case 7: case 16: case 17: case 18: case 19: return D[n] & 0xffff;
    case 15: return D[14];
    case 28: case 29: { u32 v = 0; for (int i = 0; i < 3; i++) { s32 c = IR(i + 1) >> 7; v |= (u32)(c < 0 ? 0 : c > 31 ? 31 : c) << i * 5; } return v; }
    }
    return D[n];
}
void gte_write(int n, u32 v) {
    switch (n) {
    case 15: D[12] = D[13]; D[13] = D[14]; D[14] = v; return;
    case 28: D[28] = v & 0x7fff; for (int i = 0; i < 3; i++) D[9 + i] = (v >> i * 5 & 31) << 7; return;
    case 30: { D[30] = v; u32 x = v & 0x80000000u ? ~v : v; int k = 0; while (k < 32 && !(x & 0x80000000u >> k)) k++; D[31] = (u32)k; return; }
    case 29: case 31: return;
    }
    D[n] = v;
}
u32 gte_readc(int n) { switch (n) { case 4: case 12: case 20: case 26: case 27: case 29: case 30: return (u32)S16(C[n]); } return C[n]; }
void gte_writec(int n, u32 v) { if (n == 4 || n == 12 || n == 20) v = (u32)S16(v);       /* the unused half repeats the sign */ if (n == 31) { v &= 0x7ffff000; if (v & 0x7f87e000) v |= 0x80000000u; } C[n] = v; }
