/* PC: functions whose addresses are in the game's data. The data has the PS1's addresses: they are looked up in the program's list. */
#include "pc.h"
#include "callback.h"
#include <stdio.h>
void host_fatal(const char *text);
/* those that clean C itself wrote into the data (KEEP): right for a track's own functions too, which all lie at the same places */
enum { KEPT = 1024 };
static struct { u32 at; void (*f)(void); } kept[KEPT];
static u32 slot(u32 at) { u32 i = (at >> 2) * 2654435761u >> 22; while (kept[i].at && kept[i].at != at) i = (i + 1) & (KEPT - 1); return i; }
void *to_keep(void (*f)(void), u32 original) { u32 i = slot(original); kept[i].at = original; kept[i].f = f; return (void *)original; }
void functions_forget(void) { memset(kept, 0, sizeof kept); }
void *function_at(const void *f) {
    u32 at = (u32)f, lo = 0, hi, i;
    if (at >> 30 != 2) return (void *)f;
    i = slot(at); if (kept[i].at) return (void *)kept[i].f;
    for (hi = game_now ? (u32)game_now->count : 0; lo < hi; ) { u32 m = (lo + hi) / 2; if (game_now->places[m].at == at) return (void *)game_now->places[m].f; if (game_now->places[m].at < at) lo = m + 1; else hi = m; }
    { char text[80]; snprintf(text, sizeof text, "no function at %08x", (unsigned)at); host_fatal(text); __builtin_trap(); }
}
#define AT(f) ((__typeof__(f))function_at((const void *)(f)))
void call(u32 at) { ((void (*)(void))function_at((void *)at))(); }                /* from src/bios.c: events */
void call_place(const void *f, u32 a, u32 b) { ((void (*)(u32, u32))function_at(f))(a, b); }
void call_back(void (*f)(s32), s32 value) { AT(f)(value); }
s32 call_back_value(s32 (*f)(s32), s32 value) { return AT(f)(value); }
void call_hook(void (*f)(void)) { AT(f)(); }
s32 call_step(s32 (*f)(void *, u32, u32), void *state, u32 first, u32 second) { return AT(f)(state, first, second); }
void call_draw(void (*f)(void *), void *state) { AT(f)(state); }
s32 call_test(s32 (*f)(const void *), const void *thing) { return AT(f)(thing); }
void call_two(void (*f)(s32, s32), s32 a, s32 b) { AT(f)(a, b); }
s32 call_voice(s32 (*f)(struct Voice *), struct Voice *v) { return AT(f)(v); }
void call_voice_told(void (*f)(struct Voice *, s32), struct Voice *v, s32 what) { AT(f)(v, what); }
