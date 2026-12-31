/* The BIOS services the game uses, written natively. */
#include "psx.h"
#include <setjmp.h>
#include <stdlib.h>
#define A0 R(4)
#define A1 R(5)
#define A2 R(6)
#define A3 R(7)
#define V0 R(2)
const char *first_program = "SCUS_943.55";
static void bios_clear(void);
const char *card_path[2] = {"card1.mcd", "card2.mcd"};

/* ---- events ---- */
static struct { u32 used, cls, spec, mode, func, on, hit; } ev[64];
static void deliver(u32 cls, u32 spec) {
    for (int i = 0; i < 64; i++) if (ev[i].used && ev[i].on && ev[i].cls == cls && ev[i].spec & spec) {
        if (ev[i].mode == 0x1000) { if (ev[i].func) call(ev[i].func); } else ev[i].hit = 1;
    }
}
/* ---- exceptions ---- */
typedef struct Frame { jmp_buf j; struct Frame *up; } Frame;
static Frame *frame; static u32 chain[4], custom, clear_pad = 1, clear_rcnt[4] = {1, 1, 1, 1};
static u32 pad_buf[2], pad_on, pad_word;   /* pad_word: older games' single word for both pads */
static u32 pad_bits(void) {              /* pressed = 0, the pad's two bytes swapped, pad 1 in the low half */
    u32 w = 0; for (int p = 0; p < 2; p++) { u32 b = host_pad(p), v = b == ~0u ? 0xffff : ~b & 0xffff; w |= ((v >> 8 | v << 8) & 0xffff) << p * 16; } return w;
}
u8 pad_four[4]; int pad_real;
int pad_kinds[2] = {0x41, 0x41};         /* the first byte of what a controller answers; the test host can plug in others */
/* The four bytes after the buttons: the steering of a neGcon (0x23) or the sticks of an analog pad (0x53). Without left or right it swings slowly */
static void pad_sticks(u32 a, int kind, u32 b) {
    int turn = b & 0x80 ? 0 : b & 0x20 ? 255 : 96 + (int)(frame_count / 4 % 64), x = kind == 0x23 ? 0 : 2;
    for (int i = 0; i < 4; i++) wr8(a + i, kind == 0x23 ? 0 : 128);
    wr8(a + x, (u8)turn); if (kind == 0x23) { wr8(a + 1, b & 0x40 ? 200 : 0); wr8(a + 2, b & 0x80 ? 90 : 0); }
}
static void pads(void) {
    if (pad_word) wr32(pad_word, pad_bits());
    for (int p = 0; p < 2; p++) if (pad_buf[p]) {
        u32 b = host_pad(p);
        if (b == ~0u) { wr8(pad_buf[p], 0xff); continue; }
        wr8(pad_buf[p], 0); wr8(pad_buf[p] + 1, (u8)pad_kinds[p]); if (!p && pad_real) { if (pad_kinds[0] != 0x41) for (int i = 0; i < 4; i++) wr8(pad_buf[0] + 4 + i, pad_four[i]); } else if (pad_kinds[p] != 0x41) pad_sticks(pad_buf[p] + 4, pad_kinds[p], b); wr8(pad_buf[p] + 2, (u8)~b); wr8(pad_buf[p] + 3, (u8)~(b >> 8));
    }
}
#ifdef CLEAN                             /* without Sony's library: platform/pc/system.c is told of the interrupts */
void library_interrupts(void);
void bios_exception(void) {
    u32 sr = cpu.cop0[12]; Regs save; memcpy(&save, &cpu, sizeof save);
    cpu.cop0[12] = sr & ~0x401u;
    if (i_stat & i_mask & 1 && pad_on) pads();
    for (int c = 0; c < 3; c++) { u32 bit = 0x10u << c; if (i_stat & i_mask & bit) { i_stat &= ~bit; deliver(0xf2000000 + c, 2); } }
    library_interrupts();
    memcpy(&cpu, &save, sizeof save); cpu.cop0[12] = sr; hw_check_irq();
}
#else
void bios_exception(void) {
    Frame f; Regs save; u32 sr = cpu.cop0[12], epc = cpu.cop0[14];
    memcpy(&save, &cpu, sizeof save);
    cpu.cop0[14] = cpu.pc; cpu.cop0[13] = 0x400; cpu.cop0[12] = (sr & ~63u) | (sr << 2 & 63);
    f.up = frame; frame = &f;
    if (!setjmp(f.j)) {
        R(29) = 0x8000f000 - 0x400 * (f.up != 0);         /* BIOS exception stack */
        if (i_stat & i_mask & 1 && pad_on) { pads(); if (clear_pad) i_stat &= ~1u; }
        for (int p = 0; p < 4; p++)
            for (u32 e = chain[p], n = 0; e && n < 32; e = rd32(e), n++) {
                u32 f1 = rd32(e + 8), f2 = rd32(e + 4); if (!f1) continue;
                call(f1); if (V0 && f2) { A0 = V0; call(f2); }
            }
        for (int c = 0; c < 4; c++) { u32 bit = c == 3 ? 1 : 0x10u << c; if (i_stat & i_mask & bit) { deliver(0xf2000000 + c, 2); if (clear_rcnt[c]) i_stat &= ~bit; } }
        if (custom) {
            R(31) = rd32(custom); R(29) = rd32(custom + 4); R(30) = rd32(custom + 8);
            for (int i = 0; i < 8; i++) R(16 + i) = rd32(custom + 12 + i * 4);
            R(28) = rd32(custom + 44); V0 = 1; call(R(31));
            logf_("exception handler returned normally");
        } else i_stat &= ~i_mask;
    }
    frame = f.up; memcpy(&cpu, &save, sizeof save);
    cpu.cop0[12] = sr; cpu.cop0[14] = epc; hw_check_irq();
}
#endif
/* ---- memory cards: 128 KB images with the standard directory ---- */
static u8 card[2][0x20000]; static int card_ok[2];
static struct { int used, port, block, pos, size, dirent; } fd[16];
static struct { u32 cls, spec; } cq[8]; static int cn;
static char find_pat[24]; static int find_port, find_i;
static void card_sum(u8 *p) { u8 x = 0; for (int i = 0; i < 127; i++) x ^= p[i]; p[127] = x; }
static void card_format(int p) {
    memset(card[p], 0, 0x20000); card[p][0] = 'M'; card[p][1] = 'C'; card_sum(card[p]);
    for (int i = 1; i < 16; i++) { u8 *d = card[p] + i * 128; d[0] = 0xa0; d[8] = d[9] = 0xff; card_sum(d); }
    for (int i = 16; i < 36; i++) { u8 *d = card[p] + i * 128; memset(d, 0xff, 4); d[8] = d[9] = 0xff; card_sum(d); }
}
static void card_flush(int p) { FILE *f = fopen(card_path[p], "wb"); if (f) { fwrite(card[p], 1, 0x20000, f); fclose(f); } else logf_("cannot write %s", card_path[p]); }
static int card_load(int p) {
    if (card_ok[p]) return 1; FILE *f = card_path[p] ? fopen(card_path[p], "rb") : 0;
    if (f) { size_t n = fread(card[p], 1, 0x20000, f); fclose(f); if (n != 0x20000) return 0; }
    else if (p == 0) card_format(p); else return 0;
    return card_ok[p] = 1;
}
static void card_later(u32 cls, u32 spec, u32 delay) { if (cn < 8) { cq[cn].cls = cls; cq[cn++].spec = spec; } hw_schedule(EV_CARD, delay); }
void bios_card_event(void) { if (!cn) return; u32 c = cq[0].cls, s = cq[0].spec; memmove(cq, cq + 1, sizeof *cq * --cn); if (cn) hw_schedule(EV_CARD, 20000); Regs k; memcpy(&k, &cpu, sizeof k); deliver(c, s); memcpy(&cpu, &k, sizeof k); }
static void gstr(char *o, u32 a, int n) { int i = 0; for (; i < n - 1; i++) if (!(o[i] = (char)rd8(a + i))) break; o[i] = 0; }
static int card_name(u32 a, char *n) { char b[40]; gstr(b, a, 40); if (strncmp(b, "bu", 2) || !strchr(b, ':')) { logf_("file %s?", b); return -1; } snprintf(n, 22, "%s", strchr(b, ':') + 1); return b[2] == '1'; }
static int card_dir(int p, const char *n) { for (int i = 1; i < 16; i++) { u8 *d = card[p] + i * 128; if (d[0] == 0x51 && !strncmp((char *)d + 10, n, 20)) return i; } return 0; }
static u32 file_open(u32 name, u32 mode) {
    char n[24]; int p = card_name(name, n); if (p < 0 || !card_load(p)) return ~0u; int e = card_dir(p, n);
    if (mode & 0x200) {
        int blocks = (int)(mode >> 16), fr[16], k = 0; if (e || blocks < 1) return ~0u;
        for (int i = 1; i < 16 && k < blocks; i++) if ((card[p][i * 128] & 0xf0) == 0xa0) fr[k++] = i;
        if (k < blocks) return ~0u;
        for (int i = 0; i < k; i++) { u8 *d = card[p] + fr[i] * 128; memset(d, 0, 128); d[0] = i == 0 ? 0x51 : i == k - 1 ? 0x53 : 0x52; if (i == 0) { u32 s = (u32)blocks * 8192; memcpy(d + 4, &s, 4); strncpy((char *)d + 10, n, 20); } u16 nx = i == k - 1 ? 0xffff : (u16)(fr[i + 1] - 1); memcpy(d + 8, &nx, 2); card_sum(d); }
        card_flush(p); e = fr[0];
    }
    if (!e) return ~0u;
    for (int i = 2; i < 16; i++) if (!fd[i].used) { u32 s; memcpy(&s, card[p] + e * 128 + 4, 4); fd[i].used = 1; fd[i].port = p; fd[i].dirent = e; fd[i].pos = 0; fd[i].size = (int)s; return (u32)i; }
    return ~0u;
}
static u32 file_io(u32 h, u32 buf, u32 n, int wr) {
    if (h >= 16 || !fd[h].used) return ~0u; int p = fd[h].port; u32 done = 0;
    while (done < n && fd[h].pos < fd[h].size) {
        int b = fd[h].dirent; for (int k = fd[h].pos / 8192; k; k--) { u16 nx; memcpy(&nx, card[p] + b * 128 + 8, 2); if (nx == 0xffff) return done; b = nx + 1; }
        u8 *c = card[p] + b * 8192 + fd[h].pos % 8192; if (wr) *c = (u8)rd8(buf + done); else wr8(buf + done, *c); done++; fd[h].pos++;
    }
    if (wr) card_flush(p); card_later(0xf4000001, 4, 50000); return done;
}
static u32 file_find(u32 ent) {
    for (; find_i < 16; find_i++) {
        u8 *d = card[find_port] + find_i * 128; if (d[0] != 0x51) continue; const char *a = find_pat, *b = (char *)d + 10;
        while (*a && *a != '*' && (*a == *b || *a == '?')) a++, b++;
        if (*a && *a != '*') continue; if (!*a && *b) continue;
        for (int i = 0; i < 20; i++) wr8(ent + i, d[10 + i]); wr32(ent + 20, 0); u32 s; memcpy(&s, d + 4, 4); wr32(ent + 24, s); wr32(ent + 28, 0); wr32(ent + 32, (u32)find_i); find_i++; return ent;
    }
    return 0;
}
/* ---- printf ---- */
static void guest_printf(void) {
    char f[256], o[600]; int n = 0; gstr(f, A0, 256); u32 a = 1;
#define ARG() (a < 4 ? R(4 + a) : rd32(R(29) + a * 4))
    for (char *p = f; *p && n < 500; p++) {
        if (*p != '%') { o[n++] = *p; continue; }
        char s[16]; int k = 0; s[k++] = *p++; while (*p && strchr("-+ #0123456789.lh", *p) && k < 12) { if (*p != 'l' && *p != 'h') s[k++] = *p; p++; }
        if (!*p) break; s[k++] = *p; s[k] = 0; if (*p == '%') { o[n++] = '%'; continue; }
        u32 v = ARG(); a++; if (*p == 's') { char t[128]; gstr(t, v, 128); n += snprintf(o + n, 599 - n, "%s", t); } else if (strchr("dixXucop", *p)) { if (*p == 'p') s[k - 1] = 'x'; n += snprintf(o + n, 599 - n, s, v); }
        if (n > 598) n = 598;
    }
    while (n && o[n - 1] == '\n') n--; o[n] = 0; logf_("game: %s", o); V0 = (u32)n;
}
static u32 rnd = 1;
static jmp_buf exit_jmp;
void bios_call(u32 t, u32 fn) {
#ifdef HOOKS
    if (check_phase && !(t == 0xa0 && fn >= 0x15 && fn <= 0x2e)) check_unsafe("BIOS call");      /* those only copy and compare memory */
#endif
    static u8 seen[3][256]; int ti = (int)(t >> 4) - 10; char s[256];
    switch (t << 4 | fn) {
    /* A0 */
    case 0xa13: wr32(A0, R(31)); wr32(A0 + 4, R(29)); wr32(A0 + 8, R(30)); for (int i = 0; i < 8; i++) wr32(A0 + 12 + i * 4, R(16 + i)); wr32(A0 + 44, R(28)); V0 = 0; return;
    case 0xa15: { u32 d = A0; while (rd8(d)) d++; u32 q = A1; u8 c; do { c = (u8)rd8(q++); wr8(d++, c); } while (c); V0 = A0; return; }
    case 0xa17: case 0xa18: { u32 n = fn == 0x18 ? A2 : ~0u, i = 0; V0 = 0; for (; i < n; i++) { int x = (int)rd8(A0 + i), y = (int)rd8(A1 + i); if (x != y) { V0 = (u32)(x - y); return; } if (!x) return; } return; }
    case 0xa19: { u32 i = 0; u8 c; do { c = (u8)rd8(A1 + i); wr8(A0 + i++, c); } while (c); V0 = A0; return; }
    case 0xa1b: { u32 n = 0; while (rd8(A0 + n)) n++; V0 = n; return; }
    case 0xa27: for (u32 i = 0; i < A2; i++) wr8(A1 + i, (u8)rd8(A0 + i)); V0 = A0; return;
    case 0xa28: for (u32 i = 0; i < A1; i++) wr8(A0 + i, 0); V0 = A0; return;
    case 0xa2a: for (u32 i = 0; i < A2; i++) wr8(A0 + i, (u8)rd8(A1 + i)); V0 = A0; return;
    case 0xa2b: for (u32 i = 0; i < A2; i++) wr8(A0 + i, (u8)A1); V0 = A0; return;
    case 0xa2e: V0 = 0; for (u32 i = 0; i < A2; i++) if (rd8(A0 + i) == (A1 & 255)) { V0 = A0 + i; return; } return;
    case 0xa2f: rnd = rnd * 0x41c64e6d + 0x3039; V0 = rnd >> 16 & 0x7fff; return;
    case 0xa30: rnd = A0; return;
    case 0xa3f: guest_printf(); return;
    case 0xa39: case 0xa44: case 0xa9c: case 0xa9d: case 0xa70: case 0xa71: case 0xa72: case 0xaad: return;
    case 0xa49: gpu_gp0(A0); return;
    case 0xa51: { gstr(s, A0, 256); logf_("LoadExec %s", s); u32 pc = (u32)bios_load(s); if (pc) { bios_clear(); cpu_exec(pc); } V0 = 0; return; }
    case 0xaa0: bios_clear(); cpu_exec((u32)bios_load(first_program)); return;
    case 0xaab: { int p = A0 >> 4 & 1; int ok = card_load(p); card_later(0xf4000001, ok ? 4 : 0x100, 100000); V0 = 1; return; }
    case 0xaac: { int p = A0 >> 4 & 1; card_later(0xf4000001, card_load(p) ? 4 : 0x100, 200000); V0 = 1; return; }
    /* B0 */
    case 0xb07: deliver(A0, A1); return;
    case 0xb08: for (int i = 0; i < 64; i++) if (!ev[i].used) { ev[i].used = 1; ev[i].cls = A0; ev[i].spec = A1; ev[i].mode = A2; ev[i].func = A3; ev[i].on = ev[i].hit = 0; V0 = 0xf1000000u + (u32)i; return; } V0 = ~0u; return;
#define EV ev[A0 & 63]
    case 0xb09: EV.used = 0; V0 = 1; return;
    case 0xb0a: { u32 i = A0 & 63; while (!ev[i].hit) { CYC(50); POLL(cpu.pc); } ev[i].hit = 0; V0 = 1; return; }
    case 0xb0b: V0 = EV.hit; EV.hit = 0; CYC(30); return;
    case 0xb0c: EV.on = 1; EV.hit = 0; V0 = 1; return;
    case 0xb0d: EV.on = 0; V0 = 1; return;
    case 0xb12: pad_buf[0] = A0; pad_buf[1] = A2; V0 = 2; return;
    case 0xb13: pad_on = 1; clear_pad = 0; V0 = 1; return;
    case 0xb14: pad_on = 0; return;
    case 0xb15: pad_word = A1; wr32(pad_word, ~0u); pad_on = 1; clear_pad = 0; V0 = 1; return;
    case 0xb16: V0 = pad_bits(); if (pad_word) wr32(pad_word, V0); return;
    case 0xb17: if (frame) longjmp(frame->j, 1); logf_("ReturnFromException outside a handler"); return;
    case 0xb18: custom = 0; return;
    case 0xb19: custom = A0; return;
    case 0xb32: V0 = file_open(A0, A1); return;
    case 0xb33: if (A0 < 16 && fd[A0].used) { fd[A0].pos = (int)A1 + (A2 == 1 ? fd[A0].pos : 0); V0 = (u32)fd[A0].pos; } else V0 = ~0u; return;
    case 0xb34: V0 = file_io(A0, A1, A2, 0); return;
    case 0xb35: V0 = file_io(A0, A1, A2, 1); return;
    case 0xb36: if (A0 < 16) fd[A0].used = 0; V0 = A0; return;
    case 0xb38: longjmp(exit_jmp, 1);
    case 0xb3f: gstr(s, A0, 256); logf_("game: %s", s); return;
    case 0xb41: { char n[24]; int p = card_name(A0, n); if (p < 0) { V0 = 0; return; } card_format(p); card_ok[p] = 1; card_flush(p); V0 = 1; return; }
    case 0xb42: { int p = card_name(A0, find_pat); if (p < 0 || !card_load(p)) { V0 = 0; return; } find_port = p; find_i = 1; V0 = file_find(A1); return; }
    case 0xb43: V0 = file_find(A0); return;
    case 0xb45: { char n[24]; int p = card_name(A0, n), e; if (p < 0 || !card_load(p) || !(e = card_dir(p, n))) { V0 = 0; return; } for (;;) { u8 *d = card[p] + e * 128; u16 nx; memcpy(&nx, d + 8, 2); d[0] = (d[0] & 15) | 0xa0; card_sum(d); if (nx == 0xffff) break; e = nx + 1; } card_flush(p); V0 = 1; return; }
    case 0xb47: case 0xb48: case 0xb4a: case 0xb4b: case 0xb4c: case 0xb50: V0 = 1; return;
    case 0xb4e: case 0xb4f: { int p = A0 >> 4 & 1; u32 o = (A1 & 1023) * 128; if (!card_load(p)) { card_later(0xf0000011, 0x100, 50000); V0 = 1; return; } for (u32 i = 0; i < 128; i++) if (fn == 0x4e) card[p][o + i] = (u8)rd8(A2 + i); else wr8(A2 + i, card[p][o + i]); if (fn == 0x4e) card_flush(p); card_later(0xf0000011, 4, 50000); V0 = 1; return; }
#ifdef HOOKS
    case 0xb51: V0 = 0x80084000 + (A0 * 30 & 0x3ffe); return;       /* no BIOS font: any dots will do to compare */
#else
    case 0xb51: V0 = ~0u; return;                       /* no BIOS font */
#endif
    case 0xb56: V0 = 0x674; return;
    case 0xb57: V0 = 0x874; return;
    case 0xb5b: V0 = clear_pad; clear_pad = A0; return;
    /* C0 */
    case 0xc02: { u32 p = A0 & 3; wr32(A1, chain[p]); chain[p] = A1; V0 = 0; return; }
    case 0xc03: { u32 p = A0 & 3; if (chain[p] == A1) chain[p] = rd32(A1); else for (u32 e = chain[p]; e; e = rd32(e)) if (rd32(e) == A1) { wr32(e, rd32(A1)); break; } return; }
    case 0xc0a: V0 = clear_rcnt[A0 & 3]; clear_rcnt[A0 & 3] = A1; return;
    case 0xc19: return;
    }
    if (!seen[ti][fn]++) logf_("BIOS %X0:%02X not implemented (%x %x %x) from %08x", ti + 10, fn, A0, A1, A2, R(31));
}
void bios_reset(void) {
#ifndef CLEAN
    for (u32 i = 0; i < 0x80; i++) { wr32(0x674 + i * 4, 0x80004000); wr32(0x874 + i * 4, 0x80005000); }   /* patchable dummies */
#endif
    cpu.cop0[12] = 0x40000401;
}
int bios_load(const char *path) {
    static u8 exe[0x200000]; char p[128]; int k = 0; u32 h[16]; const char *s = strchr(path, ':'); s = s ? s + 1 : path; while (*s == '\\' || *s == '/') s++;
    for (; *s && *s != ';' && k < 127; s++) p[k++] = *s == '\\' ? '/' : *s; p[k] = 0;
    int n = disc_read_file(p, exe, sizeof exe); if (n < 2048 || memcmp(exe, "PS-X EXE", 8)) { logf_("cannot load program %s", p); return 0; }
    memcpy(h, exe + 16, 64); u32 size = h[3] < (u32)n - 2048 ? h[3] : (u32)n - 2048, at = h[2] & 0x1fffff; if (at + size > sizeof ram) return 0;
    cpu_forget_programs();
#ifdef CLEAN
    program_loaded(path);
#endif
    memcpy(ram + at, exe + 2048, size); if (h[7]) for (u32 i = 0; i < h[7]; i++) wr8(h[6] + i, 0);
    memset(&cpu.r, 0, sizeof cpu.r); R(28) = h[1]; R(29) = R(30) = 0x801ffff0; R(4) = 1; logf_("loaded %s", p); return (int)h[0];
}
#ifdef CLEAN
/* one program starts another: the memory of the old one is cleared, as the PS1's loader does */
void bios_next(const char *program) {
    bios_clear(); memset(ram + 0x10000, 0, 0x1b0000); if (!bios_load(program)) { host_fatal("Cannot read this game from the disc"); exit(1); }
}
#endif
void bios_unwound(void) { frame = 0; }
int bios_card_busy(void) { for (int i = 0; i < 16; i++) if (fd[i].used) return 1; return cn; }
void machine_reset(void) { hw_reset(); gpu_reset(); cd_reset(); mdec_reset(); spu_reset(); bios_reset(); }
void bios_restart(const char *program) {
    memset(ram, 0, sizeof ram); bios_clear(); cn = 0; machine_reset();
    u32 pc = (u32)bios_load(program); if (!pc) { host_fatal("Cannot read this game from the disc"); exit(1); }
    cpu_exec(pc);
}
static void bios_clear(void) { memset(ev, 0, sizeof ev); memset(chain, 0, sizeof chain); memset(fd, 0, sizeof fd); custom = pad_on = pad_word = 0; pad_buf[0] = pad_buf[1] = 0; clear_pad = 1; for (int i = 0; i < 4; i++) clear_rcnt[i] = 1; i_mask = 0; cpu.cop0[12] = 0x40000401; }
void bios_run(void) {
    u32 pc = (u32)bios_load(first_program); if (!pc) { host_fatal("Cannot read the game program from the disc"); return; }
    if (!setjmp(exit_jmp)) cpu_run(pc);
    logf_("game exited");
}
