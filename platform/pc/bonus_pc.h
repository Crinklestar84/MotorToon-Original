/* PC, bonus games: what the parts of their library tell each other. Names both libraries have, for functions that differ, begin with bonus_ here;
   tools/clean.py lets the games find them (LIB there). */
#ifndef BONUS_PC_H
#define BONUS_PC_H
#include "psx.h"
#include "pc.h"
#define M2CTX                                    /* without the games' variables */
#define disc_ask bonus_disc_ask
#define disc_start bonus_disc_start
#define disc_read bonus_disc_read
#define bank_open bonus_bank_open
#define bank_send bonus_bank_send
#include "bonus.h"
#undef disc_ask
#undef disc_start
#undef disc_read
#undef bank_open
#undef bank_send
s32 screen_size(int up); s32 screen_middle(int up); s32 view_distance_now(void);           /* up: 0 across, 1 up */
u32 light_on(const Vertex *normal, u32 colour);
s32 clock_set(u32 clock, s32 most, s32 how); s32 clock_start(u32 clock);
void model_strange(u32 kind);
void chip_draw(const u32 *list);
const s16 *display_use(const s16 *display);
void image_put(const s16 *place, const void *data);
#endif
