/* The nearest cars, for their engine sounds: how far, on which side, and how fast they come nearer or go away. */
#include "game.h"
enum { MOST = 4 };
#define TO_CAR 0x28f5c
static s32 size_of(s32 v) { return v < 0 ? -v : v; }
/* a quick guess at the distance: the longest of the three plus a quarter of the others */
static s32 far_from(const Position *p, const Car *c) {
    s32 x = size_of(c->draw_x - p->x), z = size_of(c->draw_z - p->z), y = size_of(c->draw_y - p->y), most = x;
    if (most < z) most = z;
    if (most < y) most = y;
    return ((x + z + y - most) >> 2) + most;
}
void near_sort(s32 n) {
    for (s32 i = 1; i < n; i++) {
        NearCar one = hearing.near[i]; s32 k = i;
        for (; k > 0 && one.distance < hearing.near[k - 1].distance; k--) hearing.near[k] = hearing.near[k - 1];
        hearing.near[k] = one;
    }
}
/* `own` is always the first; -1: none is */
void near_find(s32 own) {
    s32 n = 0;
    if (own >= 0) { hearing.near[0].car = own; hearing.near[0].distance = 0; n = 1; }
    for (s32 i = 0; i < car_count; i++) if (i != own && cars[i].player != 2) { hearing.near[n].car = i; hearing.near[n].distance = far_from(&hearing.from, &cars[i]); n++; }
    if (n >= 2) near_sort(n);
    if (n > MOST) n = MOST;
    heard_count = (u32)n;
    hearing.near[0].distance = far_from(&hearing.from, &cars[0]);          /* as in the original: the first car of all, not the nearest */
}
void heard_place(HeardCar *h, s32 car) {
    const Car *c = &cars[car]; s32 turn = hearing.from.heading, across = sine[(turn + 1024) & 4095], along = sine[turn & 4095], x, z, angle, speed_x = 0, speed_z = 0;
    h->car = car;
    x = fixed_mul(c->draw_x - hearing.from.x, TO_CAR); z = fixed_mul(c->draw_z - hearing.from.z, TO_CAR);
    h->x = fixed_mul(z, along) + fixed_mul(x, across); h->z = fixed_mul(z, across) + fixed_mul(x, -along);
    angle = arctan2(-x, z) * 0x145f2 >> 19;
    if (storm_time <= 0 || car == storm_owner) { speed_x = fixed_mul(c->pace, c->speed_x); speed_z = fixed_mul(c->pace, c->speed_z); }      /* a storm stops the others */
    h->speed = fixed_mul(speed_z - hearing.speed_z, sine[(angle + 1024) & 4095]) + fixed_mul(speed_x - hearing.speed_x, -sine[angle & 4095]);
}
void car_sounds_step(const Position *from, s32 speed_x, s32 speed_z, s32 car) {
    hearing.from = *from; hearing.speed_x = speed_x; hearing.speed_z = speed_z;
    near_find(car);
    for (u32 i = 0; i < heard_count; i++) { heard_place(&heard[i], hearing.near[i].car); heard[i].distance = fixed_mul(hearing.near[i].distance, TO_CAR); }
}
void car_sounds_clear(void) { heard_count = 0; for (int i = 0; i < MOST; i++) heard[i].car = -1; }
