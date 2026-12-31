/* Drawing. While the old code is still there, this fills in the PS1's drawing packets so that both can be compared. */
#include "game.h"
#define LOW24(p) ((u32)(uintptr_t)(p) & 0xffffff)

/* Puts a packet at the front of a depth slot's chain */
void ot_link(u32 *slot, u32 *packet) {
    u32 next = *slot;
    *slot = LOW24(packet) | (next & 0xff000000);
    *packet = (next & 0xffffff) | (*packet & 0xff000000);
}

u32 *packet_alloc(s32 words) {
    u32 *p = packet_next;
    packet_next = p + words;
    return p;
}

/* Draws a picture of any size; it is cut where it crosses the 256-pixel edge of a texture page */
void draw_picture(s32 x, s32 y, const Picture *pic, u32 colour) {
    u32 *p = packet_next, first = *draw_slot, chain = first & 0xffffff, area = draw_area->mode;
    u32 command = 0x64000000 | (colour & 0x3ffffff), mode = (area & ~0x19fu) | pic->page;
    s32 depth = pic->page >> 7 & 3, u0 = (pic->u & 63) << (2 - depth);
    s32 v = pic->v & 255, row = pic->v >> 8, h = pic->h;

    p[0] = 0x01000000 | chain; p[1] = area;                 /* drawn last: puts the drawing mode back */
    chain = LOW24(p); p += 2;
    do {
        s32 part_h = v + h > 256 ? 256 - v : h, u = u0, w = pic->w, page = pic->u >> 6, px = x;
        do {
            s32 part_w = u + w > 256 ? 256 - u : w;
            p[0] = 0x05000000 | chain;
            p[1] = mode | (u32)row << 4 | (u32)page;
            p[2] = command;
            p[3] = (u32)y << 16 | (px & 0xffff);
            p[4] = (u32)pic->palette << 16 | (u32)v << 8 | (u32)u;
            p[5] = (u32)part_h << 16 | (u32)part_w;
            chain = LOW24(p); p += 6;
            w -= part_w; px += part_w; page += 1 << depth; u = 0;
        } while (w);
        h -= part_h; y += part_h; row++; v = 0;
    } while (h);
    *draw_slot = (first & 0xff000000) | chain;
    packet_next = p;
}

void set_shade(u32 colour) { shade = ((colour >> 1 & 0x7f7f7f) + 0x010101) | 0x64000000; }

void extent_clear(Extent *e) {
    e->max = -32768; e->min = 32767;
    for (int i = 0; i < 32; i++) { e->left[i] = 127; e->right[i] = -128; }
}

/* Where the edge a-b crosses zero: adds the point to the list of crossings */
void edge_cross(s32 ya, s32 yb, s32 xa, s32 xb, s32 ca, s32 cb) {
    if (ya != 0) {
        s32 last = ya;
        if (yb == 0 || (ya ^ yb) >= 0) return;
        for (;;) {
            s32 y = (ya + yb) >> 1, x = (xa + xb) >> 1, c = (ca + cb) >> 1;
            if (y == 0 || y == last) { xa = x; ca = c; break; }
            last = y;
            if ((ya ^ y) > 0) { ya = y; xa = x; ca = c; } else { yb = y; xb = x; cb = c; }
        }
    }
    crossing_x[crossings] = xa; crossing_c[crossings] = ca; crossings++;
}

/* ---- packets and the picture ---- */
/* an empty list: each place leads to the one before it, the first to the end. The PS1 has a chip that fills it in */
void order_clear(u32 *slots, s32 n) {
    slots[0] = (u32)(size_t)list_end & 0xffffff;
    for (s32 i = 1; i < n; i++) slots[i] = (u32)(size_t)&slots[i - 1] & 0xffffff;
}
u32 *slot_now(void) { return draw_slot; }
void packet_put(s32 depth, u32 *packet) { if (depth <= far_limit) ot_link(depth_slots + ((u32)depth >> depth_shift), packet); }
void packet_put_here(u32 *packet) { ot_link(draw_slot, packet); }
void packet_put_last(u32 *packet) { ot_link(depth_last, packet); }
void packet_put_first(u32 *packet) { ot_link(depth_slots, packet); }
/* Puts a whole chain of packets at the front of a slot */
void chain_put(u32 *slot, const u32 *first, u32 *last) {
    u32 next = *slot;
    *slot = (next & 0xff000000) | LOW24(first);
    *last = (*last & 0xff000000) | (next & 0xffffff);
}
void display_set(const s16 *at) { display_at = at; }

/* Fills the whole picture; done before anything else is drawn */
void area_clear(u32 colour) {
    const DrawArea *a = draw_area;
    s32 x = display_at[0] + a->x, y = display_at[1] + a->y; u32 *p = packet_alloc(4);
    p[0] = 0x03000000; p[1] = (colour & 0xffffff) | 0x02000000;
    p[2] = (u32)y << 16 | (u32)x; p[3] = (u32)a->h << 16 | (u32)(s32)a->w;
    ot_link(a->start + 8, p);
}
void area_clear_rgb(s32 r, s32 g, s32 b) { area_clear((u32)(b << 16 | g << 8 | r)); }

/* Twice the area of a triangle on the screen; its sign says which way round it goes. Points: y in the upper half. */
static s32 side(u32 a, u32 b, u32 c) {
#define X(p) ((s32)(s16)(p))
#define Y(p) ((s32)(p) >> 16)
    return X(a) * Y(b) + X(b) * Y(c) + X(c) * Y(a) - X(a) * Y(c) - X(b) * Y(a) - X(c) * Y(b);
}
s32 point_in_quad(u32 at, u32 a, u32 b, u32 c, u32 d) { return side(at, a, b) >= 0 && side(at, b, c) >= 0 && side(at, c, d) >= 0 && side(at, d, a) >= 0; }

/* Where a picture file (TIM) goes in video memory */
void picture_place(const u32 *file, Picture *to) {
    const u16 *block = (const u16 *)(file + 2); u32 kind = file[1] & 3;
    if (file[0] != 0x10) return;
    to->palette = 0;
    if (file[1] & 8) { to->palette = (u16)(block[3] << 6 | (s16)block[2] >> 4); block = (const u16 *)((const u8 *)block + file[2]); }
    to->page = (u16)(kind << 7);
    to->u = (s16)block[2]; to->v = (s16)block[3]; to->w = (s16)(block[4] << (2 - kind)); to->h = (s16)block[5];
}

void list_append(Linked *list, Linked *item) {
    while (list->next) list = list->next;
    list->next = item; item->before = list; item->next = 0;
}

/* ---- a new picture ---- */
void packets_start(u32 *room) { packet_next = room; }
static u32 link_to(const u32 *next) { return ((u32)next & 0xffffff) | 0x01000000; }
/* The packets that begin each area's list, one list after the other */
void area_order_start(DrawArea *a) {
    for (; a; a = a->next) {
        u32 *p;
        a->start = p = packet_alloc(10);
        if (a->own_slots) { a->slots = packet_alloc(a->slot_count); order_clear(a->slots, a->slot_count); }
        a->end = packet_alloc(1);
        for (int i = 0; i < 8; i += 2) p[i] = link_to(p + i + 2);
        p[8] = link_to(a->slots + a->slot_count - 1);
        a->slots[0] = (a->slots[0] & 0xff000000) | ((u32)a->end & 0xffffff);
        if (a->before) *a->before->end = (u32)p & 0xffffff;
        if (!a->next) *a->end = 0xffffff;
        p[1] = a->mode; p[3] = a->window;
        area_place(a, display_at, &a->x);
    }
}
