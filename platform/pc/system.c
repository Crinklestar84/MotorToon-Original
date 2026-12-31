/* PC: time, interrupts, transfers and the small services of the PS1's system. */
#include "psx.h"
#include "pc.h"
enum { PICTURE = 1, DISC = 4, TRANSFER = 8, ON = 0x401, TRANSFERS = 0x1f801080, TRANSFERS_ON = 0x1f8010f0, TRANSFERS_TOLD = 0x1f8010f4, CLOCKS = 0x1f801100, LINE_CLOCK = 0x1f801110 };
static int depth, started; static s32 pictures, last_wait; static u64 last_time;
static void *when_picture; static void (*when_transfer[7])(void); static u32 quiets;

void pass(s32 cycles) { cpu.cyc -= cycles; POLL(0); }
void wait_next(void) { if (cpu.cyc >= 0) cpu.cyc = -1; POLL(0); }
void moment(void) { wait_next(); }
int interrupted(void) { return depth; }
u32 system_call(u32 table, u32 what, u32 a, u32 b, u32 c, u32 d) { R(4) = a; R(5) = b; R(6) = c; R(7) = d; bios_call(table, what); return R(2); }

/* ---- interrupts ---- */
void interrupts_off(void) { cpu.cop0[12] &= ~(u32)ON; }
void interrupts_on(void) { if (depth) return; cpu.cop0[12] |= ON; hw_check_irq(); POLL(0); }
static void told(void) {
    u32 on = 0; for (int i = 0; i < 7; i++) if (when_transfer[i]) on |= 1u << i;
    on &= ~quiets;
    wr32(TRANSFERS_TOLD, (on ? 0x800000 | on << 16 : 0));
}
void interrupts_start(void) {
    if (started) return;
    started = 1; when_picture = 0; quiets = 0; memset(when_transfer, 0, sizeof when_transfer); pictures = last_wait = 0;
    i_stat = 0; i_mask = PICTURE | DISC | TRANSFER; wr32(TRANSFERS_ON, 0xfffffff); told();
    system_call(0xb0, 0x5b, 0, 0, 0, 0); system_call(0xc0, 0x0a, 3, 0, 0, 0);     /* the picture's interrupt stays for us */
    wr32(LINE_CLOCK + 4, 0x107); wr32(LINE_CLOCK, 0);                              /* it counts lines from here on */
    cpu.cop0[12] |= ON;
}
void interrupts_stop(void) { started = 0; i_mask = 0; }
/* src/bios.c calls this for each interrupt, after the controllers and the clocks */
void library_interrupts(void) {
    depth++;
    for (u32 now; (now = i_stat & i_mask & (PICTURE | DISC | TRANSFER)) != 0; ) {
        i_stat &= ~now;
        if (now & PICTURE) { pictures++; if (when_picture) call_place(when_picture, 0, 0); }
        if (now & DISC) disc_interrupt();
        if (now & TRANSFER) {
            u32 all = rd32(TRANSFERS_TOLD), done = all >> 24 & 0x7f;
            wr32(TRANSFERS_TOLD, (all & 0xffffff) | done << 24);
            for (int i = 0; i < 7; i++) if (done >> i & 1 && when_transfer[i]) when_transfer[i]();
        }
    }
    depth--;
}
void *picture_call(void *f) { void *before = when_picture; when_picture = f; return before; }

/* for tests (-y in src/host_headless.c): the original loses count of some pictures while it loads, this version does not */
void pictures_begin(s32 at) { last_wait += at - pictures; pictures = at; }

/* ---- transfers between memory and the chips ---- */
void transfer_call(int channel, void (*f)(void)) { when_transfer[channel] = f; told(); }
void transfer_quiet(int channel, int quiet) { if (quiet) quiets |= 1u << channel; else quiets &= ~(1u << channel); told(); }
int transfer_runs(int channel) { return rd32(TRANSFERS + 8 + (u32)channel * 16) >> 24 & 1; }
void transfer_start(int channel, const void *at, u32 size, u32 how) {
    u32 t = TRANSFERS + (u32)channel * 16;
    wr32(t, (u32)at); wr32(t + 4, size); wr32(t + 8, how);
}

