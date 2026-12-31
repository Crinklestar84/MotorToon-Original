/* PC: movies. The packed pictures come from the disc in sectors (a ring of them), become codes here, and dots in src/mdec.c. */
#include "psx.h"
#include "pc.h"
#include <math.h>
enum { INTO = 0, OUT_OF = 1, SECTOR_IN = 3, ORDERS = 0x1f801820, STATE = 0x1f801824, BLOCK = 32 };

/* ---- the picture chip ---- */
/* how coarse each of the 64 waves of a block is, in the order the codes come */
static const u8 coarse[64] = {
    2, 16, 16, 19, 16, 19, 22, 22, 22, 22, 22, 22, 26, 24, 26, 27, 27, 27, 26, 26, 26, 26, 27, 27, 27, 29, 29, 29, 34, 34, 34, 29,
    29, 29, 27, 27, 29, 29, 32, 32, 34, 34, 37, 38, 37, 35, 35, 34, 35, 38, 38, 40, 40, 40, 48, 48, 46, 46, 56, 56, 58, 69, 69, 83 };
static void words_send(const void *data, u32 count) { const u8 *p = data; for (u32 i = 0; i < count; i++) { u32 w; memcpy(&w, p + i * 4, 4); wr32(ORDERS, w); } }
void picture_chip_reset(s32 how) {
    s16 waves[64];
    wr32(STATE, 0x80000000u); wr32(STATE, 0x60000000u);
    if (how) return;
    for (int u = 0; u < 8; u++) for (int x = 0; x < 8; x++) waves[u * 8 + x] = (s16)floor(32768 * cos((u ? (2 * x + 1) * u : 4) * 3.14159265358979323846 / 16));
    wr32(ORDERS, 0x40000001); words_send(coarse, 16); words_send(coarse, 16);
    wr32(ORDERS, 0x60000000); words_send(waves, 32);
}
/* fine: 24 bits a dot in place of 16 */
void codes_send(const u32 *codes, s32 fine) {
    u32 order = codes[0] & ~0x0a000000u, words = codes[0] & 0xffff;
    if (!(fine & 1)) order |= 0x08000000;
    if (fine & 2) order |= 0x02000000;
    ((u32 *)codes)[0] = order;
    while (transfer_runs(INTO)) pass(100);
    wr32(ORDERS, order);
    transfer_start(INTO, codes + 1, words / BLOCK << 16 | BLOCK, 0x01000201);
}
void strip_ask(void *to, u32 words) { while (transfer_runs(OUT_OF)) pass(100); transfer_start(OUT_OF, to, words / BLOCK << 16 | BLOCK, 0x01000200); }
s32 strip_wait(s32 how) {
    if (how) return transfer_runs(OUT_OF);
    while (transfer_runs(OUT_OF)) pass(100);
    return 0;
}
static void *when_strip; static void strip_out(void) { if (when_strip) call_place(when_strip, 0, 0); }
void *strip_call(void *f) { void *before = when_strip; when_strip = f; transfer_call(OUT_OF, f ? strip_out : 0); return before; }

