/* A pool of small things that fly about, and its two uses: the stars behind the entry of a name, and the fireworks over the winner. */
#include "game.h"
#include "geometry.h"
#include "callback.h"

void pool_start(SparkPool *p, void *room, u32 room_size, u32 size, SparkStep step, SparkDraw draw) {
    u8 *at = room; u32 count;
    p->used = 0; p->free = room; p->draw = draw; p->step = step;
    size = (size + 3) & ~3u; mem_fill(room, 0, (s32)room_size);
    count = room_size / size;
    for (u32 i = 0; i < count; i++, at += size) ((Spark *)at)->next = (Spark *)(at + size);          /* the last one leads past the end: nobody takes that many */
    p->left = count;
}
Spark *spark_take(SparkPool *p) {
    Spark *s = p->free;
    if (!s) return 0;
    p->left--; p->free = s->next; s->next = p->used; p->used = s;
    return s;
}
void pool_draw(SparkPool *p) {
    SparkDraw draw = p->draw;
    if (draw) for (Spark *s = p->used, *next; s; s = next) { next = s->next; call_draw((void (*)(void *))draw, s); }
}
/* Moves everything on, and gives back what has burnt out */
void pool_step(SparkPool *p) {
    SparkStep step = p->step; Spark *before = 0;
    if (step) for (Spark *s = p->used, *next; s; s = next) {
        next = s->next;
        if (call_test((s32 (*)(const void *))step, s)) { before = s; continue; }
        if (before) before->next = s->next; else p->used = s->next;
        s->next = p->free; p->free = s; p->left++;
    }
}

#define NEXT_RANDOM(seed) ((seed) = (seed) * 0x7d2b89ddu + 1)
static s32 between(u32 *seed, s32 a, s32 b) { NEXT_RANDOM(*seed); return (s32)((*seed >> 16) * (u32)(b - a) >> 16) + a; }
s32 star_random(s32 a, s32 b) { return between(&star_seed, a, b); }
s32 firework_random(s32 a, s32 b) { return between(&firework_seed, a, b); }

/* A round spot of light, larger when nearer */
static void spot_draw(const Vertex *at, s32 size, u32 colour) {
    s32 wide = project_sized(at, size) >> 4, depth = projected_depth(2) >> 2 << 2, x, y; u32 xy = projected_xy(2), left, right, top, bottom, *p;
    if ((s32)project_flags() < 0 || depth < near_limit || depth > far_limit || wide >= 256) return;
    x = (s32)xy - (wide >> 1); y = ((s32)xy >> 16) - (wide >> 1);
    left = (u32)x & 0xffff; right = (u32)(x + wide) & 0xffff; top = (u32)y << 16; bottom = (u32)(y + wide) << 16;
    p = packet_alloc(10);
    p[0] = 0x09000000; p[1] = colour | 0x2e000000;
    p[2] = left | top; p[3] = 0x7951b690; p[4] = left | bottom; p[5] = 0x2dc590; p[6] = right | top; p[7] = 0xb69f; p[8] = right | bottom; p[9] = 0xc59f;
    packet_put(depth, p);
}

/* ---- the stars behind the entry of a name ---- */
void night_star_draw(const Star *s) { Vertex at = { s->x, s->y, s->z, 0 }; spot_draw(&at, s->size, s->colour); }
s32 night_star_step(Star *s) { s->x += s->dx; s->y += s->dy; s->z += s->dz; return --s->time >= 0; }
void night_star_begin(Star *s) {
    static Star nowhere;
    if (!s) s = &nowhere;                                          /* the pool can run dry (it counts one too few); the original then wrote to address 0 */
    s->time = star_random(0, 800);
    s->x = (s16)star_random(-1200, 1200); s->y = (s16)star_random(-1200, 1200); s->z = (s16)(star_random(-1200, 1200) - 2200);
    s->dx = (s16)(-s->y / 32); s->dy = (s16)(s->x / 32); s->dz = 30;                                 /* round and round, and nearer */
    s->size = 32; s->colour = star_colours[NEXT_RANDOM(star_seed) >> 29];
}
/* Fills the sky as if it had been going on for ten seconds */
void stars_start(s32 with_letters) {
    void *room = with_letters ? name_letters_load() : (void *)video_room;
    pool_start(&stars, room, 0x4000, sizeof(Star), (SparkStep)KEEP(night_star_step, 0x8004493c), (SparkDraw)KEEP(night_star_draw, 0x800447e8));
    for (int step = 0; step < 300; step++) {
        for (int n = 0; n < 10; n++) { Star *s = (Star *)spark_take(&stars); if (!s) break; night_star_begin(s); }
        pool_step(&stars);
    }
}
void stars_step(void) {
    if (stars.left >= 20) for (int i = 0; i < 20; i++) night_star_begin((Star *)spark_take(&stars));
    pool_step(&stars);
}
/* Shades the upper or the whole picture: from colour a at the left to b at the right */
void corners_shade_draw(u32 kind, u32 a, u32 b, u32 c) {
    u32 *p = packet_alloc(9);
    p[0] = 0x08000000; p[1] = kind | 0x38000000; p[2] = 0; p[3] = a; p[4] = 0xf00000; p[5] = b; p[6] = 320; p[7] = c; p[8] = 0xf00140;
    packet_put_last(p);
}
void stars_draw(void) { pool_draw(&stars); corners_shade_draw(0, 0x600010, 0, 0x600010); }

