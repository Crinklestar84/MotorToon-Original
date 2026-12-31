/* Windowless runner:  mt_test disc.cue frames [-s frame,frame,...|-e every] [-o dir] [-p "frame:buttons-hex[:length],..."] */
#include "psx.h"
#include <stdlib.h>
#include <stdarg.h>
static int last = 600, every; static const char *dir = ".", *shots = "", *pad = "";
void logf_(const char *f, ...) { va_list v; va_start(v, f); printf("[%u] ", frame_count); vprintf(f, v); printf("\n"); va_end(v); fflush(stdout); }
void host_fatal(const char *m) { logf_("FATAL %s", m); }
extern const char *first_program;
static u32 menu_since;                          /* a time written +N counts from the first main menu */
static u32 when(const char **p) { char *e; int rel = **p == '+'; u32 f = strtoul(*p + rel, &e, 10); *p = e; return !rel ? f : menu_since ? menu_since + f : ~0u - 100000; }
#ifdef CLEAN
#include "gamepad.h"
static const char *modern;               /* -A FRAME:FRAMES:X:LT:RT:BUTTONS,... a modern controller (hexadecimal buttons: src/gamepad.h); -V writes down each picture what the first car does */
static FILE *drive; static u32 modern_pad(void) {
    Gamepad g = {0}; for (const char *p = modern; *p; ) { u32 f = when(&p); int n, x, l, r, k, used = 0; if (sscanf(p, ":%d:%d:%d:%d:%x%n", &n, &x, &l, &r, &k, &used) < 5) break; p += used; if (*p) p++; if (frame_count >= f && frame_count < f + n) { g.x = x ? x : g.x; g.lt |= l; g.rt |= r; g.buttons |= k; } }
    pad_real = gamepad_can_steer(); pad_kinds[0] = pad_real ? 0x23 : 0x41; u32 b = gamepad_step(&g, pad_four);
    if (drive) { u32 c = !strcmp(first_program ? first_program : "", "R.EXE") ? 0x800d55d0 : 0x800dc210; fprintf(drive, "%u %d %d %d %d %04x %d %d %d\n", frame_count, pad_four[0], pad_four[1], pad_four[2], (s32)rd32(c + 0x98), b, (s32)rd32(c + 0xb4), (s32)rd32(c + 0xb8), (s32)rd32(c + 0x90)); }
    return b;
}
#endif
u32 host_pad(int port) { u32 b = 0;
#ifdef CLEAN
    if (!port && modern) return modern_pad();
#endif
     if (port) { extern int pad_kinds[2]; return pad_kinds[1] != 0x41 ? 0 : ~0u; } for (const char *p = pad; *p; ) { char *e; u32 f = when(&p); e = (char *)p; if (*e != ':') break; u32 v = strtoul(e + 1, &e, 16), n = 6; if (*e == ':') n = strtoul(e + 1, &e, 10); if (frame_count >= f && frame_count < f + n) b |= v; p = *e ? e + 1 : e; } return b; }
