/* Guest machine state and everything the generated C uses. */
#ifndef CPU_H
#define CPU_H
#include <stdint.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;

typedef struct { u32 r[32], hi, lo, pc; } Regs;
typedef struct { u32 r[32], hi, lo, pc; s32 cyc; u32 cop0[32]; } Cpu;
extern Cpu cpu;
#ifdef NATIVE_MEM                    /* 32-bit check build: game memory sits at the PS1's own addresses */
#define ram (*(u8 (*)[0x200000])0x80000000u)
#define scratch (*(u8 (*)[0x400])0x1f800000u)
int mem_map(void);
#else
extern u8 ram[0x200000], scratch[0x400];
#endif
#define R(n) cpu.r[n]
#ifdef FAST                              /* a processor 16 times as fast: for comparing with the clean game, whose work takes no time (tools/check_clean.sh) */
#define CYC(n) (cpu.cyc -= ((n) + 15) >> 4)
#else
#define CYC(n) (cpu.cyc -= (n))
#endif
#ifdef FAST
#define POLL(a) do { if ((a) - 0x80082674u < 0x9cu) cpu.cyc -= 16;        /* Sony's wait for the next picture gives up after so many rounds: it keeps its speed */ \
    if (cpu.cyc < 0) { cpu.pc = (a); hw_poll(); } } while (0)
#else
#define POLL(a) do { if (cpu.cyc < 0) { cpu.pc = (a); hw_poll(); } } while (0)
#endif

typedef struct { u32 addr; void (*fn)(void); } FuncEntry;
typedef struct { const char *name; u32 pc0, base, end; const FuncEntry *funcs; int count; u32 code_lo, code_hi, hash; } Program;
extern const Program *const modules[];  /* every translated program and module, ends with 0 */
void cpu_code_changed(u32 addr, u32 bytes);  /* memory was filled from the disc */
void cpu_forget_programs(void);
void cpu_run(u32 pc);                /* runs a program; programs can replace each other */
void cpu_exec(u32 pc);               /* leaves the running program for good and starts another */

void call(u32 addr);                 /* call a guest address (or BIOS vector) */
#define jump(a) call(a)
void hw_poll(void);
#ifdef CHECK_CALLS                   /* debug build: report calls that do not preserve s0-s7, gp, sp, fp */
void check_call(void (*fn)(void), const char *name);
#define CALLF(f) check_call(f, #f)
#else
#define CALLF(f) f()
#endif
#ifdef HOOKS                         /* check build: functions that have a clean C version, see check.c */
void hook(int n); int branch_note(int id, int c);
#define HOOKED(f, n) void old_##f(void); void f(void) { hook(n); } void old_##f(void)
#define COND(id, c) branch_note(id, (c) != 0)
void check_waits(void);
extern int check_phase;              /* 0 normal, 1 old version running, 2 new version running */
u32 check_io(u32 a, u32 v, int size, int write); void check_unsafe(const char *why);
#else
#define HOOKED(f, n) void f(void)
#define COND(id, c) (c)
#define check_phase 0
#define check_waits()
#endif
void hle_syscall(void);
void hle_break(u32 pc, u32 code);
void bad_op(u32 pc);

