/* Runs the old and the new version of a function on the same state and compares everything they changed. */
#include "psx.h"
#include "check.h"
#include <stdlib.h>
#include <setjmp.h>
void gte_state(u32 *d, u32 *c, int put);
int check_phase, check_mode, check_every = 50;
#define PAGE 4096
int mem_written(int *page);
typedef struct { u8 r[0x200000], s[0x400]; Cpu c; u32 gd[32], gc[32]; } State;   /* only written pages of r are kept up to date */
static State before, after; static int pages[512];
static struct { u32 a, v; } undo[256]; static int nundo;      /* words changed on purpose by alter() */ static struct { u32 a, v; u8 size, write; } io[4096]; static int nio, iio; static const char *unsafe;
typedef struct { u32 calls, checked, altered, bad, skipped; const char *why; u8 *br; u32 silent, bytes, missed; } Stat; static Stat *st; static int shown[1024];
static void init(void) { if (!st) { hw_keep_ticks = 1; st = calloc((size_t)nhooked + 1, sizeof *st); for (int i = 0; i < nhooked; i++) st[i].br = calloc((size_t)hooked[i].branches + 1, 1); } }
static void save(State *x) { memcpy(x->s, scratch, sizeof x->s); x->c = cpu; gte_state(x->gd, x->gc, 0); }
static void load(State *x) { memcpy(scratch, x->s, sizeof x->s); cpu = x->c; gte_state(x->gd, x->gc, 1); }
int branch_note(int id, int c) { init(); if (check_mode != 1) st[id >> 12].br[id & 4095] |= c ? 2 : 1; return c; }
/* With made-up inputs the old version must not reach the BIOS or wait: it is stopped there. With the real ones it goes on. */
static jmp_buf stop; static int made_up;
void check_unsafe(const char *why) { unsafe = why; if (made_up && check_phase == 1) longjmp(stop, 1); }
/* The old version waits for the hardware, which stands still during a comparison: it goes on normally and is not compared */
static int going_on;
void check_waits(void) { check_unsafe("waits for the hardware"); going_on = 1; check_phase = 0; cpu.cyc = 0; }
u32 check_io(u32 a, u32 v, int size, int write) {
    { static int t = -1; if (t < 0) t = getenv("IOTRACE") ? atoi(getenv("IOTRACE")) : 0; if (t && check_phase == 1 && nio < t) logf_("IO %08x %s %x ra %08x", a, write ? "write" : "read", v, R(31)); }
    if (check_phase == 1) { if (nio < 4096) { io[nio].a = a; io[nio].v = v; io[nio].size = (u8)size; io[nio++].write = (u8)write; } else unsafe = "too much hardware access"; return v; }
    if (iio >= nio || io[iio].a != a || io[iio].size != size || io[iio].write != write || (write && io[iio].v != v)) { unsafe = "different hardware access"; return 0; }
    return io[iio++].v;
}
static u32 result(int ret, u32 v) { switch (ret) { case 1: return v & 0xff; case -1: return (u32)(s8)v; case 2: return v & 0xffff; case -2: return (u32)(s16)v; case 0: return 0; default: return v; } }
static void differ(int n, const char *what, u32 a, u32 o, u32 w) {
    if (shown[n]++ < 12) logf_("DIFF %s call %u: %s %08x old %08x new %08x  (args %x %x %x %x)", hooked[n].name, st[n].calls, what, a, o, w, before.c.r[4], before.c.r[5], before.c.r[6], before.c.r[7]);
}
volatile unsigned check_serial; u32 check_seed = 12345;
static u32 rnd(void) { static u32 s; if (!s) s = check_seed; s ^= s << 13; s ^= s >> 17; return s ^= s << 5; }
static u32 between(int lo, int hi) { u32 span = (u32)hi - (u32)lo + 1, r = rnd(); return (u32)lo + (span ? (rnd() % 4 == 0 ? r % (span < 16 ? span : 16) : r % span) : r >> rnd() % 32); }
static void poke(u32 a, u32 v, int size) {
    if (IS_RAM(a) && nundo < 256) { undo[nundo].a = a & ~3u; undo[nundo++].v = rd32(a & ~3u); }
    if (size == 1) wr8(a, (u8)v); else if (size == 2) wr16(a, (u16)v); else wr32(a, v);
}
static void alter(const Alter *a) {
    for (; a->kind; a++) {
        if (a->lo != a->hi && rnd() % 3 == 0) continue;      /* fixed values always apply: they make a call valid */
        if (a->kind == 'c') { for (int i = 0; i < a->lo; i++) poke((u32)a->from + (u32)i * 4, rd32((u32)a->to + (u32)i * 4), 4); continue; }
        if (a->kind == 'D') { poke((u32)a->from, rd32((u32)a->from) + between(a->lo, a->hi), 4); continue; }
        if (a->kind == 'b') { poke((u32)a->from + rnd() % (u32)(a->to - a->from + 1), between(a->lo, a->hi), 1); continue; }
        if (a->kind == 'm') { poke(((u32)a->from + rnd() % (u32)(a->to - a->from + 1)) & ~1u, between(a->lo, a->hi), 2); continue; }
        if (a->kind == 'M') { poke((u32)a->from, between(a->lo, a->hi), 4); continue; }
        u32 sp = R(29), v = a->arg < 4 ? R(4 + a->arg) : rd32(sp + (u32)a->arg * 4), nv = v;
        switch (a->kind) {
        case 'v': nv = between(a->lo, a->hi); break;
        case '~': nv = v + between(-a->lo, a->lo); break;
        case '+': nv = v + between(0, a->lo); break;
        case 'h': poke(v + (between(a->from, a->to) & ~1u), between(a->lo, a->hi), 2); break;
        case 'B': poke(v + between(a->from, a->to), between(a->lo, a->hi), 1); break;
        case 'W': { u32 p = v + (between(a->from, a->to) & ~3u); poke(p, rd32(p) + between(a->lo, a->hi), 4); break; }
        case 'w': poke(v + (between(a->from, a->to) & ~3u), between(a->lo, a->hi), 4); break;
        }
        if (a->arg < 4) R(4 + a->arg) = nv; else poke(sp + (u32)a->arg * 4, nv, 4);
    }
}
static int now;
/* A clean function may have been called with pointers to local variables of clean C: from native_from to pc_stack. The old version changes them first */
u32 native_from; static u8 native[2][0x20000];
/* keep: go on with the old version's result; otherwise put everything back as it was */
static int in_work(const Hooked *h, u32 a) { for (int i = 0; i < 8; i += 2) if (a >= (u32)h->work[i] && a < (u32)h->work[i + 1]) return 1; return 0; }
static jmp_buf crash;
int check_may_go_on(void) { return check_phase == 2; }
void check_go_on(void) { longjmp(crash, 1); }
/* Words the original leaves as it finds them. The picture library notes where the last rectangle was, often a local variable;
   a sound asked for by a script (8005e0e4) has two fields that are never set. Then the same three in Grand Prix R */
