/* Check build: addresses from 0x80000000 on are old functions. */
#include "cpu.h"
#include "callback.h"
void call_back(void (*f)(s32), s32 value) {
    u32 at = (u32)f, sp = R(29), ra = R(31);
    if (at < 0x80000000u) { f(value); return; }
    R(29) -= 40; R(4) = (u32)value; call(at); R(29) = sp; R(31) = ra;
}
s32 call_back_value(s32 (*f)(s32), s32 value) {
    u32 at = (u32)f, sp = R(29), ra = R(31);
    if (at < 0x80000000u) return f(value);
    R(29) -= 40; R(4) = (u32)value; call(at); R(29) = sp; R(31) = ra;
    return (s32)R(2);
}
void call_hook(void (*f)(void)) {
    u32 at = (u32)f, sp = R(29), ra = R(31);
    if (at < 0x80000000u) { f(); return; }
    R(29) -= 24; call(at); R(29) = sp; R(31) = ra;
}
s32 call_step(s32 (*f)(void *, u32, u32), void *state, u32 first, u32 second) {
    u32 at = (u32)f, sp = R(29), ra = R(31);
    if (at < 0x80000000u) return f(state, first, second);
    R(29) -= 40; R(4) = (u32)state; R(5) = first; R(6) = second; call(at); R(29) = sp; R(31) = ra;
    return (s32)R(2);
}
static void (*kept_at(u32 at))(void *);
void call_draw(void (*f)(void *), void *state) {
    u32 at = (u32)f, sp = R(29), ra = R(31); void (*clean)(void *) = kept_at(at);
    if (clean) { clean(state); return; }
    if (at < 0x80000000u) { f(state); return; }
    R(29) -= 40; R(4) = (u32)state; call(at); R(29) = sp; R(31) = ra;
}
s32 call_test(s32 (*f)(const void *), const void *thing) {
    u32 at = (u32)f, sp = R(29), ra = R(31);
    if (at < 0x80000000u) return f(thing);
    R(29) -= 40; R(4) = (u32)thing; call(at); R(29) = sp; R(31) = ra;
    return (s32)R(2);
}
void call_two(void (*f)(s32, s32), s32 a, s32 b) {
    u32 at = (u32)f, sp = R(29), ra = R(31);
    if (at < 0x80000000u) { f(a, b); return; }
    R(29) -= 40; R(4) = (u32)a; R(5) = (u32)b; call(at); R(29) = sp; R(31) = ra;
}
s32 call_voice(s32 (*f)(struct Voice *), struct Voice *v) {
    u32 at = (u32)f, sp = R(29), ra = R(31);
    if (at < 0x80000000u) return f(v);
    R(29) -= 40; R(4) = (u32)v; call(at); R(29) = sp; R(31) = ra;
    return (s32)R(2);
}
void call_voice_told(void (*f)(struct Voice *, s32), struct Voice *v, s32 what) {
    u32 at = (u32)f, sp = R(29), ra = R(31);
    if (at < 0x80000000u) { f(v, what); return; }
    R(29) -= 40; R(4) = (u32)v; R(5) = (u32)what; call(at); R(29) = sp; R(31) = ra;
}
/* A track's own functions that only it calls (its movers) are called straight away; the others go through the checker */
static void (*kept[0x4000 / 4])(void);
void *to_keep(void (*f)(void), u32 original) {
    if (original >= 0x801f2000u && original < 0x801f6000u) kept[(original - 0x801f2000u) / 4] = f;
    return (void *)original;
}
static void (*kept_at(u32 at))(void *) { return at >= 0x801f2000u && at < 0x801f6000u ? (void (*)(void *))kept[(at - 0x801f2000u) / 4] : 0; }
