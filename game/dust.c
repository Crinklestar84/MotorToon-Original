/* Dust, smoke and sparks behind the wheels: small pictures that change a few times and are gone */
#include "game.h"
#define ON_SCREEN(x) fixed_mul(x, 100)                       /* the cars are worked out in larger units than things are drawn in */

/* Another random number, so that what is only shown does not disturb the race */
static u32 show_random(void) { return (show_seed = show_seed * 0x5d588b65 + 1) >> 16; }

void dust_step(Billboard *p) {
    p->frame++;
    if (p->frame < 3) p->image = p->u.images[p->frame]; else pool_release((Node *)p);
}
void spark_step(Billboard *p) {
    if (--p->u.b.left) return;
    p->u.b.frame++; p->u.b.left = 2;
    if (p->u.b.frame < 3) p->image = spark_images[p->u.b.frame]; else pool_release((Node *)p);
}
void star_step(Billboard *p) {                               /* falls */
    if (!p->u.b.left) { pool_release((Node *)p); return; }
    p->u.b.frame = (p->u.b.frame + 1) & 3; p->u.b.speed++; p->u.b.left--;
    p->y -= p->u.b.speed; p->image = star_images[p->u.b.frame];
}
void smoke_step(Billboard *p) {                              /* rises and grows */
    if (!p->u.b.left) { pool_release((Node *)p); return; }
    p->u.b.speed++; p->u.b.frame = (p->u.b.frame + 1) & 3; p->u.b.left--;
    p->y += p->u.b.speed; p->size = (s16)(p->size + (p->u.b.speed >> 1)); p->image = smoke_images[p->u.b.frame];
}

/* The original addresses of the four functions above: the pictures are changed by old code */
#define STEP_DUST 0x80011280u
#define STEP_SPARK 0x800112dcu
#define STEP_STAR 0x80011354u
#define STEP_SMOKE 0x800113d0u

typedef struct { s32 x, z, y; } Spot;
static Billboard *new_picture(Spot at, s32 up, s32 size, u32 step) {
    Billboard *p = (Billboard *)pool_take();
    if (p) { p->x = at.x; p->z = at.z; p->y = at.y + up; p->size = (s16)size; p->step = step; }
    return p;
}
static void new_dust(const s32 *images, s32 size, s32 frame, Spot at) {
    Billboard *p = new_picture(at, size, size, STEP_DUST);
    if (p) { p->frame = (s16)frame; p->u.images = images; p->image = images[frame]; }
}
static void new_flying(const s32 *images, s32 size, s32 up, u32 frame, u32 step, Spot at) {
    Billboard *p = new_picture(at, up, size, step);
    if (p) { p->u.b.left = 4; p->u.b.frame = (u8)frame; p->u.b.speed = 0; p->image = images[frame]; }
}
static void new_spark(Spot at) {
    Billboard *p = new_picture(at, 50, 48, STEP_SPARK);
    if (p) { p->u.b.left = 2; p->u.b.frame = 0; p->image = spark_images[0]; }
}
static s32 at_most_127(s32 a) { return a < 128 ? a : 127; }

/* On a road: smoke when the wheels slide */
static void tyre_dust(const Car *car, u32 random, Spot at) {
    if (car->skid > 80) new_dust(dust_images[0], at_most_127((s32)(random & 7) * car->skid / 256) + 48, random >> 8 & 1, at);
}
static void ground_dust(const Car *car, s32 ground, u32 random, Spot at) {
    static const u8 images[5] = { 0, 3, 2, 3, 1 };
    s32 speed = car->dial_speed; ground &= 15;
    if (!ground) { if (car->skid > 80) new_flying(smoke_images, at_most_127(car->skid * 8 / 256) + 64, 0, random & 3, STEP_SMOKE, at); return; }
    if (speed < 0) speed = -speed;
    if (speed <= 30 && car->skid <= 80) return;
    if (ground <= 4) new_dust(dust_images[images[ground]], at_most_127((s32)(random & 15) * speed / 256) + 48, random >> 8 & 1, at);
}

