/* Bonus games: single pieces of the picture. `slot` is a place in the list of what is drawn: later places lie further behind. */
#include "bonus_game.h"
#include <stddef.h>
void packets_begin(u8 *room) { packet_next = (u32 *)(void *)(room + 1024); }
u32 *packet_room(s32 words) { u32 *p = packet_next; packet_next += words; return p; }
void packet_add(u32 *slot, u32 *packet) {
    *packet = (*packet & 0xff000000) | (*slot & 0xffffff);
    *slot = (*slot & 0xff000000) | ((u32)(size_t)packet & 0xffffff);
}
/* A part of a picture page between two corners. As in the original a negative x also moves that corner up by one line. */
void quad_draw(u32 *slot, const Picture *of, s32 left, s32 top, s32 right, s32 bottom, s32 colours, u32 tint) {
    u32 *p = packet_room(10); u32 u = (u32)(s32)of->u, v = (u32)(s32)of->v, w = (u32)(s32)of->w, h = (u32)(s32)of->h;
    p[0] = 0x09000000; p[1] = tint;
    p[2] = XY(left, top); p[3] = ((u32)(of->colours + colours) << 16) + (u + (v << 8));
    p[4] = XY(right, top); p[5] = ((u32)of->page << 16) + (u + w + (v << 8) - 1);
    p[6] = XY(left, bottom); p[7] = u + ((v + h - 1) << 8);
    p[8] = XY(right, bottom); p[9] = u + w + ((v + h) << 8) - 0x101;
    packet_add(slot, p);
}
/* a model at the current view, into the list of this picture */
void model_add(Thing *t) { model_draw(t, &orders[side], MODEL_SHIFT, fast_memory); }
