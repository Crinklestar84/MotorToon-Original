/* Calls a function whose address comes from the game's own data. While old code is left, that may still be a PS1 address. */
#ifndef CALLBACK_H
#define CALLBACK_H
#include "types.h"
void call_back(void (*f)(s32), s32 value);
s32 call_back_value(s32 (*f)(s32), s32 value);                 /* the same, with an answer */
void call_hook(void (*f)(void));
s32 call_step(s32 (*f)(void *, u32, u32), void *state, u32 first, u32 second);
void call_draw(void (*f)(void *), void *state);
s32 call_test(s32 (*f)(const void *), const void *thing);
void call_two(void (*f)(s32, s32), s32 a, s32 b);
struct Voice;
s32 call_voice(s32 (*f)(struct Voice *), struct Voice *v);
void call_voice_told(void (*f)(struct Voice *, s32), struct Voice *v, s32 what);
/* What to write into the game's data for a function that is called from there later. The check build keeps the original address, so that old and new data are the same */
void *to_keep(void (*f)(void), u32 original);
#define KEEP(f, original) to_keep((void (*)(void))(f), original)
#endif
