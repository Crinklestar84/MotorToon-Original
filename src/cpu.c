#include "psx.h"
#include <stdlib.h>
#include <stdarg.h>
#include <setjmp.h>
Cpu cpu;
#ifndef NATIVE_MEM
u8 ram[0x200000], scratch[0x400];
#endif
typedef struct { const Program *p; void (**table)(void); } Slot;
static Slot slot[4]; static int nslot;      /* programs and modules currently in memory */

static void slot_set(int i, const Program *p) {
    free(slot[i].table); slot[i].p = p; slot[i].table = calloc((p->end - p->base) / 4 + 1, sizeof *slot[i].table);
    for (int k = 0; k < p->count; k++) slot[i].table[(p->funcs[k].addr - p->base) / 4] = p->funcs[k].fn;
}
static void slot_drop(int i) { free(slot[i].table); slot[i] = slot[--nslot]; slot[nslot].table = 0; slot[nslot].p = 0; }
void cpu_forget_programs(void) { while (nslot) slot_drop(nslot - 1); }
static jmp_buf top; static u32 next_pc;
void cpu_exec(u32 pc) { next_pc = pc; longjmp(top, 1); }
void cpu_run(u32 pc) { next_pc = pc; if (setjmp(top)) bios_unwound(); call(next_pc); }
void cpu_code_changed(u32 a, u32 n) {
    a = (a & 0x1fffff) | 0x80000000u;
    for (int i = nslot - 1; i >= 0; i--) if (a < slot[i].p->code_hi && a + n > slot[i].p->code_lo) slot_drop(i);
}
static int match(const Program *p) {
    u32 h = 0x811c9dc5; for (u32 a = p->code_lo; a < p->code_hi; a += 4) h = (h ^ rd32(a)) * 0x01000193u;
    return h == p->hash;
}
static int find_module(u32 v) {
    for (int i = 0; modules[i]; i++) {
        int loaded = 0; for (int k = 0; k < nslot; k++) loaded |= slot[k].p == modules[i];
        if (loaded || v < modules[i]->code_lo || v >= modules[i]->code_hi || !match(modules[i])) continue;
        if (nslot == 4) slot_drop(3);
        for (int k = nslot - 1; k >= 0; k--) if (modules[i]->code_lo < slot[k].p->code_hi && modules[i]->code_hi > slot[k].p->code_lo) slot_drop(k);
        slot[nslot].table = 0; slot_set(nslot++, modules[i]); logf_("running %s", modules[i]->name);
        if (v == modules[i]->pc0 && strncmp(modules[i]->name, "eng_", 4) && v != next_pc) cpu_exec(v);
        return 1;
    }
    return 0;
}
static void fatal(const char *fmt, ...) {
    char b[600]; va_list v; va_start(v, fmt); int n = vsnprintf(b, 300, fmt, v); va_end(v);
    for (int i = 0; i < 32; i += 4) n += snprintf(b + n, sizeof b - n, "\nr%-2d %08x %08x %08x %08x", i, R(i), R(i+1), R(i+2), R(i+3));
    host_fatal(b); FILE *d = fopen("work/crash_ram.bin", "wb"); if (d) { fwrite(ram, 1, sizeof ram, d); fclose(d); } exit(3);
}
void call(u32 a) {
    u32 p = a & 0x1fffffff;
    if (p == 0xa0 || p == 0xb0 || p == 0xc0) { bios_call(p, R(9) & 0xff); return; }
    u32 v = p | 0x80000000u;
    if (!(v & 3)) do for (int i = 0; i < nslot; i++) {
        const Program *q = slot[i].p; void (*f)(void);
        if (v >= q->base && v < q->end && (f = slot[i].table[(v - q->base) / 4])) { f(); return; }
    } while (find_module(v));
#ifdef HOOKS
    if (check_phase == 1) check_unsafe("jumps to an address without code");      /* a made-up situation; does not come back then */
#endif
    fatal("%s: call to untranslated address %08x (ra %08x, last poll %08x)", nslot ? slot[0].p->name : "?", a, R(31), cpu.pc);
}
void bad_op(u32 pc) { fatal("invalid instruction at %08x", pc); }
void hle_break(u32 pc, u32 code) { logf_("break %x at %08x", code, pc); }

#define SR cpu.cop0[12]
u32 cop0_read(int n) { return n == 13 ? (cpu.cop0[13] & ~0x400u) | (i_stat & i_mask ? 0x400 : 0) : n == 15 ? 2 : cpu.cop0[n]; }
void cop0_write(int n, u32 v) { cpu.cop0[n] = v; if (n == 12) hw_check_irq(); }
void cop0_rfe(void) { SR = (SR & ~15u) | (SR >> 2 & 15); hw_check_irq(); }
void hle_syscall(void) {
    if (R(4) == 1) { R(2) = (SR & 0x401) == 0x401; SR &= ~0x401u; }
    else if (R(4) == 2) { SR |= 0x401; hw_check_irq(); }
}

#ifdef CHECK_CALLS
void check_call(void (*fn)(void), const char *name) {
    u32 s[11]; memcpy(s, &R(16), 32); s[8] = R(28); s[9] = R(29); s[10] = R(30);
    fn();
    static const char *seen[512]; static int sr[512], n; int bad = -1;
    for (int i = 0; i < 8; i++) if (R(16 + i) != s[i]) bad = 16 + i;
    if (bad < 0 && R(28) != s[8]) bad = 28; if (R(29) != s[9]) bad = 29; if (R(30) != s[10]) bad = 30;
    if (bad < 0) return;
    for (int i = 0; i < n; i++) if (seen[i] == name && sr[i] == bad) return;
    if (n < 512) { sr[n] = bad; seen[n++] = name; }
    logf_("CHECK %s changed r%d (%x), called from %x", name, bad, R(bad), cpu.pc);
}
#endif
