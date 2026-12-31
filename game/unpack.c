/* Packed data: "RUN0" files, runs of equal or different values, all numbers written as in recordings (record.c). */
#include "game.h"
typedef struct { const u8 *at; u32 byte; s32 left; } Bits;
static u32 bit(Bits *b) { if (!b->left) { b->byte = *b->at++; b->left = 8; } return b->byte >> --b->left & 1; }
static u32 number(Bits *b) {
    s32 size = 1; u32 n = 0;
    while (bit(b)) size++;
    while (size--) n = n * 2 + bit(b) + 1;
    return n;
}
static u32 value(Bits *b, u32 width) { u32 v = 0; while (width--) v = v * 2 + bit(b); return v; }
typedef struct { u8 *at; u32 byte; s32 used, written; } BitsOut;
static void value_out(BitsOut *o, u32 v, u32 width) {
    while (width--) {
        o->byte = o->byte << 1 | (v >> width & 1);
        if (++o->used == 8) { *o->at++ = (u8)o->byte; o->byte = 0; o->used = 0; o->written++; }
    }
}
void run_unpack(u8 *to, const u8 *from) {
    Bits b = { 0, 0, 0 }; BitsOut o = { 0, 0, 0, 0 }; u32 size, width, left;
    if (from[0] != 'R' || from[1] != 'U' || from[2] != 'N' || from[3] != '0') return;
    b.at = from + 4; o.at = to;
    size = number(&b) - 1; width = number(&b);                        /* bytes; bits in a value */
    left = (size * 8 + width - 1) / width;
    while (left) {
        if (bit(&b)) { u32 times = number(&b) + 1, v = value(&b, width); left -= times; while (times--) value_out(&o, v, width); }
        else { u32 n = number(&b); left -= n; while (n--) value_out(&o, value(&b, width), width); }
    }
    while (o.used || o.written & 3) value_out(&o, 0, 1);              /* whole words */
}
/* The usual 16-bit check (CCITT): 0 when the data ends with its own check */
u32 crc16(const u8 *p, s32 size) {
    u32 v = 0xffff;
    while (size--) { v ^= (u32)*p++ << 8; for (int i = 0; i < 8; i++) v = v & 0x8000 ? v << 1 ^ 0x1021 : v << 1; }
    return v & 0xffff;
}
