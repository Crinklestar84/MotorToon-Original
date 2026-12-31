/* Time, interrupts, DMA, timers and the I/O address map. */
#include "psx.h"
u32 i_stat, i_mask, frame_count;
static u64 base; static s32 slice; static u64 due[EV_COUNT];
static u32 dpcr, dicr; static struct { u32 madr, bcr, chcr; } dma[7];
static struct { u64 start; u32 target, mode; u16 at; } tm[3];
static u32 memctl[16];
#define NEVER (~0ull)

u64 hw_now(void) { return base + (u64)(s64)(slice - cpu.cyc); }
static void retime(void) {              /* restart the countdown to the nearest event */
    u64 n = hw_now(), next = n + 20000;
    for (int i = 0; i < EV_COUNT; i++) if (due[i] < next) next = due[i];
    base = n; slice = next > n ? (s32)(next - n) : 0; cpu.cyc = slice;
}
static int irq_ready(void) { return (i_stat & i_mask) && (cpu.cop0[12] & 0x401) == 0x401; }
void hw_check_irq(void) { if (irq_ready()) { base = hw_now(); slice = cpu.cyc = 0; } }
void hw_schedule(int e, u64 c) { due[e] = hw_now() + c; retime(); hw_check_irq(); }
/* the same, counted from when the event now being handled was due: something regular must not drift because the program was late to look */
static u64 event_due;
void hw_schedule_next(int e, u64 c) { due[e] = event_due + c; retime(); hw_check_irq(); }
void hw_cancel(int e) { due[e] = NEVER; }
void hw_irq(int n) { i_stat |= 1u << n; hw_check_irq(); }

/* ---- timers ---- */
static u32 tm_div(int i) {              /* cycles per tick, 8 fractional bits */
    u32 src = tm[i].mode >> 8 & 3;
    if (i == 0 && src & 1) return 5 * 256;                   /* dot clock, approx. for 320 pixels */
    if (i == 1 && src & 1) return FRAME_CYCLES * 256ull / LINES;
    if (i == 2 && src & 2) return 8 * 256;
    return 256;
}
static u64 tm_ticks(int i) { return (hw_now() - tm[i].start) * 256 / tm_div(i) + tm[i].at; }
static u32 tm_period(int i) { return tm[i].mode & 8 && tm[i].target ? tm[i].target + 1 : 0x10000; }
static void tm_plan(void) {
    u64 best = NEVER;
    for (int i = 0; i < 3; i++) {
        if (!(tm[i].mode & 0x30)) continue;
        u64 t = tm_ticks(i); u32 per = tm_period(i), goal = tm[i].mode & 0x10 ? tm[i].target : 0xffff;
        if (goal >= per) goal = per - 1;
        u64 next = t - t % per + goal; if (next <= t) next += per;
        u64 at = tm[i].start + ((next - tm[i].at) * tm_div(i) + 255) / 256;
        if (at < best) best = at;
    }
    due[EV_TIMER] = best; retime();
}
extern int hw_keep_ticks;
static u64 tm_seen[3];
static void tm_event(void) {
    int behind = 0;
    for (int i = 0; i < 3; i++) if (tm[i].mode & 0x30) {
        u64 t = tm_ticks(i); u32 per = tm_period(i), goal = tm[i].mode & 0x10 ? tm[i].target : 0xffff;
        if (goal >= per) goal = per - 1;
        u64 hits = (t + per - goal) / per;
        if (hits > tm_seen[i]) { tm_seen[i] = hw_keep_ticks && hits > 1 ? tm_seen[i] + 1 : hits; behind |= tm_seen[i] < hits; tm[i].mode |= 0x800; if (tm[i].mode & 0x40 || hits == 1) hw_irq(4 + i); }
    }
    tm_plan();
    if (behind) { due[EV_TIMER] = hw_now() + 1000; retime(); }
}
static u32 tm_read(int i, int r) {
    if (r == 0) return (u32)(tm_ticks(i) % tm_period(i));
    if (r == 1) { u32 m = tm[i].mode; if (tm_ticks(i) >= tm[i].target) m |= 0x800; tm[i].mode &= ~0x1800u; return m; }
    return tm[i].target;
}
static void tm_write(int i, int r, u32 v) {
    if (r == 2) { u16 c = (u16)tm_read(i, 0); tm[i].target = v & 0xffff; tm[i].at = c; }
    else if (r == 1) { tm[i].mode = (v & 0x3ff) | 0x400; tm[i].at = 0; }
    else tm[i].at = (u16)v;
    tm[i].start = hw_now();
    u32 per = tm_period(i), goal = tm[i].mode & 0x10 ? tm[i].target : 0xffff; if (goal >= per) goal = per - 1;
    tm_seen[i] = (tm[i].at + per - goal) / per;
    tm_plan();
}