/* ---- from packed data to codes: as in MPEG-1, short words for what is frequent ---- */
/* length and value of the word (its last bit, the sign, comes after it); how many zeros, then the number */
static const struct { u8 length, word, zeros, value; } codes_list[] = {
    {2,3,0,1}, {3,3,1,1}, {4,5,2,1}, {4,4,0,2}, {5,7,3,1}, {5,6,4,1}, {5,5,0,3}, {6,7,5,1}, {6,6,1,2}, {6,5,6,1}, {6,4,7,1}, {7,7,8,1}, {7,6,0,4}, {7,5,9,1},
    {7,4,2,2}, {8,39,10,1}, {8,38,0,5}, {8,37,1,3}, {8,36,3,2}, {8,35,11,1}, {8,34,12,1}, {8,33,0,6}, {8,32,13,1}, {10,15,4,2}, {10,14,14,1}, {10,13,15,1},
    {10,12,1,4}, {10,11,2,3}, {10,10,0,7}, {10,9,5,2}, {10,8,16,1}, {12,31,17,1}, {12,30,6,2}, {12,29,0,8}, {12,28,3,3}, {12,27,1,5}, {12,26,18,1}, {12,25,19,1},
    {12,24,0,9}, {12,23,20,1}, {12,22,21,1}, {12,21,7,2}, {12,20,2,4}, {12,19,0,10}, {12,18,4,3}, {12,17,8,2}, {12,16,0,11}, {13,31,22,1}, {13,30,23,1},
    {13,29,24,1}, {13,28,25,1}, {13,27,26,1}, {13,26,0,12}, {13,25,0,13}, {13,24,0,14}, {13,23,0,15}, {13,22,1,6}, {13,21,1,7}, {13,20,2,5}, {13,19,3,4},
    {13,18,5,3}, {13,17,9,2}, {13,16,10,2}, {14,31,0,16}, {14,30,0,17}, {14,29,0,18}, {14,28,0,19}, {14,27,0,20}, {14,26,0,21}, {14,25,0,22}, {14,24,0,23},
    {14,23,0,24}, {14,22,0,25}, {14,21,0,26}, {14,20,0,27}, {14,19,0,28}, {14,18,0,29}, {14,17,0,30}, {14,16,0,31}, {15,31,1,8}, {15,30,1,9}, {15,29,1,10},
    {15,28,1,11}, {15,27,1,12}, {15,26,1,13}, {15,25,1,14}, {15,24,0,32}, {15,23,0,33}, {15,22,0,34}, {15,21,0,35}, {15,20,0,36}, {15,19,0,37}, {15,18,0,38},
    {15,17,0,39}, {15,16,0,40}, {16,31,27,1}, {16,30,28,1}, {16,29,29,1}, {16,28,30,1}, {16,27,31,1}, {16,26,11,2}, {16,25,12,2}, {16,24,13,2}, {16,23,14,2},
    {16,22,15,2}, {16,21,16,2}, {16,20,6,3}, {16,19,1,15}, {16,18,1,16}, {16,17,1,17}, {16,16,1,18},
};
enum { END = 0xfe00, ESCAPE = 0x7c1f, LONGEST = 17 };
static u16 code_of[1 << LONGEST]; static u8 length_of[1 << LONGEST];
static void codes_fill(u32 word, int length, u16 code) {
    u32 first = word << (LONGEST - length);
    for (u32 i = 0; i < 1u << (LONGEST - length); i++) { code_of[first + i] = code; length_of[first + i] = (u8)length; }
}
static void codes_ready(void) {
    if (length_of[1 << (LONGEST - 1)]) return;
    codes_fill(2, 2, END); codes_fill(1, 6, ESCAPE);
    for (u32 i = 0; i < sizeof codes_list / sizeof *codes_list; i++) {
        int zeros = codes_list[i].zeros << 10, v = codes_list[i].value; u32 w = codes_list[i].word * 2u;
        codes_fill(w, codes_list[i].length + 1, (u16)(zeros | v)); codes_fill(w + 1, codes_list[i].length + 1, (u16)(zeros | (-v & 0x3ff)));
    }
}
typedef struct { const u16 *from; u32 bits; int have; } Bits;
static u32 bits_next(Bits *b, int n) { while (b->have < n) { b->bits = b->bits << 16 | *b->from++; b->have += 16; } return b->bits >> (b->have - n) & ((1u << n) - 1); }
static u32 bits_take(Bits *b, int n) { u32 v; if (!n) return 0; v = bits_next(b, n); b->have -= n; b->bits &= (1u << b->have) - 1; return v; }
/* Version 3 stores a block's mean as the difference from the one before: first how many bits it has, then the bits */
static s32 difference(Bits *b, int colour) {
    static const u8 light[3] = {1, 2, 0}; u32 first = bits_take(b, 2); int size = (int)first; s32 v;
    if (!colour) size = first < 2 ? light[first] : first == 2 ? bits_take(b, 1) ? 3 : 0 : 4;
    if (first == 3) { while (size < 8 && bits_take(b, 1)) size++; if (size == 8) bits_take(b, 1); }
    if (!size) return 0;
    v = (s32)bits_take(b, size);
    return v < 1 << (size - 1) ? v + 1 - (1 << size) : v;
}
/* data: u16 how many words of codes, kind; scale; version; then the bits. Returns 0, or -1 for a version it does not know */
s32 codes_unpack(const u32 *data, u32 *codes) {
    const u16 *head = (const u16 *)data; u16 *to = (u16 *)codes; u16 scale = (u16)(head[2] << 10), version = head[3]; Bits b = { head + 4, 0, 0 }; s32 mean[3] = {0, 0, 0}; int block = 0;
    if (version < 1 || version > 3) return -1;
    codes_ready();
    *to++ = head[0]; *to++ = head[1];
    for (;;) {
        u32 first;
        if (version < 3) { first = bits_take(&b, 10); if (block && first == 0x1ff) break; }
        else {
            s32 *m = &mean[block % 6 < 2 ? block % 6 : 2];
            if (block && bits_next(&b, 10) == 0x3ff) break;
            *m += difference(&b, block % 6 < 2); first = (u32)*m * 4 & 0x3ff;
        }
        *to++ = (u16)(scale | first); block++;
        for (;;) {
            u32 at = bits_next(&b, LONGEST); u16 code = code_of[at];
            if (!length_of[at]) return -1;
            bits_take(&b, length_of[at]);
            if (code == ESCAPE) code = (u16)bits_take(&b, 16);
            else if (code == END) { *to++ = END; break; }
            *to++ = code;
        }
    }
    for (int i = 0; i < 64; i++) *to++ = END;
    return 0;
}

