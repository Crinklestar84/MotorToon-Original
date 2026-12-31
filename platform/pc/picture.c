/* PC: the picture chip (src/gpu.c does the drawing) and the starting values of the 3D arithmetic. */
#include "psx.h"
#include "pc.h"
enum { MANY = 0x40000, SCREEN_START = 0x260, DOTS = 10 };
static u64 busy_until;                   /* the real chip needs its time: the game counts on it when it waits */
static void works(u32 words) { u64 now = hw_now(); busy_until = (busy_until > now ? busy_until : now) + words * 4 + 200; }

/* a list of packets: each begins with where the next one is (24 bits) and how many words follow */
void chip_draw(const u32 *list) {
    u32 words = 0;
    for (u32 n = 0; n < MANY; n++) {
        u32 head = list[0], count = head >> 24;
        for (u32 i = 1; i <= count; i++) gpu_gp0(list[i]);
        words += count + 1;
        if (head & 0x800000) break;
        list = (const u32 *)(0x80000000u | (head & 0x1ffffc));
    }
    works(words);
}
s32 chip_wait(s32 how) {
    if (how) return busy_until > hw_now();
    while (busy_until > hw_now()) pass(200);
    return 0;
}
/* place: x, y, w, h in the chip's memory */
void image_put(const s16 *place, const void *data) {
    u32 words = ((u32)place[2] * (u32)place[3] + 1) / 2, w; const u8 *from = data;
    if (place[2] <= 0 || place[3] <= 0) return;
    gpu_gp0(0xa0000000); gpu_gp0((u16)place[0] | (u32)(u16)place[1] << 16); gpu_gp0((u16)place[2] | (u32)(u16)place[3] << 16);
    for (u32 i = 0; i < words; i++) { memcpy(&w, from + i * 4, 4); gpu_gp0(w); }
    works(words);
}
static s32 within(s32 v, s32 least, s32 most) { return v < least ? least : v > most ? most : v; }
/* display: x, y, w, h in the chip's memory; x, y, w, h on the screen; then two bytes: interlaced, 24 bits a dot */
const s16 *display_use(const s16 *display) {
    const u8 *how = (const u8 *)&display[8]; s32 w = display[2], left, right, top, bottom; u32 mode = 0x08000000;
    left = SCREEN_START + display[4] * DOTS; right = left + (display[6] ? display[6] * DOTS : 256 * DOTS); top = display[5] + 16; bottom = top + (display[7] ? display[7] : 240);
    left = within(left, 500, 3290); right = within(right, left + 80, right > 3290 ? 3290 : right); top = within(top, 0, 254); bottom = bottom < top + 1 ? top + 1 : bottom > 256 ? 256 : bottom;
    mode |= w <= 280 ? 0 : w <= 352 ? 1 : w <= 400 ? 0x40 : w <= 560 ? 2 : 3;
    if (how[0]) mode |= 0x20;
    if (how[1]) mode |= 0x10;
    if (display[3] > 256) mode |= 0x24;
    gpu_gp1(0x05000000 | (u32)(display[1] & 0x3ff) << 10 | (u32)(display[0] & 0x3ff));
    gpu_gp1(0x06000000 | (u32)right << 12 | (u32)left); gpu_gp1(0x07000000 | (u32)bottom << 10 | (u32)top); gpu_gp1(mode);
    ((u8 *)display)[18] = 0;                                                  /* not a European television */
    return display;
}
void display_mask(s32 shown) { gpu_gp1(0x03000000 | (shown ? 0 : 1)); }
s32 chip_reset(s32 how) {
    if (how & 7) { gpu_gp1(0x01000000); busy_until = 0; return 0; }
    gpu_gp1(0); busy_until = 0;
    return 0;
}
void geometry_start(void) {
    gte_writec(29, 0x155); gte_writec(30, 0x100); gte_writec(26, 1000);
    gte_writec(27, (u32)-0x1062); gte_writec(28, 0x1400000); gte_writec(24, 0); gte_writec(25, 0);
}
