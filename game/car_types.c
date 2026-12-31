/* What each vehicle is like, made from a short table of small numbers. */
#include "game.h"
enum { FLOATS = 4, POINTS = 16 };                                      /* vehicle 4 flies over the ground */
#define TO_CAR 0x28f5c
#define ONE 4096
#define KILO 0x62002
#define SPEED_STEP 181

/* front and rear: from the middle to the wheels */
static const u16 sizes[CAR_TYPES][4] = {                                   /* width, front, rear, height */
    { 190, 168, 201, 150 }, { 132, 103, 130, 233 }, { 222, 135, 187, 278 }, { 206, 172, 299, 147 }, { 202, 107, 73, 259 },
    { 140, 221, 151, 222 }, { 204, 244, 257, 318 }, { 264, 135, 179, 124 }, { 196, 209, 166, 255 },
#ifdef GP_R
    { 220, 225, 296, 91 }, { 218, 267, 263, 139 },
#endif
};
void car_size(s32 type) {
    CarType *t = &car_types[type];
    if (type < 0 || type >= CAR_TYPES) { t->width = 0x3666; t->front = t->rear = 0x2800; t->height = 0x14cd; return; }
    t->width = fixed_mul(sizes[type][0], TO_CAR); t->front = fixed_mul(sizes[type][1], TO_CAR);
    t->rear = fixed_mul(sizes[type][2], TO_CAR); t->height = fixed_mul(sizes[type][3], TO_CAR);
}
static s32 part(s32 v, s32 whole) { return v * ONE / whole; }
static s32 rate_for(s32 v) { return fixed_div(ONE, part(v, 10)); }

static void engine_make(s32 type, CarType *t, const CarTuning *k) {
    s32 *at = all_curve_revs[type], *force = all_curve_forces[type], last = k->points - 1;
    t->top_revs = k->top_revs[race_level] * 0x3e8000 / 60;                 /* turns a minute, in thousands */
    for (int i = 0; i < last; i++) { at[i] = k->at[i] * t->top_revs / 256; force[i] = k->force[i] * (k->engine_force * 0x9ccd) / 256; }
    at[last] = t->top_revs; force[last] = 0;
    t->engine_curve.open_low = t->engine_curve.open_high = 0; t->engine_curve.at = at; t->engine_curve.value = force; t->engine_curve.count = k->points;
    for (int i = 0; i < t->engine_curve.count; i++) force[i] += fixed_mul(at[i], t->engine_drag);
}
/* how hard the engine pushes the car in a gear at some speed */
static s32 push_at(const CarType *t, s32 gear, s32 speed) {
    s32 revs = fixed_mul(speed, t->gear_force[gear]);
    return fixed_mul(curve_at(&t->engine_curve, revs) - fixed_mul(revs, t->engine_drag), t->gear_force[gear]);
}
/* A gear is good up to the speed from which the next one pushes harder */
static void gears_make(CarType *t) {
    s32 steps, gear = 1;
    for (int i = 0; i <= t->box.gears; i++) { t->gear_force[i] = fixed_div(t->gear_ratio[i], t->wheel_size); t->gear_mass[i] = fixed_div(t->unkd0, t->gear_ratio[i]); }
    t->top_speed = fixed_div(fixed_mul(t->top_revs, 0x6488), t->gear_force[t->box.gears]);
    steps = fixed_mul(t->top_speed, 0x399a) >> 12;
    for (s32 i = 0; i < steps; i++) if (push_at(t, gear, i * SPEED_STEP) < push_at(t, gear + 1, i * SPEED_STEP)) {
        t->box.gear_speed[gear] = i * 1138;
        if (++gear == t->box.gears) return;
    }
}
void car_tune(s32 type) {
    CarType *t = &car_types[type]; const CarTuning *k = &car_tunings[type]; s32 v;
    car_size(type);
    t->box.gears = k->gears;
    for (int i = 0; i <= t->box.gears; i++) t->gear_ratio[i] = k->gear[i] * ONE * k->last_gear / 2500;
    t->wheel_size = part(k->wheel_size, 100); t->engine_mass = part(k->engine_mass, 10); t->engine_drag = part(k->engine_drag, 10); t->unkd0 = k->unkc * ONE;
    engine_make(type, t, k);

    v = part(k->air, 100);
    t->air_drag = fixed_mul(fixed_mul(t->width, t->height), fixed_mul(physics_c94 / 2, v));
    t->middle_height = k->middle_height * 2 * ONE / 100;
    t->mass = k->mass * 0x14000; t->resized_force = fixed_div(t->mass, t->mass + 0x1f4000);
    t->turn_rate = rate_for(k->turn);
    t->top_force = fixed_mul(t->mass, ground_hold); t->brake_force = k->brakes * KILO;
    t->lean_limit = part(k->steer, 360); t->steer_force = fixed_div(ONE, t->lean_limit);
    t->cornering = part(k->cornering, 10); t->steer_drag = part(k->steer_drag, 10);
    t->grip_loss = part(k->grip_loss, 10); t->grip_gain = part(k->grip_gain, 10);
    t->slides = part(100 - k->holds, 100); t->slide_drag = k->slide_drag * 0x2c74; t->slide_show = (k->slide_show * ONE - ONE) / 10;

    t->nod_spring.rate = fixed_div(fixed_mul(t->front, t->rear), k->nod_rate * KILO);
    t->nod_spring.drag = k->nod_drag * 0x3d4014; t->nod_spring.damping = k->nod_damping * 0xc4004; t->nod_spring.limit = part(k->nod_limit, 100);
    t->lean_spring.rate = fixed_div(fixed_mul(t->width / 2, t->width / 2), k->lean_rate * KILO);
    t->lean_spring.drag = k->lean_drag * 0x3d4014; t->lean_spring.damping = k->lean_damping * KILO; t->lean_spring.limit = part(k->lean_limit, 100);
    t->nose_rate = rate_for(k->nose); t->bank_rate = rate_for(k->bank);

    t->lowest = -k->lowest * ONE / 100;
    t->spring_damping = part(k->spring_damping, 50);
    if (type != FLOATS) {
        v = part(k->hang, 100);
        t->spring_rest = 0; t->spring_max = -fixed_div(t->lowest, v * 4); t->spring_rate = fixed_div(fixed_mul(gravity, v), t->lowest);
        t->ride_height = 0;
    } else {
        v = k->hang * gravity / 100;
        t->spring_rest = (v - gravity / 4) / 2; t->spring_max = -t->lowest; t->spring_rate = fixed_div(gravity / 4 + v, t->lowest * 2);
        t->ride_height = fixed_mul(t->lowest, fixed_div(gravity - v * 4, v * 4 + gravity));
    }
    t->balance_speed_drag = part(k->balance_speed_drag, 100); t->balance_steer = part(k->balance_steer, 100); t->balance_push = part(k->balance_push, 10);
    t->balance_back = part(k->balance_back, 100); t->balance_drag = part(k->balance_drag, 10);
    t->turn_drag = part(k->turn_drag, 10); t->lean_to_steer = (k->lean_to_steer * ONE - ONE) / 100;
#ifdef GP_R
    t->tyre_front = part(k->tyre_front, 100); t->tyre_rear = part(k->tyre_rear, 100); t->wing_front = (k->wing_front * ONE - ONE) / 10; t->wing_rear = (k->wing_rear * ONE - ONE) / 10;
#endif
    gears_make(t);
}