/* ---- DMA: the transfer happens at once, completion is signalled after a realistic delay ---- */
static void dma_done(int c) {
    dma[c].chcr &= ~0x11000000u;
    if (dicr & 1u << (16 + c)) { dicr |= 1u << (24 + c); if (dicr & 0x800000) hw_irq(3); }
}
static u32 words_of(int c) {
    u32 b = dma[c].bcr, bs = b & 0xffff ? b & 0xffff : 0x10000;
    return (dma[c].chcr >> 9 & 3) == 0 ? bs : bs * (b >> 16 ? b >> 16 : 0x10000);
}
static void dma_start(int c) {
    u32 a = (dma[c].madr & 0x1ffffc) | 0x80000000u, ch = dma[c].chcr, n = words_of(c), cost = 0;
    if (!(ch & 0x01000000) || !(dpcr & 8u << (c * 4))) return;
    if ((ch >> 9 & 3) == 0 && !(ch & 0x10000000)) return;
    switch (c) {
    case 0: mdec_dma_in(a, n); break;
    case 1: if (!mdec_dma_out(a, n)) return; cost = mdec_time(n); break;
    case 2:
        if ((ch >> 9 & 3) == 2) {
            u32 guard = 0; n = 0;
            for (;;) {
                u32 h = rd32(a), k = h >> 24;
                for (u32 i = 0; i < k; i++) gpu_gp0(rd32(a + 4 + i * 4));
                n += k + 1;
                if (h & 0x800000 || ++guard > 0x40000) break;
                a = (h & 0x1ffffc) | 0x80000000u;
            }
            dma[2].madr = 0xffffff; cost = n * 4;
        } else if (ch & 1) for (u32 i = 0; i < n; i++) gpu_gp0(rd32(a + i * 4));
        else for (u32 i = 0; i < n; i++) wr32(a + i * 4, gpu_read());
        break;
    case 3: cd_dma(a, n); cost = n * 8; break;
    case 4: spu_dma(a, n, ch & 1); cost = n * 4; break;
    case 6: for (u32 i = 0; i < n; i++, a -= 4) wr32(a, i == n - 1 ? 0xffffff : (a - 4) & 0x1fffff); break;
    }
    if ((ch >> 9 & 3) == 1) { dma[c].madr = (dma[c].madr + n * 4) & 0xffffff; dma[c].bcr &= 0xffff; }
    hw_schedule(EV_DMA0 + c, (cost ? cost : n) + 200);
}
void dma_mdec_ready(void) { if (dma[1].chcr & 0x01000000 && due[EV_DMA1] == NEVER) dma_start(1); }

/* ---- main event loop ---- */
void (*hw_debug_hook)(void);
static int busy, restart_wait; const char *hw_restart;
int hw_keep_ticks;
void hw_poll(void) {
    if (check_phase) { if (check_phase == 1 && cpu.cyc < -20000000) check_waits(); return; }     /* no interrupts while two versions are compared */
    if (busy) { retime(); return; }
    busy = 1;
    u64 n = hw_now();
    for (int e = 0; e < EV_COUNT; e++) if (due[e] <= n) {
        if (e == EV_VBLANK && hw_keep_ticks && (i_stat & i_mask & 1)) continue;      /* the last one is not answered yet: see psx.h */
        if (e == EV_TIMER && hw_keep_ticks && (i_stat & i_mask & 0x70)) continue;
        u64 was = due[e]; due[e] = NEVER; event_due = was;
        switch (e) {
        case EV_VBLANK: due[e] = was + FRAME_CYCLES; due[EV_VBLANK_END] = was + FRAME_CYCLES * 23 / LINES;
            frame_count++; gpu_vblank(1); host_frame(); i_stat |= 1; break;
        case EV_VBLANK_END: gpu_vblank(0); break;
        case EV_TIMER: tm_event(); break;
        case EV_CD_RESP: cd_response_event(); break;
        case EV_CD_SECTOR: cd_sector_event(); break;
        case EV_CARD: bios_card_event(); break;
        case EV_SPU: due[e] = was + CPU_HZ / 44100 * 64; spu_event(); break;
        default: dma_done(e - EV_DMA0);
        }
    }
    busy = 0;
    retime();
    if (hw_restart && !(bios_card_busy() && restart_wait++ < 300)) { const char *p = hw_restart; hw_restart = 0; restart_wait = 0; bios_restart(p); }
    if (irq_ready()) bios_exception();
    else if (hw_debug_hook) hw_debug_hook();
}
void hw_reset(void) {
    base = 0; slice = cpu.cyc = 0; busy = 0; memset(tm_seen, 0, sizeof tm_seen);
    for (int i = 0; i < EV_COUNT; i++) due[i] = NEVER;
    memset(dma, 0, sizeof dma); memset(tm, 0, sizeof tm); i_stat = i_mask = 0; dpcr = 0x07654321; dicr = 0;
    due[EV_VBLANK] = FRAME_CYCLES; due[EV_SPU] = 0; retime();
}