#define MATRICES_SUB 0x44ed4
static int left_open(u32 a) {
    extern const char *first_program; int r = !strcmp(first_program, "R.EXE");
    if (strstr(first_program, "TANK.EXE") || strstr(first_program, "SUB.EXE")) {      /* the views Sony's library put aside, above those still in use */
        u32 views = strstr(first_program, "TANK.EXE") ? 0x62c9c : MATRICES_SUB, used; memcpy(&used, ram + views, 4);
        return a >= views + 4 + used && a < views + 4 + 0x280;
    }
    return r ? a == 0xa2420 || a == 0xdaa00 || a == 0xdaa08 : a == 0xa9060 || a == 0xe14e0 || a == 0xe14e8;
}
#ifdef CHECK_SILENT
/* A forgotten "x = 0" shows nothing while x is 0 anyway; so did a forgotten call that gives the car back to the player who has it. So: note the bytes the
   old version writes as they were, without having read them; put something else there; compare again on that state */
int silent_on; static int silent_want; enum { FRESH, READ, SAME, OTHER }; static u8 silent_how[0x200000]; static u32 silent_list[200000]; static int silents;
static void silent_forget(void) { for (int i = 0; i < silents; i++) silent_how[silent_list[i]] = 0; silents = 0; }
static void silent_note(u32 a, u8 how) { if (!silent_how[a]) { if (silents == 200000) return; silent_list[silents++] = a; } silent_how[a] = how; }
void silent_read(u32 a, int size) { for (int i = 0; i < size; i++) if (a + i < 0x200000 && silent_how[a + i] == FRESH) silent_note(a + i, READ); }
void silent_write(u32 a, u32 v, int size) {
    for (int i = 0; i < size && a + i < 0x200000; i++) {
        u8 *how = &silent_how[a + i]; int same = ram[a + i] == (u8)(v >> i * 8);
        if (*how == FRESH || (*how == SAME && !same)) silent_note(a + i, same ? SAME : OTHER);
    }
}
#endif
static void compare(int n, int keep) {
    now = n;
    const Hooked *h = &hooked[n]; Stat *t = &st[n]; int bad = 0; unsafe = 0; nio = iio = 0;
    check_serial++; { static int first = 1; int k = mem_written(pages); if (first) { memcpy(before.r, ram, sizeof before.r); first = 0; } else for (int i = 0; i < k; i++) memcpy(before.r + pages[i] * PAGE, ram + pages[i] * PAGE, PAGE); }
    u32 nf = native_from, nl = nf ? pc_stack - 0x1000 - nf : 0; native_from = 0; if (nl > sizeof native[0]) nl = 0; memcpy(native[0], (void *)nf, nl);
    save(&before);
    static u8 mark[512]; memset(mark, 0, sizeof mark);     /* 1: written by the old version, 2: by the new one */
    check_phase = 1; made_up = !keep;
#ifdef CHECK_SILENT
    silent_on = !keep && silent_want; silent_forget();
#endif
    if (!setjmp(stop)) h->old();
#ifdef CHECK_SILENT
    silent_on = 0;
#endif
    u32 ro = result(h->ret, R(2)); save(&after); int no = mem_written(pages);
    for (int i = 0; i < no; i++) { u32 a = (u32)pages[i] * PAGE; mark[pages[i]] = 1; memcpy(after.r + a, ram + a, PAGE); }
    if (unsafe) {
        check_phase = going_on = 0; t->skipped++; t->why = unsafe;
        if (!keep) { for (int i = 0; i < no; i++) memcpy(ram + pages[i] * PAGE, before.r + pages[i] * PAGE, PAGE); load(&before); }
        else for (int i = 0; i < no; i++) memcpy(before.r + pages[i] * PAGE, ram + pages[i] * PAGE, PAGE);
        return;
    }
    for (int i = 0; i < no; i++) memcpy(ram + pages[i] * PAGE, before.r + pages[i] * PAGE, PAGE);
    memcpy(native[1], (void *)nf, nl); memcpy((void *)nf, native[0], nl);
    mem_written(pages); load(&before); check_phase = 2; int fell = 0; if (!setjmp(crash)) h->new_(); else { fell = 1; bad = 1; differ(n, "crashed", 0, 0, 0); } check_phase = 0; u32 rn = fell ? ro : result(h->ret, R(2));
    for (u32 a = 0; a < nl; a += 4) { u32 o, w; memcpy(&o, native[1] + a, 4); memcpy(&w, (void *)(nf + a), 4); if (o != w) { differ(n, "caller's variable", a, o, w); bad = 1; break; } }
    if (ro != rn) { differ(n, "result", 0, ro, rn); bad = 1; }
    if (unsafe || iio != nio) { differ(n, unsafe ? unsafe : "missing hardware access", 0, (u32)nio, (u32)iio); bad = 1; }
    /* dead stack: everything below the caller's stack pointer, and the argument slots the callee owns */
    u32 sp = before.c.r[29] & 0x1fffff, lo = sp > 0x4000 ? sp - 0x4000 : 0, hi = sp + (h->args > 4 ? (u32)h->args * 4 : 16);
    int nn = mem_written(pages), told = 0; for (int i = 0; i < nn; i++) mark[pages[i]] |= 2;
    for (u32 p = 0; p < 512; p++) {
        if (!mark[p]) continue;
        u8 *want = (mark[p] & 1 ? after.r : before.r) + p * PAGE, *got = ram + p * PAGE;
        if (memcmp(want, got, PAGE)) for (u32 a = 0; a < PAGE && told < 6; a += 4) {
            u32 o, w; memcpy(&o, want + a, 4); memcpy(&w, got + a, 4);
            if (o != w && p * PAGE + a >= 0x20 && !left_open(p * PAGE + a) && !(p * PAGE + a >= lo && p * PAGE + a < hi)) { differ(n, "memory", (p * PAGE + a) | 0x80000000u, o, w); bad = 1; told++; }
        }
        if (check_mode == 3) memcpy(before.r + p * PAGE, got, PAGE); else memcpy(got, keep ? want : before.r + p * PAGE, PAGE);
    }
    for (u32 a = 0; a < 0x400; a += 4) { u32 o, w; memcpy(&o, after.s + a, 4); memcpy(&w, scratch + a, 4); if (o != w && !in_work(h, a)) { differ(n, "fast memory", a | 0x1f800000u, o, w); bad = 1; break; } }
    u32 d[32], c[32]; gte_state(d, c, 0); for (int i = 0; i < 31; i++) if (i != 27 && i != 28 && c[i] != after.gc[i]) { differ(n, "3D chip setting", (u32)i, after.gc[i], c[i]); bad = 1; break; }
    t->checked++; t->bad += bad;
    if (check_mode == 3) cpu.cyc = after.c.cyc; else load(keep ? &after : &before);
}
#ifdef CHECK_SILENT
static void compare_silent(int n) {                          /* on the state the game is in, which stays as it is */
    static State real; static u32 at[200000]; static u8 was[200000]; int k = 0; Stat *t = &st[n];
    u32 sp = R(29) & 0x1fffff, lo = sp > 0x4000 ? sp - 0x4000 : 0, hi = sp + 0x40, seen = t->checked, bad = t->bad;
    save(&real); silent_want = 1; compare(n, 0); silent_want = 0; load(&real);
    if (t->checked == seen) return;                          /* could not be compared */
    for (int i = 0; i < silents; i++) { u32 a = silent_list[i]; if (silent_how[a] == SAME && a >= 0x20 && !(a >= lo && a < hi)) at[k++] = a; }
    if (k && t->bad == bad) {
        for (int i = 0; i < k; i++) { was[i] = ram[at[i]]; ram[at[i]] ^= 0x55; }
        compare(n, 0); load(&real); t->silent++; t->bytes += (u32)k; if (t->bad != bad) t->missed++;
        for (int i = 0; i < k; i++) ram[at[i]] = was[i];
    }
    t->checked = seen;
}
#else
#define compare_silent(n) (void)0
#endif
/* Functions the test runs hardly reach (`call:` in game/replaced.txt) are called here, one after the other, on the state the game is in */
static void call_one(int draw) {                              /* draw: the functions named ..._draw, which need the camera */
    static int nexts[2]; static State real; int n = 0, next = nexts[draw];
    for (int i = 0; i < nhooked && !n; i++) {
        next = (next + 1) % nhooked; if (!hooked[next].call || !(strstr(hooked[next].name, "_draw") || strstr(hooked[next].name, "polygons")) == draw) continue;
        int open = st[next].altered < 60; for (int b = 0; b < hooked[next].branches && !open; b++) open = st[next].br[b] != 3;
        if (open) n = next + 1;                             /* go on only with those that still have paths never reached */
    }
    nexts[draw] = next;
    if (!n) return;
    const Hooked *h = &hooked[--n]; save(&real);
    R(29) -= 64; for (int i = 0; i < h->ncall; i++) if (i < 4) R(4 + i) = h->call[i]; else poke(R(29) + (u32)i * 4, h->call[i], 4);
    if (h->alter) alter(h->alter);
    compare_silent(n);
    compare(n, 0); st[n].checked--; st[n].altered++; load(&real);
    while (nundo) { nundo--; wr32(undo[nundo].a, undo[nundo].v); }
}
/* CALLS=FROM-TO writes down every call between these two pictures, with the time after it */
static void call_note(const char *name) {
    static u32 from, to; static int asked;
    if (!asked) { const char *w = getenv("CALLS"); asked = 1; if (w) sscanf(w, "%u-%u", &from, &to); }
    if (frame_count >= from && frame_count <= to && to) logf_("CALL %s %llu", name, (unsigned long long)hw_now());
}
/* A `loop` is not compared, and in clean C its own work takes no emulated time. LOOPS=FILE writes down when each begins and ends in the old version;
   CHARGE=NAME:CYCLES,... makes the clean version of NAME last that much longer, to tell a difference in time from a difference in what it does.
   CYCLES+n adds one for each thing in a list of n (order_clear, which the PS1 leaves to a chip) */