/* ---- pictures and clocks ---- */
/* how: -1: how many pictures so far, 0: until the next one, n: until n pictures after the last wait, 1: only how many lines since then */
s32 frame_wait(s32 how) {
    s32 lines = (s32)((hw_now() - last_time) / (FRAME_CYCLES / LINES)) & 0xffff;
    if (how < 0) { pass(20); return pictures; }                              /* the game may do this until a time has come */
    if (how == 1) return lines;
    s32 until = pictures + 1;
    if (how > 0 && last_wait + how - 1 >= until) until = last_wait + how;
    if (!started) { pass((until - pictures) * FRAME_CYCLES / 2); return -1; }           /* nobody counts any more: the original gives up after a while */
    while (pictures - until < 0) wait_next();
    last_wait = pictures; last_time = hw_now();
    return lines;
}
s32 clock_set(u32 clock, s32 most, s32 how) {
    u32 n = clock & 0xffff, c = CLOCKS + n * 16, mode;
    if (n >= 3) return 0;
    if (n == 2) mode = how & 1 ? 0x48 : 0x248; else mode = 0x48 | (how & 0x10 ? 1 : 0) | (how & 1 ? 0 : 0x100);
    wr32(c + 4, 0); wr32(c + 8, (u32)most); wr32(c + 4, mode | (how & 0x1000 ? 0x10 : 0));
    return 1;
}
s32 clock_start(u32 clock) { u32 n = clock & 0xffff; i_mask |= n == 3 ? PICTURE : 0x10u << n; return n < 3; }
s32 ticks_low(u32 clock) { u32 n = clock & 0xffff; return n < 3 ? (s32)(rd32(CLOCKS + n * 16) & 0xffff) : pictures; }
void short_wait(s32 loops) { pass(loops * 7); }

/* ---- the rest: src/bios.c does it ---- */
#define P(x) ((u32)(size_t)(x))
#define ASK(name, args, table, what, a, b, c, d) s32 name args { return (s32)system_call(table, what, P(a), P(b), P(c), P(d)); }
#define DO(name, args, table, what, a, b, c, d) void name args { system_call(table, what, P(a), P(b), P(c), P(d)); }
ASK(card_ask, (s32 port), 0xa0, 0xab, port, 0, 0, 0)
ASK(card_read_head, (s32 port), 0xa0, 0xac, port, 0, 0, 0)
ASK(card_clear, (s32 port), 0xb0, 0x4e, port, 0x3f, 0, 0)
DO(cards_begin, (s32 with_pads), 0xb0, 0x4a, with_pads, 0, 0, 0)
DO(cards_go, (void), 0xb0, 0x4b, 0, 0, 0, 0)
DO(cards_end, (void), 0xb0, 0x4c, 0, 0, 0, 0)
DO(card_files_start, (void), 0xa0, 0x70, 0, 0, 0, 0)
DO(cards_by_themselves, (s32 on), 0xa0, 0xad, on, 0, 0, 0)
ASK(file_open, (const char *name, u32 how), 0xb0, 0x32, name, how, 0, 0)
ASK(file_seek, (s32 file, s32 at, s32 from), 0xb0, 0x33, file, at, from, 0)
ASK(file_read, (s32 file, void *to, s32 size), 0xb0, 0x34, file, to, size, 0)
ASK(file_write, (s32 file, const void *data, s32 size), 0xb0, 0x35, file, data, size, 0)
ASK(file_close, (s32 file), 0xb0, 0x36, file, 0, 0, 0)
ASK(file_erase, (const char *name), 0xb0, 0x45, name, 0, 0, 0)
void *file_first(const char *name, void *to) { return (void *)system_call(0xb0, 0x42, P(name), P(to), 0, 0); }
void *file_next(void *to) { return (void *)system_call(0xb0, 0x43, P(to), 0, 0, 0); }
ASK(device_format, (const char *device), 0xb0, 0x41, device, 0, 0, 0)
const u8 *console_letter(u32 shift_jis) { (void)shift_jis; return (const u8 *)~0u; }        /* the PS1's own Japanese letters */
ASK(debug_print, (const char *text), 0xa0, 0x3f, text, 0, 0, 0)
void code_changed(void) {}
ASK(event_open, (u32 of, u32 what, u32 how, void *f), 0xb0, 0x08, of, what, how, f)
ASK(event_on, (s32 event), 0xb0, 0x0c, event, 0, 0, 0)
ASK(event_off, (s32 event), 0xb0, 0x0d, event, 0, 0, 0)
ASK(event_close, (s32 event), 0xb0, 0x09, event, 0, 0, 0)
s32 event_test(s32 event) { pass(30); return (s32)system_call(0xb0, 0x0b, (u32)event, 0, 0, 0); }        /* the game may ask until it has come */
DO(pads_room_set, (void *a, s32 a_size, void *b, s32 b_size), 0xb0, 0x12, a, a_size, b, b_size)
DO(pads_begin, (void), 0xb0, 0x13, 0, 0, 0, 0)
DO(pads_end, (void), 0xb0, 0x14, 0, 0, 0, 0)
void pads_clear_interrupt(s32 on) { (void)on; }                                    /* ours are never cleared by the system */
ASK(noise, (void), 0xa0, 0x2f, 0, 0, 0, 0)

/* ---- the cable to another console: none here ---- */
s32 serial_do(s32 what, s32 a, s32 b) { (void)a; (void)b; (void)what; return 0; }
void serial_add(void) {}
void serial_remove(void) {}

void program_run(s32 count, const char *const *words, u32 start, u32 stack, u32 globals) { (void)start; (void)stack; (void)globals; game_go(count > 1 ? words[1] : ""); }
void system_reset(void) { depth = started = 0; pictures = last_wait = 0; last_time = hw_now(); when_picture = 0; quiets = 0; memset(when_transfer, 0, sizeof when_transfer); }
