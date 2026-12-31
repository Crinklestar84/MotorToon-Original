/* Grand Prix R: one step of a car. No weapons, items or accidents by them. */
#include "game.h"
enum { WHEELSPIN = 2, TWO_PI = 0x6488, PER_METRE = 652, LEAST_REVS = 0x5000 };
static s16 around(s32 a) { a = (s16)a; while (a >= ONE) a = (s16)(a - ONE); while (a < 0) a = (s16)(a + ONE); return (s16)a; }

/* The brake lights of the second car: another palette in the memory of the graphics chip */
void brake_light_set(s32 colours, s32 on) { image_send(640, (s16)(colours + 376), 16, 1, brake_palettes[(on ? 2 : 0) + colours]); }
void brake_lights_off(void) { brake_light_set(0, 0); brake_light_set(1, 0); drawing_wait(); }

/* The dials, and how far the wheels have turned */
static void shown_step(Car *car) {
    const CarType *t = &car_types[car->type]; s32 revs = car->revs, power, turn; int faster = car->dash_time || car->star_time;
    car->dial_speed = (s16)(fixed_mul(car->speed, 0x2400) >> 12);
    if (revs < 0) revs = -revs;
    if (revs < LEAST_REVS) revs = LEAST_REVS;
    car->dial_revs = (s16)(revs * 60 / 4096);
    power = fixed_div(revs, car_types[car->engine_type].top_revs);
    if (faster) { car->dial_speed = (s16)fixed_mul(car->dial_speed, car_body->pace); power = fixed_mul(power, car_body->pace); }
    if (power > ONE) power = ONE;
    car->dial_power += (s16)((power - car->dial_power) * 16 * body_time_step >> 12);
    turn = fixed_mul(fixed_div(car_body->rolled, t->wheel_size), PER_METRE);
    car->front_spin = around(car->front_spin + turn);
    if (car->holding == WHEELSPIN || car->loose_heading == 1) {
        turn = fixed_mul(fixed_div(fixed_mul(TWO_PI, car->revs), t->gear_force[car->gear]), time_step);
        if (car->gear == 0) turn = -turn;
    }
    car->rear_spin = around(car->rear_spin + turn);
}

void car_update(Car *car, const Buttons *b) {
    mem_fill(car_body, 0, sizeof *car_body);
    body_start(car);
    time_step = body_time_step; car->pace = ONE; car_body->pace = ONE;
    if (car->hit_time) car->hit_time--;
    if (car->stuck_time > TIME(30) && car->stuck_how != 2) {
        car->screech = car->wheelspin = car->skid = 0; car->revs = 0; car->dial_revs = car->dial_power = 0;
    } else if (car->player == -1) car_guided(car);
    else {
        controls_read(car, b, &car_body->controls); controls_use(car);
        if (car->by_computer) { car_drive(car); shadow_from_wheels(car); }
        else if (car->engine_type >= 0 && car->engine_type < 11) {
            if (car->engine_type == 4) car_motion_hover(car); else if (car->engine_type == 5) car_motion_leaning(car); else car_motion_wheels(car);
            car_show_now(car); shadow_from_wheels(car);
        }
    }
    contacts_expire(car); car_places(car);
    shown_step(car);
    if (car->dash_time) car->dash_time--;
    if (car->star_time) car->star_time--;
    time_step = body_time_step;
    if (car->trick == 2) { car->screech = car->skid = car->loose_heading ? 0 : 1024; car->wheelspin = 0; }
}
