/* Grand Prix R: how the player's car moves. Unlike in the main game each axle holds the road by itself, by the weight on it,
   by what the wings press down and by how far it slides. */
#include "game.h"
#include "driving.h"
enum { ROLL_FREE, ROLL, WHEELSPIN, TWO_PI = 0x6488, PER_METRE = 652, SLOW = 0x163a, STILL = 0x472, HALF_TURN = 2048, DASH = 0xb1d0 };
#define SIN(a) sine[(a) & 4095]
#define ANGLE(y, x) (arctan2(y, x) * 0x145f2 >> 19)
#define WITHIN(a, most) ((a) >= -(most) && (a) <= (most))
static s32 size_of(s32 a) { return a < 0 ? -a : a; }
static s32 half_at_most(s32 a) { return a > ONE / 2 ? ONE / 2 : a; }

static void loads(const Car *car) {
    const CarType *t = &car_types[car->engine_type]; Body *b = wheel_body;
    b->front_load = fixed_mul(car->wheel[0].push + car->wheel[1].push, hold_to_gravity) + ground_hold / 2;
    b->rear_load = fixed_mul(car->wheel[2].push + car->wheel[3].push, hold_to_gravity) + ground_hold / 2;
    if (b->air < 0) {
        s32 down = -fixed_div(b->air, t->mass);
        b->front_load += fixed_mul(down, t->wing_front); b->rear_load += fixed_mul(down, t->wing_rear);
    }
}
/* How well a tyre holds that goes this much aside */
static s32 hold_at(const Curve *c, s32 angle) {
    s32 a = wrap_angle(angle), way = a < 0 ? -1 : 1;
    if (a < -1024) a += 2048; else if (a < 0) a = -a; else if (a >= 1024) a = 2048 - a;
    return way * curve_at(c, a);
}
static s32 slide_hold(s32 speed) { return curve_at(&curve_3950, size_of(speed)); }
static void sideways(const Car *car) {
    const CarType *t = &car_types[car->engine_type]; Body *b = wheel_body;
    s32 half = (t->front + t->rear) / 2, turn = fixed_mul(car->steer, TWO_PI), front = 0, rear = 0;
    b->front_slides = car->slide_speed - fixed_mul(turn, half); b->rear_slides = fixed_mul(turn, half) + car->slide_speed;
    if (!WITHIN(car->speed, SLOW)) {
        int back = car->speed < 0;
        s32 a = ANGLE(-b->front_slides, car->speed), c = ANGLE(-b->rear_slides, car->speed);
        front = fixed_mul(b->front_load, hold_at(&curve_d450, angle_difference(car->wanted_steer + (back ? HALF_TURN : 0), a)));
        rear = fixed_mul(b->rear_load, hold_at(&curve_d450, angle_difference(back ? HALF_TURN : 0, c)));
        if (back) { front = -front; rear = -rear; }
    }
    b->pull_1 = fixed_mul(t->tyre_front, front + fixed_mul(b->front_slides, slide_hold(b->front_slides)));
    b->pull_2 = fixed_mul(t->tyre_rear, rear + fixed_mul(b->rear_slides, slide_hold(b->rear_slides)));
}
static void forwards(Car *car) {
    const CarType *t = &car_types[car->engine_type]; Body *b = wheel_body;
    engine_step(car); axle_forces(car);
    b->drag = -fixed_mul(fixed_mul(t->mass, slope_pull), b->pitch); b->pull_3 = fixed_mul(physics_c8c, b->roll);
    b->gain = car->hit_time >= 24 ? fixed_div(b->air << 5, t->mass) : 0;
    if (car->loose_heading == 1) b->push = 0;
    else {
        s32 stop = b->brake_front + b->brake_rear, slower;
        b->drag += b->air; b->push = b->drive_front + b->drive_rear;
        if (car->heavy_time) { b->push = fixed_mul(b->push, t->resized_force); stop = fixed_mul(stop, t->resized_force); }
        b->gain += fixed_div(b->push + b->drag, t->mass); car->speed += fixed_mul(time_step, b->gain);
        slower = fixed_div(stop, t->mass);
        if (car->speed >= 0) { b->gain -= slower; car->speed -= fixed_mul(time_step, slower); if (car->speed > 0) b->push -= stop; else car->speed = 0; }
        else { b->gain += slower; car->speed += fixed_mul(time_step, slower); if (car->speed < 0) b->push += stop; else car->speed = 0; }
    }
    if (!car->finished && car->dash_time) b->gain += car->heavy_time ? fixed_mul(DASH, t->resized_force) : DASH;
}
static void turning(Car *car) {
    const CarType *t = &car_types[car->engine_type]; Body *b = wheel_body;
    s32 half = (t->front + t->rear) / 2, rear = b->wheel_hold == ONE ? b->pull_2 : 0;
    if (car->loose_heading) { b->side_gain = 0; return; }
    if (WITHIN(car->steer, 119) && size_of(car->speed) < SLOW && size_of(car->slide_speed) < SLOW) car->steer = 0;
    else car->steer += fixed_mul(fixed_mul(fixed_mul(fixed_mul(b->pull_1, half) - fixed_mul(rear, half), t->turn_rate), PER_METRE), time_step);
    b->side_gain = -b->pull_1 - b->pull_2;
}
static void speeds(Car *car) {
    Body *b = wheel_body;
    if (car->finished) { b->push = 0; car->steer = car->speed_x = car->speed_z = car->fall_speed = 0; }
    else if (!car->loose_heading) {
        s32 on = fixed_mul(b->gain, time_step), aside = fixed_mul(b->side_gain, time_step);
        car->speed_x += fixed_mul(on, car->forward_x) + fixed_mul(aside, car->right_x);
        car->speed_z += fixed_mul(on, car->forward_z) + fixed_mul(aside, car->right_z);
        b->rolled = (s16)fixed_mul(car->speed, time_step);
    }
    give_speeds(car);
}
static void forces(Car *car) {
    car->speed = fixed_mul(car->fall_speed, car->pitch) + fixed_mul(car->speed_x, car->forward_x) + fixed_mul(car->speed_z, car->forward_z);
    car->slide_speed = fixed_mul(car->fall_speed, car->roll) + fixed_mul(car->speed_x, car->right_x) + fixed_mul(car->speed_z, car->right_z);
    wheel_body->air = air_force(car);
    loads(car); forwards(car); sideways(car); turning(car); speeds(car);
}
/* What the wheels do that can be heard and seen */
static void skids(Car *car) {
    s32 slides = fixed_mul(wheel_body->rear_slides, 82);
    revs_step(car, car->holding == ROLL && !car->loose_heading && car->grip == ONE);
    if (car->loose_heading == 1 || car->stuck_time) { car->screech = car->wheelspin = car->skid = 0; return; }
    car->wheelspin = car->holding == WHEELSPIN || car->frozen_time ? (ONE - wheel_body->wheel_hold) / 2 : 0;
    car->screech = half_at_most(fixed_mul(slides, slides)); car->skid = half_at_most(car->screech + car->wheelspin);
}

void car_motion_wheels(Car *car) {
    const CarType *t = &car_types[car->engine_type]; Body *b = wheel_body;
    forces(car); car_step(car);
    b->shown_lean = fixed_div(fixed_mul(t->middle_height, -b->side_gain), t->width);
    b->shown_nod = fixed_div(fixed_mul(t->middle_height, fixed_div(b->push - b->drag, t->mass)), t->front + t->rear);
    body_springs(car);
    car->travel_angle = size_of(car->speed) > STILL || size_of(car->slide_speed) > STILL ? ANGLE(car->slide_speed, car->speed) : 0;
    skids(car); front_wheels(car); slide_show_start(car); wheels_by_drift(car);
}