static Spot at_wheel(const Car *car, const Wheel *w) {
    Spot s = { ON_SCREEN(w->x + car->x), ON_SCREEN(w->z + car->z), ON_SCREEN(w->drop + car->y) };
    return s;
}
static Spot between(const Car *car) {                        /* the rear wheels */
    const Wheel *l = &car->wheel[2], *r = &car->wheel[3];
    Spot s = { ON_SCREEN((r->x + l->x) / 2 + car->x), ON_SCREEN((r->z + l->z) / 2 + car->z), ON_SCREEN((r->drop + l->drop) / 2 + car->y) };
    return s;
}
static s32 dustier(const Car *car) { s32 l = car->wheel[2].kind & 15, r = car->wheel[3].kind & 15; return r < l ? l : r; }

#ifdef GP_R
void car_dust(const Car *car) { (void)car; }                         /* none */
#else
void car_dust(const Car *car) {
    const Wheel *left = &car->wheel[2], *right = &car->wheel[3]; int touching = left->state >= 0 || right->state >= 0;
    if ((storm_time && storm_owner != car->number) || car->player == 2) return;
    if (car->player == -1) {
        if (car->wheel[0].kind & 15) return;
        switch (car->type) {
        case 4: return;
        case 5: if (touching) { u32 r = random16(); ground_dust(car, dustier(car), r, between(car)); } return;
        case 6:
            if (left->state >= 0) { u32 r = random16(); tyre_dust(car, r, at_wheel(car, left)); }
            if (right->state >= 0) { u32 r = show_random(); tyre_dust(car, r, at_wheel(car, right)); }
            return;
        default:
            if (!car_types[car->type].slides) return;
            if (left->state >= 0) { u32 r = random16(); ground_dust(car, left->kind, r, at_wheel(car, left)); }
            if (right->state >= 0) { u32 r = show_random(); ground_dust(car, right->kind, r, at_wheel(car, right)); }
            return;
        }
    }
    if (car->type != 4 && car->type != 5 && (left->travel < -2048 || right->travel < -2048) && !(left->kind & 15) && !(right->kind & 15)) new_spark(between(car));
    if (car->star_time) {
        if (car->type == 4 || car->type == 5) { new_flying(star_images, 64, 50, random16() & 3, STEP_STAR, between(car)); return; }
        new_flying(star_images, 64, 50, random16() & 3, STEP_STAR, at_wheel(car, left));
        new_flying(star_images, 64, 50, show_random() & 3, STEP_STAR, at_wheel(car, right));
        return;
    }
    switch (car->type) {
    case 4: if (touching && dustier(car)) { u32 r = random16(); ground_dust(car, dustier(car), r, between(car)); } break;
    case 5: if (touching) { u32 r = random16(); ground_dust(car, dustier(car), r, between(car)); } break;
    case 6:
        if (left->state >= 0) { u32 r = random16(); if (left->kind & 15) ground_dust(car, left->kind, r, at_wheel(car, left)); else tyre_dust(car, r, at_wheel(car, left)); }
        if (right->state >= 0) { u32 r = show_random(); if (right->kind & 15) ground_dust(car, right->kind, r, at_wheel(car, right)); else tyre_dust(car, r, at_wheel(car, right)); }
        break;
    default:
        if (left->state >= 0) { u32 r = random16(); ground_dust(car, left->kind, r, at_wheel(car, left)); }
        if (right->state >= 0) { u32 r = show_random(); ground_dust(car, right->kind, r, at_wheel(car, right)); }
        for (int i = 0; i < 2; i++) if (car->wheel[i].state >= 0 && car->wheel[i].kind & 15) { u32 r = random16(); ground_dust(car, car->wheel[i].kind, r, at_wheel(car, &car->wheel[i])); }
    }
}
#endif