u32 rd_slow(u32 a, int size);
void wr_slow(u32 a, u32 v, int size);
#ifdef NATIVE_MEM                    /* clean C may pass the old code a pointer to a local variable: the PC's own stack is no game memory */
extern u32 pc_stack;                 /* its top; the check build has a 32 MB stack, so its top is above 0x00800000 */
#define ON_PC_STACK(a) (pc_stack - (a) < 0x1000000u)
#ifdef CLEAN                         /* no old code: every other address is the PC's own */
#define IS_RAM(a) ((a) >> 30 == 2 && ((a) & 0x1fffffffu) < 0x800000u)
#else
#define IS_RAM(a) (((a) & 0x1fffffffu) < 0x800000u && ((a) >> 31 || (a) < 0x200000u))
#endif
#else
#define IS_RAM(a) (((a) & 0x1fffffffu) < 0x800000u)
#endif
#ifdef CHECK_SILENT                        /* what the old version writes without a change (tools/check_silent.sh); see src/check.c */
extern int silent_on; void silent_read(u32 a, int size); void silent_write(u32 a, u32 v, int size);
#define SEEN_READ(a, size) do { if (silent_on) silent_read((a) & 0x1fffff, size); } while (0)
#define SEEN_WRITE(a, v, size) do { if (silent_on) silent_write((a) & 0x1fffff, v, size); } while (0)
#else
#define SEEN_READ(a, size) (void)0
#define SEEN_WRITE(a, v, size) (void)0
#endif
static inline u32 rd32(u32 a) { if (IS_RAM(a)) { u32 v; SEEN_READ(a & ~3u, 4); memcpy(&v, ram + (a & 0x1ffffc), 4); return v; } return rd_slow(a, 4); }
static inline u32 rd16(u32 a) { if (IS_RAM(a)) { u16 v; SEEN_READ(a & ~1u, 2); memcpy(&v, ram + (a & 0x1ffffe), 2); return v; } return rd_slow(a, 2) & 0xffff; }
static inline u32 rd8(u32 a) { if (IS_RAM(a)) SEEN_READ(a, 1); return IS_RAM(a) ? ram[a & 0x1fffff] : rd_slow(a, 1) & 0xff; }
static inline void wr32(u32 a, u32 v) { if (IS_RAM(a)) { SEEN_WRITE(a & ~3u, v, 4); memcpy(ram + (a & 0x1ffffc), &v, 4); } else wr_slow(a, v, 4); }
static inline void wr16(u32 a, u16 v) { if (IS_RAM(a)) { SEEN_WRITE(a & ~1u, v, 2); memcpy(ram + (a & 0x1ffffe), &v, 2); } else wr_slow(a, v, 2); }
static inline void wr8(u32 a, u8 v) { if (IS_RAM(a)) { SEEN_WRITE(a, v, 1); ram[a & 0x1fffff] = v; } else wr_slow(a, v, 1); }

static inline u32 mem_lwl(u32 a, u32 t) { u32 s = (a & 3) * 8, m = rd32(a & ~3u); return (u32)((u64)t & (0x00ffffffu >> s)) | m << (24 - s); }
static inline u32 mem_lwr(u32 a, u32 t) { u32 s = (a & 3) * 8, m = rd32(a & ~3u); return (s ? t & (0xffffff00u << (24 - s)) : 0) | m >> s; }
static inline void mem_swl(u32 a, u32 t) { u32 s = (a & 3) * 8, m = rd32(a & ~3u); wr32(a & ~3u, (s == 24 ? 0 : m & (0xffffff00u << s)) | t >> (24 - s)); }
static inline void mem_swr(u32 a, u32 t) { u32 s = (a & 3) * 8, m = rd32(a & ~3u); wr32(a & ~3u, (s ? m & (0x00ffffffu >> (24 - s)) : 0) | t << s); }

static inline void do_mult(u32 a, u32 b) { s64 v = (s64)(s32)a * (s32)b; cpu.lo = (u32)v; cpu.hi = (u32)((u64)v >> 32); }
static inline void do_multu(u32 a, u32 b) { u64 v = (u64)a * b; cpu.lo = (u32)v; cpu.hi = (u32)(v >> 32); }
static inline void do_div(u32 a, u32 b) {
    if (!b) { cpu.hi = a; cpu.lo = (s32)a >= 0 ? 0xffffffffu : 1; }
    else if (a == 0x80000000u && b == 0xffffffffu) { cpu.lo = a; cpu.hi = 0; }
    else { cpu.lo = (u32)((s32)a / (s32)b); cpu.hi = (u32)((s32)a % (s32)b); } }
static inline void do_divu(u32 a, u32 b) { if (!b) { cpu.hi = a; cpu.lo = 0xffffffffu; } else { cpu.lo = a / b; cpu.hi = a % b; } }

u32 cop0_read(int n); void cop0_write(int n, u32 v); void cop0_rfe(void);
u32 gte_read(int n); u32 gte_readc(int n); void gte_write(int n, u32 v); void gte_writec(int n, u32 v); void gte_cmd(u32 op);
#endif
