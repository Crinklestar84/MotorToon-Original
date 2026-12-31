/* Tank Combat: lines, bars, pictures and small words. `slot` is a place in the list of what is drawn. */
#include "tank.h"
void line_draw(s16 x0, s32 y0, s16 x1, s32 y1) {
    u32 *p = packet_room(4);
    p[0] = 0x03000000; p[1] = 0x40808080; p[2] = XY(x0, y0); p[3] = XY(x1, y1);
    packet_add(order_slots + 1, p);
}
/* a rectangle of one colour, around a middle; x is given in half dots */
void bar_draw(u32 colour, s16 x, s16 y, s16 w, s16 h) {
    u32 *p = packet_room(6); s32 left = (x * 2 - w / 2) & 0xffff, right = (x * 2 + w / 2) & 0xffff, top = y - h / 2, bottom = y + h / 2;
    p[0] = 0x05000000; p[1] = colour | 0x28000000;
    p[2] = XY(left, top); p[3] = XY(right, top); p[4] = XY(left, bottom); p[5] = XY(right, bottom);
    packet_add(order_slots + 2, p);
}
/* a picture in the world, always seen from the front */
void sprite_near(const s16 at[2], const Picture *of, s16 depth, s16 size, s16 colours) {
    s32 half = size * (0x140000 / depth) / 4096;
    quad_draw(&order_slots[depth >> 3], of, at[0] - half, at[1] - half, at[0] + half, at[1] + half, colours << 6, 0x2c808080);
}
/* the same in its own size, standing on the point */
void sprite_standing(const s16 at[2], const Picture *of, s16 depth, s16 size, s16 colours) {
    s32 one = 0x140000 / depth, half = of->w * one / 8192, high = of->h * one / 8192 * 2;
    (void)size;
    quad_draw(&order_slots[depth >> 3], of, at[0] - half, at[1] - high, at[0] + half, at[1], colours << 6, 0x2c808080);
}
/* a picture on the screen; half: half its size there, 0 for its own size */
void sprite_flat(const s16 at[2], const Picture *of, s16 half, u32 *slot) {
    s16 x = half ? half : (s16)(of->w / 2), y = half ? half : (s16)(of->h / 2);
    quad_draw(slot, of, at[0] - x, at[1] - y, at[0] + x, at[1] + y, 0, 0x2c808080);
}
/* lying on its side */
void sprite_lying(const s16 at[2], const Picture *of, u32 *slot) {
    s32 x = of->h / 2, y = of->w / 2; u32 *p = packet_room(10), u = (u32)(s32)of->u, v = (u32)(s32)of->v, w = (u32)(s32)of->w, h = (u32)(s32)of->h;
    p[0] = 0x09000000; p[1] = 0x2c808080;
    p[2] = XY(at[0] - x, at[1] - y); p[3] = ((u32)of->colours << 16) + (u + w + (v << 8) - 1);
    p[4] = XY(at[0] + x, at[1] - y); p[5] = ((u32)of->page << 16) + (u + w + ((v + h) << 8) - 0x101);
    p[6] = XY(at[0] - x, at[1] + y); p[7] = u + (v << 8);
    p[8] = XY(at[0] + x, at[1] + y); p[9] = u + ((v + h - 1) << 8);
    packet_add(slot, p);
}
/* the quickest way: no stretching */
void sprite_plain(const s16 at[2], const Picture *of, u32 *slot) {
    u32 *p = packet_room(5);
    p[0] = 0x04000000; p[1] = 0x64808080;
    p[2] = (u32)(u16)(at[0] - of->w / 2) | (u32)(at[1] - of->h / 2) << 16;
    p[3] = (u32)(u8)of->u | (u32)(u8)of->v << 8 | (u32)(u16)of->colours << 16;
    p[4] = (u32)(u16)of->w | (u32)of->h << 16;
    packet_add(slot, p);
}
/* a word in small flat letters, each w by h dots */
void small_text_draw(const char *text, s16 x, s16 y, s16 w, s16 h) {
    for (u8 c; (c = (u8)*text++) != 0; x += w) {
        u32 u, v;
        if (c >= '0' && c <= '9') { u = (u32)(c - '0') * 8; v = 8; }
        else if (c >= 'A' && c <= 'O') { u = (u32)(c - '@') * 8; v = 16; }
        else if (c >= 'a' && c <= 'o') { u = (u32)(c - 'a') * 8; v = 16; }
        else if (c >= 'P' && c <= 'Z') { u = (u32)(c - 'P') * 8; v = 24; }
        else if (c >= 'p' && c <= 'z') { u = (u32)(c - 'p') * 8; v = 24; }
        else continue;
        u32 *p = packet_room(10); u16 *half = (u16 *)p; u32 right = (u16)(x + w), low = (u32)(y + h) << 16, top = (u32)y << 16;
        p[0] = 0x09000000; p[1] = 0x2c7f7f7f;
        p[2] = (u16)x | top; p[3] = 0x7fe00000 | u | v << 8;
        p[4] = right | top; p[5] = 0x001f0000 | (u + 7) | v << 8;
        p[6] = (u16)x | low; half[14] = (u16)(u | (v + 7) << 8);
        p[8] = right | low; half[18] = (u16)((u + 7) | (v + 7) << 8);
        packet_add(order_slots + 2, p);
    }
}
