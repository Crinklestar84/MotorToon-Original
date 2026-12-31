/* The clean game on a PC: what its parts tell each other. Its memory lies where the PS1 has it (the discs' data is full of
   addresses), its chips are those of src/, and time is theirs: it goes by only while the game waits. */
#ifndef PC_H
#define PC_H
#include "cpu.h"
void pass(s32 cycles);                   /* time goes by, and interrupts get their turn */
void wait_next(void);                    /* until something happens */
int interrupted(void);                   /* a function called by an interrupt is running */
u32 system_call(u32 table, u32 what, u32 a, u32 b, u32 c, u32 d);                 /* cards, controllers and events: src/bios.c */
void call_place(const void *f, u32 a, u32 b);                                     /* f: a function, or where the original has it */
void *function_at(const void *f);
void transfer_call(int channel, void (*f)(void));                                 /* who is told when the transfer is done */
void transfer_quiet(int channel, int quiet);                                      /* the next ones end without telling anybody */
int transfer_runs(int channel);
void transfer_start(int channel, const void *at, u32 size, u32 how);              /* size and how: as the PS1 wants them */

/* the programs on the disc: each has its functions, and tables that say where the original has them */
typedef struct { u32 at; void (*f)(void); } Origin;
typedef struct { const char *file; void (*run)(void); const Origin *places; int count; s32 *disc_waits; } Game;      /* disc_waits: the movie player's sign that a sector waits */
extern const Game games[], *game_now;    /* ends with an empty one; the lists are made by tools/clean.py */
void game_go(const char *file);          /* leaves this program for another */

/* the parts forget everything when a program starts */
s32 frame_wait(s32 how);
void system_reset(void); void disc_reset(void); void movie_reset(void); void sound_reset(void);
void disc_interrupt(void);
s32 disc_sector_answer(u8 *answer);      /* what the drive says about its last sector */
void functions_forget(void);
#endif