/* ---- I/O map ---- */
static u32 io_rd(u32 a) {
    if (a >= 0x1f801c00 && a < 0x1f802000) return spu_read(a);
    if (a >= 0x1f801080 && a < 0x1f8010f0) { int c = a >> 4 & 7; switch (a & 12) { case 0: return dma[c].madr; case 4: return dma[c].bcr; default: return dma[c].chcr; } }
    if (a >= 0x1f801100 && a < 0x1f801130) return tm_read(a >> 4 & 3, a >> 2 & 3);
    switch (a & ~3u) {
    case 0x1f801070: return i_stat; case 0x1f801074: return i_mask;
    case 0x1f8010f0: return dpcr;
    case 0x1f8010f4: return (dicr & 0x7fffffff) | ((dicr & 0x8000) || (dicr & 0x800000 && (dicr >> 16 & dicr >> 24 & 0x7f)) ? 0x80000000u : 0);
    case 0x1f801800: return cd_read(a);
    case 0x1f801810: return gpu_read(); case 0x1f801814: return gpu_stat();
    case 0x1f801820: case 0x1f801824: return mdec_read(a);
    case 0x1f801044: case 0x1f801054: return 5;
    }
    if (a >= 0x1f801000 && a < 0x1f801024) return memctl[(a & 63) >> 2];
    return 0;
}
/* The chips see only the game's memory. Clean C that hands them a local variable would have them read whatever is at the same low 24 bits there: say so */
static void address_check(int c, u32 v) {
    u32 here = (u32)(uintptr_t)&c, top = v >> 24;
    if (((top && top != 0x80 && top != 0xa0) || (v & 0xffffff) >= 0x200000 || v - here + 0x100000 < 0x200000) && v != 0xffffff)
        fprintf(stderr, "BAD ADDRESS %08x given to chip %d\n", (unsigned)v, c);
}
static void io_wr(u32 a, u32 v) {
    if (a >= 0x1f801c00 && a < 0x1f802000) { spu_write(a, (u16)v); return; }
    if (a >= 0x1f801080 && a < 0x1f8010f0) {
        int c = a >> 4 & 7;
        switch (a & 12) { case 0: address_check(c, v); dma[c].madr = v & 0xffffff; break; case 4: dma[c].bcr = v; break;
        default: dma[c].chcr = c == 6 ? (v & 0x51000000) | 2 : v;
            if (!(v & 0x01000000)) hw_cancel(EV_DMA0 + c); else dma_start(c); }
        return;
    }
    if (a >= 0x1f801100 && a < 0x1f801130) { tm_write(a >> 4 & 3, a >> 2 & 3, v); return; }
    switch (a & ~3u) {
    case 0x1f801070: i_stat &= v; return;
    case 0x1f801074: i_mask = v & 0x7ff; hw_check_irq(); return;
    case 0x1f8010f0: dpcr = v; for (int c = 0; c < 7; c++) if (due[EV_DMA0 + c] == NEVER) dma_start(c); return;
    case 0x1f8010f4: dicr = (dicr & 0x7f000000 & ~v) | (v & 0xff803f); return;
    case 0x1f801800: cd_write(a, v & 0xff); return;
    case 0x1f801810: gpu_gp0(v); return; case 0x1f801814: gpu_gp1(v); return;
    case 0x1f801820: case 0x1f801824: mdec_write(a, v); return;
    }
    if (a >= 0x1f801000 && a < 0x1f801024) memctl[(a & 63) >> 2] = v;
}
#ifdef HOOKS
static u32 rd_dev(u32 a, int size); static void wr_dev(u32 a, u32 v, int size);
#define FAST(a) (((a) & 0x1fffffffu) >= 0x1f800000u && ((a) & 0x1fffffffu) < 0x1f800400u)
u32 pc_stack;
#ifdef NATIVE_MEM                    /* clean C also hands its constant texts to the old code: the program itself can be read */
extern u8 __ImageBase[]; static int in_program(u32 a) { static u32 size; if (!size) { u32 at; memcpy(&at, __ImageBase + 0x3c, 4); memcpy(&size, __ImageBase + at + 0x50, 4); } return a - (u32)__ImageBase < size; }
#else
#define in_program(a) 0
#endif
u32 rd_slow(u32 a, int size) { if (ON_PC_STACK(a) || in_program(a)) { u32 v = 0; memcpy(&v, (void *)a, (size_t)size); return v; } if (!check_phase || FAST(a)) return rd_dev(a, size); u32 v = check_phase == 1 ? rd_dev(a, size) : 0; return check_io(a, v, size, 0); }
void wr_slow(u32 a, u32 v, int size) { if (ON_PC_STACK(a)) { memcpy((void *)a, &v, (size_t)size); return; } if (check_phase && !FAST(a)) check_io(a, v, size, 1); if (check_phase < 2 || FAST(a)) wr_dev(a, v, size); }
#define rd_slow rd_dev
#define wr_slow wr_dev
#endif
#ifdef CLEAN
#define OWN_ADDRESS(a) ((a) < 0x1f800000u || (a) >= 0x1f803000u)      /* clean C's variables */
#else
#define OWN_ADDRESS(a) 0
#endif
u32 rd_slow(u32 a, int size) {
    if (OWN_ADDRESS(a)) { u32 own = 0; memcpy(&own, (void *)(uintptr_t)a, (size_t)size); return own; }
    u32 p = a & 0x1fffffff, v = 0;
    if (p >= 0x1f800000 && p < 0x1f800400) { memcpy(&v, scratch + (p & 0x3ff & ~(u32)(size - 1)), size); return v; }
    if (p >= 0x1f801800 && p < 0x1f801804) { for (int i = 0; i < size; i++) v |= cd_read(p + i) << i * 8; return v; }
    if (p >= 0x1f801c00 && p < 0x1f802000) { v = spu_read(p & ~1u); if (size == 4) v |= spu_read(p + 2) << 16; return size == 1 && p & 1 ? v >> 8 : v; }
    if (p >= 0x1f801000 && p < 0x1f803000) return io_rd(p & ~3u) >> (p & 3) * 8;
    if (p >= 0x1fc00000) return 0;                      /* no BIOS ROM */
#ifdef TRAP_UNMAPPED
    __builtin_trap();
#endif
    static int warned; if (warned++ < 20) logf_("read%d of unmapped %08x near %08x", size * 8, a, cpu.pc);
    return 0;
}
void wr_slow(u32 a, u32 v, int size) {
    if (OWN_ADDRESS(a)) { memcpy((void *)(uintptr_t)a, &v, (size_t)size); return; }
    u32 p = a & 0x1fffffff;
    if (p >= 0x1f800000 && p < 0x1f800400) { memcpy(scratch + (p & 0x3ff & ~(u32)(size - 1)), &v, size); return; }
    if (p >= 0x1f801800 && p < 0x1f801804) { cd_write(p, v & 0xff); return; }
    if (p >= 0x1f801c00 && p < 0x1f802000) { spu_write(p & ~1u, (u16)v); if (size == 4) spu_write(p + 2, v >> 16); return; }
    if (p == 0x1f8010f6 && size == 2) { io_wr(0x1f8010f4, (dicr & 0xffff) | v << 16); return; }
    if (p >= 0x1f801000 && p < 0x1f803000) { io_wr(p & ~3u, v << (p & 3) * 8); return; }
    if (p >= 0x1ffe0000) return;                        /* cache control */
    static int warned; if (warned++ < 20) logf_("write%d of unmapped %08x near %08x", size * 8, a, cpu.pc);
}