static FILE *wav; static u32 wav_n; static u64 sec_sum; static u32 sec_n, sec_clip;
void host_audio(const s16 *s, int n) {
    if (!wav) return; fwrite(s, 4, n, wav); wav_n += n;
    for (int i = 0; i < n * 2; i++) { sec_sum += (s64)s[i] * s[i]; sec_clip += s[i] == 32767 || s[i] == -32768; }
    if ((sec_n += n) >= 44100 * 5) { double r = (double)sec_sum / (sec_n * 2); u32 q = 0; while ((double)q * q < r) q++; logf_("audio rms %u, clipped %u", q, sec_clip); sec_sum = 0; sec_n = sec_clip = 0; }
}
static void wav_open(const char *p) { if ((wav = fopen(p, "wb"))) { u8 z[44] = {0}; fwrite(z, 1, 44, wav); } }
static void wav_close(void) { if (!wav) return; u32 h[11] = {0x46464952, 36 + wav_n * 4, 0x45564157, 0x20746d66, 16, 0x00020001, 44100, 176400, 0x00100004, 0x61746164, wav_n * 4}; fseek(wav, 0, SEEK_SET); fwrite(h, 4, 11, wav); fclose(wav); }
static u32 crc(const u8 *p, size_t n, u32 c) { while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xedb88320u : 0); } return c; }
static void be(u8 *p, u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void chunk(FILE *f, const char *t, const u8 *d, u32 n) { u8 b[8]; be(b, n); memcpy(b + 4, t, 4); fwrite(b, 1, 8, f); fwrite(d, 1, n, f); u32 c = ~crc(d, n, crc(b + 4, 4, ~0u)); be(b, c); fwrite(b, 1, 4, f); }
static void png(const char *name, const u32 *px, int w, int h) {
    u32 row = w * 3 + 1, rawn = row * h; u8 *z = malloc(rawn + h * 5 + 16), *q = z; *q++ = 0x78; *q++ = 1; u32 a = 1, b = 0;
    for (int y = 0; y < h; y++) { *q++ = y == h - 1; *q++ = row & 255; *q++ = row >> 8; *q++ = ~row & 255; *q++ = (~row >> 8) & 255; u8 *s = q; *q++ = 0; for (int x = 0; x < w; x++) { u32 c = *px++; *q++ = c >> 16; *q++ = c >> 8; *q++ = c; } for (; s < q; s++) { a = (a + *s) % 65521; b = (b + a) % 65521; } }
    be(q, b << 16 | a); q += 4; FILE *f = fopen(name, "wb"); if (f) { u8 h_[13]; be(h_, w); be(h_ + 4, h); h_[8] = 8; h_[9] = 2; h_[10] = h_[11] = h_[12] = 0; fwrite("\x89PNG\r\n\x1a\n", 1, 8, f); chunk(f, "IHDR", h_, 13); chunk(f, "IDAT", z, (u32)(q - z)); chunk(f, "IEND", h_, 0); fclose(f); } free(z);
}
static const char *pokes = "";                   /* -w frame:length:address:byte,... keeps a byte at a value */
#ifdef HOOKS
#include "check.h"
static void report(void) { { char f[300]; snprintf(f, sizeof f, "%s/ram.bin", dir); FILE *o = fopen(f, "wb"); if (o) { fwrite(ram, 1, 0x200000, o); fclose(o); } } int n = check_report(); logf_("%d functions wrong", n); }
#elif defined CLEAN
static void report(void) { char f[300]; snprintf(f, sizeof f, "%s/ram.bin", dir); FILE *o = fopen(f, "wb"); if (o) { fwrite(ram, 1, 0x200000, o); fclose(o); } }
#else
#define report() (void)0
#endif
static FILE *sums;                               /* -c FILE: a line per picture that differs from the one before: its number and a sum over it */
/* -q FILE writes down when the game shows which part of the picture memory. -y FILE: the clean game, whose work and loading take less time, waits
   for the moments another run wrote down so; its clock then goes with that run's, and so does everything given with a time */
static FILE *shown; extern void (*gpu_shown)(u32 where);
static u32 counter_at;                           /* -n ADDRESS, with -q: where the original counts pictures; the clean game takes that number over: the original loses some while it loads */
static void shown_note(u32 where) { fprintf(shown, "%x %llu %u\n", where, (unsigned long long)hw_now(), counter_at ? rd32(counter_at) : 0); fflush(shown); }
#ifdef CLEAN
void pass(s32 cycles);
static struct { u32 where, pictures; u64 at; } *lead; static int leads, led; void pictures_begin(s32 at);
static void shown_follow(u32 where) {
    for (int i = led; i < leads && i < led + 6; i++) if (lead[i].where == where) {
        while (hw_now() < lead[i].at) { u64 left = lead[i].at - hw_now(); pass(left < 2000 ? (s32)left : 2000); }
        pictures_begin((s32)(lead[i].pictures + (hw_now() - lead[i].at + FRAME_CYCLES / 2) / FRAME_CYCLES));       /* the two may use the halves of the memory the other way round: then this one was a moment ago */
        led = i + 1; return;
    }
}
static void lead_load(const char *f) {
    FILE *i = fopen(f, "r"); unsigned long long at; lead = calloc(200000, sizeof *lead);
    while (i && leads < 200000 && fscanf(i, "%x %llu %u", &lead[leads].where, &at, &lead[leads].pictures) == 3) { if (lead[leads].where == ~0u) menu_since = lead[leads].pictures; else lead[leads++].at = at; }          /* presses timed from the first menu come at the same moments too */
    if (!leads) { puts("no run to follow"); exit(2); }
    gpu_shown = shown_follow;
}
#else
static void lead_load(const char *f) { (void)f; }
#endif
static FILE *trace;                              /* -t FILE: a line per picture: which of the two screens is shown, the clock, where the program waits */
static u32 g_frame; static const char *g_name;   /* -g frame:PROGRAM restarts with another program */
void host_parallel(void (*fn)(int, int)) { for (int i = 0; i < 3; i++) fn(i, 3); }
void host_frame(void) {
    static u32 buf[1024 * 512 * HI_MAX * HI_MAX]; int w, h;
    if (sums) { static u32 before = 1; int ok = gpu_display(buf, 1024 * 512 * HI_MAX * HI_MAX, &w, &h); u32 c = ok ? crc((u8 *)buf, (size_t)(w * h) * 4, ~0u) : 0; if (c != before) { fprintf(sums, "%u %08x\n", frame_count, c); fflush(sums); before = c; } }
    if (!menu_since && rd8(first_program && !strcmp(first_program, "R.EXE") ? 0x80085b78 : 0x8008c728) == 1) { menu_since = frame_count; if (shown) fprintf(shown, "%x 0 %u\n", ~0u, menu_since); }
    for (const char *p = pokes; *p; ) { char *e; u32 f = when(&p), l = strtoul(p + 1, &e, 10), a = strtoul(e + 1, &e, 16), v = strtoul(e + 1, &e, 16); if (frame_count >= f && frame_count < f + l) wr8(a, v); p = *e ? e + 1 : e; }
    if (trace) { fprintf(trace, "%u %u %08x %08x %08x\n", frame_count, rd32(0x800897a8) & 1, rd32(0x8008ec88), cpu.pc, R(31)); fflush(trace); }
    if (g_name && frame_count >= g_frame) { hw_restart = g_name; g_name = 0; }
    int want = every && frame_count % every == 0; char n[600], k[16]; snprintf(k, 16, "%u", frame_count);
    for (const char *p = shots; *p; ) { size_t l = strcspn(p, ","); if (l == strlen(k) && !strncmp(p, k, l)) want = 1; p += l; if (*p) p++; }
    if (want) { int ok = gpu_display(buf, 1024 * 512 * HI_MAX * HI_MAX, &w, &h); snprintf(n, 600, "%s/f%05u.png", dir, frame_count); if (ok) png(n, buf, w, h); else logf_("screen blanked"); }
    if ((int)frame_count >= last) { static u32 v[1024 * 512]; for (int i = 0; i < 1024 * 512; i++) { u16 c = vram[i]; v[i] = (c & 31) << 19 | (c >> 5 & 31) << 11 | (c >> 10 & 31) << 3; } snprintf(n, 600, "%s/vram.png", dir); png(n, v, 1024, 512); wav_close(); report(); logf_("stopped, pc near %08x", cpu.pc); exit(0); }
}
/* -x PROGRAM starts another program of the disc; -b frame:address asks the main game to run the bonus game whose name is at address */
static u32 b_frame, b_name;
static void launch(void) { if (frame_count >= b_frame && cpu.cop0[12] & 1) { hw_debug_hook = 0; logf_("asking for a bonus game"); R(4) = b_name; R(29) -= 64; call(0x8004cb28); } }
int main(int c, char **v) {
    char err[600]; if (c < 3) return 2; last = atoi(v[2]);
    for (int i = 3; i + 1 < c; i += 2) switch (v[i][1]) { case 's': shots = v[i + 1]; break; case 'q': shown = fopen(v[i + 1], "w"); gpu_shown = shown_note; break; case 'y': lead_load(v[i + 1]); break; case 'n': counter_at = strtoul(v[i + 1], 0, 16); break; case 'c': sums = fopen(v[i + 1], "w"); break; case 'e': every = atoi(v[i + 1]); break; case 'o': dir = v[i + 1]; break; case 'p': pad = v[i + 1]; break;
#ifdef CLEAN
        case 'A': modern = v[i + 1]; break; case 'V': drive = fopen(v[i + 1], "w"); break;
#endif
         case 'a': wav_open(v[i + 1]); break; case 'u': gpu_set_scale(atoi(v[i + 1])); break; case 'w': pokes = v[i + 1]; break; case 'j': { extern int pad_kinds[2]; sscanf(v[i + 1], "%x,%x", &pad_kinds[0], &pad_kinds[1]); break; } case 't': trace = fopen(v[i + 1], "w"); break; case 'g': { char *e; g_frame = strtoul(v[i + 1], &e, 10); g_name = e + 1; break; } case 'x': first_program = v[i + 1]; break; case 'b': { char *e; b_frame = strtoul(v[i + 1], &e, 10); b_name = strtoul(e + 1, 0, 16); hw_debug_hook = launch; break; } }
#ifdef HOOKS
    for (int i = 3; i + 1 < c; i += 2) if (v[i][1] == 'm') check_mode = v[i + 1][0] == 'o' ? 0 : v[i + 1][0] == 'n' ? 1 : v[i + 1][0] == 's' ? 3 : 2; else if (v[i][1] == 'k') check_every = atoi(v[i + 1]); else if (v[i][1] == 'r') check_seed = (u32)atoi(v[i + 1]) * 7919 + 1;
#endif
#ifdef NATIVE_MEM
    { extern const char *card_path[2]; static char own[2][600]; for (int i = 0; i < 2; i++) { snprintf(own[i], 600, "%s/card%d.mcd", dir, i + 1); card_path[i] = own[i]; } }     /* each run its own memory cards */
#ifdef HOOKS
    pc_stack = (u32)&c + 0x1000;
#endif
    if (!mem_map()) { puts("game memory address not free"); return 1; }
#endif
    if (!disc_open(v[1], err, sizeof err)) { fprintf(stderr, "%s\n", err); return 1; }
    machine_reset(); bios_run(); return 0;
}