/* ---- fireworks ---- */
enum { SPARKS = 150, ROCKET = 0, BURST = 1, STAGES = 9, HIDDEN = -1 };
/* A direction on a ball of the given size */
void firework_direction(s8 *to, s32 size) {
    s32 up = firework_random(-size, size), angle = (s32)(NEXT_RANDOM(firework_seed) >> 20), flat = square_root_whole(size * size - up * up);
    to[0] = (s8)(sine[(angle + 1024) & 4095] * flat >> 12); to[1] = (s8)(sine[angle & 4095] * flat >> 12); to[2] = (s8)up;
}
void firework_directions(s8 *to, s32 count) {
    static const u8 size[4] = { 30, 22, 15, 7 };
    for (s32 i = 0; i < count; i++) firework_direction(to + i * 3, size[i & 3]);
}
static const s8 *any_direction(void) { return firework_ways + (NEXT_RANDOM(firework_seed) >> 16) % SPARKS * 3; }
static s16 stage_time(const Firework *f) { return (s16)firework_random(firework_stages[f->stage].least, firework_stages[f->stage].most); }
static void go_on(Firework *f) { f->x += f->dx; f->y += f->dy; f->z += f->dz; f->dz--; }
/* 0: waits to go up. 1: rises, and at the top gives its 149 followers their directions. Later stages: falls, changing colour */
s32 firework_step(Firework *f) {
    const s8 *way;
    if (f->stage < 0) return 1;
    if (f->stage == ROCKET) {
        if (--f->time < 0) { f->stage++; f->colour = firework_stages[f->stage].colour; }
    } else if (f->stage == BURST) {
        go_on(f);
        if (f->dz >= 0) return 1;
        f->stage++; f->time = stage_time(f); f->colour = firework_stages[f->stage].colour;
        for (Firework *o = f->followers; o; o = o->followers) {
            way = any_direction();
            o->colour = f->colour; o->x = f->x; o->y = f->y; o->z = f->z;
            o->dx = way[0] + f->dx; o->dy = way[1] + f->dy; o->dz = way[2] + f->dz;
            o->time = stage_time(f); o->stage = f->stage;
        }
        way = any_direction(); f->dx += way[0]; f->dy += way[1]; f->dz += way[2];
    } else {
        go_on(f);
        if (--f->time >= 0) return 1;
        if (++f->stage >= STAGES) return 0;
        f->time = stage_time(f); f->colour = firework_stages[f->stage].colour;
    }
    return 1;
}
void firework_draw(const Firework *f) {
    Vertex at = { (s16)(f->x >> 2), (s16)(f->y >> 2), (s16)(f->z >> 2), 0 };
    if (f->stage > 0) spot_draw(&at, f->size, f->colour);
}
/* Sends up another one as soon as there are sparks enough for it */
void fireworks_step(SparkPool *p) {
    if (p->left >= SPARKS) {
        s32 x = firework_random(-512, 512), across = firework_random(-20, 20), rise = firework_random(100, 140), wait = firework_random(10, 100);
        Firework *f = (Firework *)spark_take(p);
        f->stage = ROCKET; f->x = (s16)(x * 4); f->y = 1200; f->z = -3200; f->size = 32; f->time = (s16)wait;
        f->dx = (s16)across; f->dy = 0; f->dz = (s16)rise; f->colour = firework_stages[ROCKET].colour; f->followers = 0;
        for (int i = 1; i < SPARKS; i++) {
            Firework *o = (Firework *)spark_take(p);
            o->stage = HIDDEN; o->size = 32; o->followers = f->followers; f->followers = o;
        }
    }
    firework_ways = p->directions;
    pool_step(p);
}
void fireworks_draw(SparkPool *p) { pool_draw(p); }
void fireworks_start(SparkPool *p, s8 *room, s32 room_size) {
    firework_directions(room, SPARKS);
    pool_start(p, room + 0x1c4, (u32)room_size - 0x1c4, sizeof(Firework), (SparkStep)KEEP(firework_step, 0x80045d0c), (SparkDraw)KEEP(firework_draw, 0x80046230));
    p->directions = room;
}