int check_n;
/* The time goes by in small steps, with that of the calls it made, so that no interrupt of the screen is missed (the clock of the game counts them) */
static void spend(s32 cycles) {
    s32 late = cycles;
    if (cpu.cyc < 0) { late -= cpu.cyc; cpu.cyc = 0; }
    for (; late > 0; late -= 20000) { cpu.cyc -= late < 20000 ? late : 20000; POLL(cpu.pc); }
}
void check_charge(const char *name) {
    const char *p = getenv("CHARGE"); size_t l = strlen(name);
    if (check_mode != 3 || check_phase) return;
    call_note(name);
    while (p && *p) { if (!strncmp(p, name, l) && p[l] == ':') { char *e; s32 cycles = strtol(p + l + 1, &e, 10); spend(*e == '+' ? cycles + check_n : cycles); } p += strcspn(p, ","); if (*p) p++; }
}
static void loop_run(const Hooked *h) {
    static FILE *f; static int depth, asked; u64 from = hw_now();
    if (!asked) { const char *name = getenv("LOOPS"); asked = 1; if (name) f = fopen(name, "w"); }
    depth++;
    if (check_mode == 3) { s32 n = (s32)R(5); h->new_(); check_n = n; check_charge(h->name); } else h->old();
    depth--; if (check_mode != 3) call_note(h->name);
    if (f) { fprintf(f, "%u %d %s %llu %llu\n", frame_count, depth, h->name, (unsigned long long)from, (unsigned long long)hw_now()); fflush(f); }
}
void hook(int n) {
    init(); Stat *t = &st[n]; const Hooked *h = &hooked[n];
    if (check_phase == 1 || check_mode == 0 || going_on) { if (!check_phase) t->calls++; h->old(); return; }
    if (check_phase == 2 || check_mode == 1) { if (!check_phase) t->calls++; h->new_(); return; }
    if (h->loop) { t->calls++; loop_run(h); return; }
    t->calls++; if (t->calls > 100 && t->calls % (u32)check_every) { h->old(); return; }
    if (h->alter && check_every > 1 && (t->calls <= 100 || t->calls % 1000 == 0)) {
        static State real; save(&real);
        for (int i = 0; i < 8; i++) {
            alter(h->alter); compare_silent(n); compare(n, 0); t->checked--; t->altered++; load(&real);
            while (nundo) { nundo--; wr32(undo[nundo].a, undo[nundo].v); }
        }
    }
    if (t->silent < 60 || t->calls % 1000 == 0) compare_silent(n);
    compare(n, 1); call_note(h->name);
    if (check_every > 1 && !strcmp(h->name, "lap_update")) for (int i = 0; i < 24; i++) call_one(0);     /* a race is on */
    if (check_every > 1 && !strcmp(h->name, "weapons_draw")) for (int i = 0; i < 6; i++) call_one(1);    /* and is being drawn */
}
int check_report(void) {
    init(); int wrong = 0; u32 sum = 2166136261u;
    for (u32 a = 0; a < 0x1f8000; a++) sum = (sum ^ ram[a]) * 16777619u;     /* all but the stack */
    logf_("MEMORY %08x", sum);
    for (int i = 0; i < nhooked; i++) {
        int seen = 0; char miss[200] = ""; int k = 0;
        for (int b = 0; b < hooked[i].branches; b++) { seen += (st[i].br[b] & 1) + (st[i].br[b] >> 1); if (st[i].br[b] != 3 && k < 160) k += sprintf(miss + k, " %d%s", b, st[i].br[b] == 0 ? "?" : st[i].br[b] == 1 ? "T" : "F"); }
        logf_("CHECK %-28s calls %7u checked %5u altered %5u wrong %4u skipped %4u%s%s paths %d/%d%s%s", hooked[i].name, st[i].calls, st[i].checked, st[i].altered, st[i].bad, st[i].skipped, st[i].why ? " " : "", st[i].why ? st[i].why : "", seen, hooked[i].branches * 2, *miss ? " never:" : "", miss);
        if (st[i].silent) logf_("SILENT %s %u %u %u", hooked[i].name, st[i].silent, st[i].bytes, st[i].missed);
        wrong += st[i].bad != 0;
    }
    return wrong;
}
const char *check_where(void) {
    static char b[200]; if (!check_phase) return "normal running";
    snprintf(b, sizeof b, "%s version of %s, args %x %x %x %x", check_phase == 1 ? "old" : "new", hooked[now].name, before.c.r[4], before.c.r[5], before.c.r[6], before.c.r[7]); return b;
}