/* ---- the ring of sectors ---- */
enum { FREE, WRAP, READY, FILLED, IN_USE, MAGIC = 0x160, HEAD = 32, BODY = 2016, HAS_SECTOR = 1, BAD = 5 };
typedef struct { u16 state, kind, part, parts; u32 number; u32 rest[5]; } Head;             /* of each sector: part of parts of picture number */
static struct {
    Head *heads; u8 *bodies; u32 count, put, first, get, fine, part, number; int busy, waiting; u32 from, to; void *ready, *over;
} ring;
static void heads_free(u32 at, u32 n) { for (u32 i = 0; i < n; i++) memset(&ring.heads[at + i], 0, 4); }
void stream_clear(void) { ring.put = ring.first = ring.get = 0; ring.busy = 0; heads_free(0, ring.count); if (game_now->disc_waits) *game_now->disc_waits = 0; ring.part = ring.number = 0; }
void stream_ring_set(void *room, u32 sectors) { ring.heads = room; ring.count = sectors; ring.bodies = (u8 *)room + sectors * HEAD; stream_clear(); }
void *disc_in_call(void *f); void *disc_ready_call(void *f); s32 disc_command(s32 what, const u8 *value, u8 *answer);
void stream_ring_free(void) { disc_in_call(0); disc_ready_call(0); cd_write(0, 0); cd_write(3, 0); transfer_quiet(SECTOR_IN, 0); }
void stream_set(u32 fine, u32 from, u32 to, s32 ready, s32 over) {
    ring.fine = fine & 1; ring.waiting = 1; ring.from = from; ring.to = to; ring.ready = (void *)ready; ring.over = (void *)over; ring.part = ring.number = 0;
}
/* the next whole picture: 0 and where it is, or 1 when there is none yet */
s32 stream_next(u32 **data, u32 **head) {
    Head *h = &ring.heads[ring.get];
    if (h->state == WRAP) { memset(h, 0, 4); ring.get = 0; h = ring.heads; }
    if (h->state != READY) return 1;
    h->state = IN_USE; h->kind = 0;
    *data = (u32 *)(ring.bodies + ring.get * BODY); *head = (u32 *)h;
    return 0;
}
u32 stream_free(u32 *data) {
    u32 at = (u32)((u8 *)data - ring.bodies) / BODY, n; Head *h = &ring.heads[at];
    if (h->state != IN_USE) return 1;
    n = h->parts; heads_free(at, n); ring.get = at + n;
    return 0;
}
/* the last sector of a picture is in */
static void picture_in(void) { ring.heads[ring.first].state = READY; ring.heads[ring.first].kind = 0; ring.busy = 0; ring.first = ring.put; if (ring.ready) call_place(ring.ready, 0, 0); }
static void take(void *to, u32 words, int tell) {
    while (transfer_runs(SECTOR_IN)) pass(100);
    transfer_quiet(SECTOR_IN, !tell);
    transfer_start(SECTOR_IN, to, words | 0x10000, 0x11000000);
}
static void drop(Head *h) { memset(h, 0, 4); cd_write(0, 0); cd_write(3, 0); }
static void picture_drop(Head *h) { ring.number = ring.part = 0; heads_free(ring.first, ring.put - ring.first); ring.put = ring.first; drop(h); }
/* called when the drive has a sector */
void disc_go_on(void) {
    u8 says[8]; Head *h;
    if (ring.busy) return;
    if (ring.fine && transfer_runs(OUT_OF)) { if (game_now->disc_waits) *game_now->disc_waits = 1; return; }            /* both at once are too much for the memory */
    if (disc_sector_answer(says) == BAD || says[0] & 4) return;
    h = &ring.heads[ring.put];
    if (h->state || h->kind) return;                                             /* the ring is full: this sector is lost */
    cd_write(0, 0); cd_write(3, 0x80);
    take(h, HEAD / 4, 0); while (transfer_runs(SECTOR_IN)) pass(50);
    if (ring.waiting && ring.from) { if (ring.from != h->number) { drop(h); return; } ring.waiting = 0; }
    if (h->state != MAGIC || h->kind >> 10 & 31) { drop(h); return; }
    if (ring.part != h->part || (ring.number && ring.number != h->number)) { picture_drop(h); return; }
    if (h->part == 0) {
        ring.part = 0; ring.number = h->number & 0xffff;
        if (ring.to && ring.number >= ring.to) { picture_drop(h); ring.waiting = 1; if (ring.over) call_place(ring.over, 0, 0); return; }
        if (ring.count - ring.put - 1 < h->parts) {                              /* no room before the end: from the beginning */
            if (!ring.to) { h->state = WRAP; h->kind = 0; ring.waiting = 1; if (ring.over) call_place(ring.over, 0, 0); cd_write(3, 0); return; }
            if (ring.heads[0].state || ring.heads[0].kind) { drop(h); return; }
            ring.heads[0] = *h; h->state = WRAP; h->kind = 0; ring.put = 0; h = ring.heads;
        }
        ring.first = ring.put;
    }
    ring.part++;
    if (h->part == h->parts - 1) { ring.part = ring.number = 0; ring.busy = 1; take(ring.bodies + ring.put * BODY, BODY / 4, 1); }
    else take(ring.bodies + ring.put * BODY, BODY / 4, 0);
    h->state = FILLED; h->kind = 0; ring.put++;
}
s32 disc_read(s32 how) {
    u8 mode = (u8)how;
    disc_command(14, &mode, 0);
    if (how & 0x100) { disc_in_call((void *)picture_in); disc_ready_call((void *)disc_go_on); }
    return disc_command(27, 0, 0);
}
void movie_reset(void) { memset(&ring, 0, sizeof ring); when_strip = 0; }
