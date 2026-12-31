/* How a car with a player moves: engine and wheels, grip, turning. Vehicle 4 hovers, vehicle 5 leans over in corners, the others have springs. */
#include "game.h"
#include "driving.h"
#define TWO_PI 0x6488
#define SLOW 0x2c74                         /* below this the wheels simply roll */
#define TURN_SPEED 0x855c                   /* turning is worked out as if at least this fast */
#define FAST 0x1bc88                        /* only above this can a car start to slide */
#define PER_METRE 652
#define TO_CAR 0x28f5c
#define TO_TRACK 100
#define SIN(a) sine[(a) & 4095]
#define COS(a) sine[((a) + 1024) & 4095]
#define TAN(a) tangent[(a) & 2047]
enum { ROLL_FREE, ROLL, WHEELSPIN };        /* car->holding: how the wheels go with the engine */
static s32 size_of(s32 a) { return a < 0 ? -a : a; }
static s32 within(s32 a, s32 most) { return a > most ? most : a < -most ? -most : a; }

/* ---- forces ---- */
/* What the air does to a car; less just behind another one */
s32 air_force(Car *car) {
    s32 force = -fixed_mul(car->speed, fixed_mul(car->speed, car_types[car->engine_type].air_drag));
    if (car->speed < 0) force = -force;
#ifndef GP_R
    if (car->resized) force = fixed_mul(car->size * car->size >> 12, force);
#endif
    if (car->slipstream) {
        car->less_drag += fixed_mul(fixed_mul(ONE, car->slipstream), time_step);
        if (car->less_drag > ONE) car->less_drag = ONE;
    } else {
        car->less_drag -= fixed_mul(1024, time_step);
        if (car->less_drag < 0) car->less_drag = 0;
    }
    if (car->less_drag) force = fixed_mul(ONE - car->less_drag, force);
#ifndef GP_R
    if (car->heavy_time) force = fixed_mul(force, car_types[car->type].resized_force);
#endif
    return force;
}
/* The number of wheels on ground that slows down */
s32 slow_wheels(const Car *car) {
    s32 n = 0;
    if (car->loose_heading || car->dash_time || car->star_time) return 0;
    for (int i = 0; i < 4; i++) if (is_rough(car->wheel[i].kind)) n++;
    return n;
}

/* Braking hard while steering hard loses grip */
static void grip_step(Car *car) {
    const CarType *t = &car_types[car->engine_type]; const Controls *c = &car_body->controls;
    int hard = c->steer <= -t->lean_limit || c->steer >= t->lean_limit, fast = car->speed > FAST; s32 loss = 0;
    if (car->frozen_time) { car->grip = ONE / 2; return; }
    if (fast && hard && c->brake > ONE / 2) loss = c->throttle ? t->grip_loss * 3 / 4 : t->grip_loss;
    else if (fast && car->grip != ONE && !c->throttle) loss = t->grip_loss / 2;
    else {
        car->grip += fixed_mul(fixed_mul(size_of(COS(car->travel_angle)), t->grip_gain), time_step);
        if (car->grip >= ONE) { car->slide_speed = 0; car->grip = ONE; }
        return;
    }
    car->grip -= fixed_mul(loss, time_step);
    if (car->grip < ONE - t->slides) car->grip = ONE - t->slides;
}
#ifndef GP_R
/* The front wheels push the nose aside; a sliding car steers against the slide by itself */
static void steer_force(const Car *car) {
    const CarType *t = &car_types[car->engine_type];
    if (!car->loose_heading) {
        s32 a = car->wanted_steer;
        if (car->grip != ONE) a += within(fixed_mul(t->lean_to_steer, wrap_angle(car->lean)), t->lean_limit);
        car_body->pull_2 = fixed_mul(ground_hold, fixed_mul(a, t->steer_force));
    }
    car_body->pull_1 = 0;
}
#endif

static void set_drive(s32 drive, s32 brake_front, s32 brake_rear) {
    car_body->drive_front = 0; car_body->drive_rear = drive; car_body->brake_front = brake_front; car_body->brake_rear = brake_rear;
}
/* Which gear, and do the wheels spin? */
static void choose_wheels(Car *car) {
    const Controls *c = &car_body->controls; s32 speed = car->speed; int steady = car->holding == ROLL && car->grip == ONE;
    if (c->reverse) {
        if (speed > SLOW) car->holding = WHEELSPIN; else if (speed > 0) car->holding = ROLL;
        car->gear = 0;
    } else if (c->throttle) {
        if (speed < 0) { car->holding = speed < -SLOW ? WHEELSPIN : ROLL; car->gear = 1; }
        else if (steady) gear_choose(car);
    } else if (steady) { if (speed < 0) car->gear = 0; else gear_choose(car); }
    else if (speed < -SLOW) { if (car->gear > 0) { car->holding = ROLL; car->gear = 0; } }
    else if (speed > SLOW) { if (car->gear == 0) car->holding = ROLL; gear_choose(car); }
    else if (speed < 0) { car->holding = ROLL; car->grip = ONE; car->gear = 1; }
}
void engine_step(Car *car) {
    const CarType *t = &car_types[car->engine_type]; Body *b = car_body; const Controls *c = &b->controls;
    s32 brake = fixed_mul(car->brake, t->brake_force), stop = fixed_div(brake, t->wheel_size), most = fixed_mul(t->top_force, car->boost) / 2;
    if (stop > t->top_force) stop = t->top_force;
    b->wheel_speed = car->speed; b->wheel_slip = 0; b->wheel_hold = ONE;
    if (car->holding == ROLL_FREE) {
        car->revs += fixed_div(fixed_mul(engine_force(car, car->throttle), time_step), t->engine_mass);
        car->gear = 1; set_drive(0, stop, stop);
    } else if (car->loose_heading == 1) {                  /* in the air */
        car->revs += fixed_div(fixed_mul(fixed_mul(t->gear_ratio[car->gear], engine_force(car, car->throttle)) - brake, time_step), t->gear_mass[car->gear]);
        set_drive(0, 0, 0);
    } else {
        choose_wheels(car);
        if (car->holding == WHEELSPIN || car->frozen_time) {
            b->wheel_speed = fixed_div(fixed_mul(TWO_PI, car->revs), t->gear_force[car->gear]);
            if (c->reverse) b->wheel_speed = -b->wheel_speed;
            b->wheel_slip = b->wheel_speed - car->speed;
            b->wheel_hold = curve_at(&curve_3950, size_of(b->wheel_slip));
            if (car->frozen_time) b->wheel_hold = fixed_mul(ONE / 2, b->wheel_hold);
            s32 turn = fixed_mul(t->gear_ratio[car->gear], engine_force(car, car->throttle)) - brake, drive = fixed_mul(t->top_force, b->wheel_hold);
            if (c->reverse) drive = -drive;
            car->revs += fixed_div(fixed_mul(turn - fixed_mul(drive, t->wheel_size), time_step), t->gear_mass[car->gear]);
            set_drive(drive, car->frozen_time ? fixed_mul(ONE / 2, stop) : stop, 0);
        } else set_drive(fixed_mul(car->grip, within(wheel_force(car, car->throttle), most)), stop, stop);
    }
    if (b->slow_wheels) {
        s32 drag = fixed_mul(ONE / 2, fixed_mul(car->speed, car->speed)) * b->slow_wheels;
        if (car->type == 2) drag /= 2;
        b->brake_front += drag; b->brake_rear += drag;
    }
    switch (car->holding) {
    case ROLL: if (!c->engine_on) car->holding = ROLL_FREE; break;
    case ROLL_FREE:
        if (c->engine_on != 1) break;
        car->holding = ROLL;
        if (car->revs > t->top_revs / 4) {
            car->gear = c->reverse ? 0 : 1;
            if (c->reverse || c->throttle) car->holding = WHEELSPIN;
        }
        break;
    case WHEELSPIN:
        if (!c->engine_on) { car->grip = ONE; car->holding = ROLL_FREE; }
        else if (car->loose_heading == 1 || size_of(b->wheel_slip) < 0x472 || fixed_mul(b->wheel_speed, b->wheel_slip) < 0) { car->grip = ONE; car->holding = ROLL; }
        break;
    }
}
void axle_forces(const Car *car) {
    Body *b = car_body; int way = car->speed > 0 ? -1 : 1;
    b->force_front = b->drive_front + way * b->brake_front; b->force_rear = b->drive_rear + way * b->brake_rear;
}
/* A dash adds speed; a finished car stands still */
static void dash_step(Car *car) {
    s32 more = time_step * 0xb1d0 >> 12;
    if (!car->dash_time) return;
    if (car->heavy_time) more = fixed_mul(more, car_types[car->type].resized_force);
    car->speed += more;
    if (car->speed > car_types[car->engine_type].top_speed) car->speed = car_types[car->engine_type].top_speed;
}
/* The brakes: they can stop a car but not make it go the other way */
static void brakes_step(Car *car, s32 stop, int on_slope) {
    s32 a = fixed_div(stop, car_types[car->engine_type].mass); int way = car->speed >= 0 ? -1 : 1;
    car->speed += way * fixed_mul(time_step, on_slope ? fixed_mul(a, car_body->up_y) : a);
    if (on_slope) car->fall_speed += way * fixed_mul(time_step, fixed_mul(a, car_body->pitch));
    if (way < 0 ? car->speed > 0 : car->speed < 0) car_body->push += way * stop; else car->speed = 0;
}
static void forces_step(Car *car) {
    const CarType *t = &car_types[car->engine_type]; Body *b = car_body;
    engine_step(car);
    if (!car->loose_heading && car->engine_type != 5 && (car->speed < -TURN_SPEED || car->speed > TURN_SPEED))
        b->brake_rear += fixed_mul(t->steer_drag, fixed_mul(fixed_mul(t->mass, b->pull_2), SIN(car->wanted_steer)));
    axle_forces(car);
    b->drag = -fixed_mul(fixed_mul(t->mass, slope_pull), b->pitch); b->pull_3 = fixed_mul(physics_c8c, b->roll);
    if (car->loose_heading == 1) b->push = 0;
    else {
        b->drag += b->air; b->push = b->drive_front + b->drive_rear;
        if (car->heavy_time) b->push = fixed_mul(b->push, car_types[car->type].resized_force);
        s32 a = fixed_div(b->push + b->drag, t->mass);
        car->speed += fixed_mul(time_step, fixed_mul(a, b->up_y)); car->fall_speed += fixed_mul(time_step, fixed_mul(a, b->pitch));
        brakes_step(car, b->brake_front + b->brake_rear, 1);
    }
    if (car->finished) { b->push = 0; car->speed = car->slide_speed = car->steer = 0; } else dash_step(car);
}

/* ---- turning ---- */
/* Brings the turning speed nearer to what the forces and the grip allow. Returns 1 when the car is fast enough to slide. */
static int turn_step(Car *car, s32 pull) {
    const CarType *t = &car_types[car->engine_type]; s32 limit = fixed_mul(TURN_SPEED, t->cornering), as_if, most; int fast = 0;
    if (car->speed < -limit || car->speed > limit) { as_if = car->speed; most = fixed_mul(t->cornering, fixed_mul(fixed_div(pull, as_if), PER_METRE)); fast = 1; }
    else if (size_of(car->speed) > SLOW) { as_if = car->speed > 0 ? TURN_SPEED : -TURN_SPEED; most = fixed_mul(fixed_div(pull, as_if), PER_METRE); }
    else { as_if = 0; most = fixed_div(fixed_mul(car->speed, TAN(car->wanted_steer)), t->front + t->rear); }
    s32 change = fixed_mul(fixed_mul(fixed_mul(fixed_mul(pull - fixed_mul(as_if, car->steer), t->turn_rate), PER_METRE), t->cornering), time_step), next = car->steer + change;
    car->steer = (change > 11 && next <= most) || (change < -11 && next >= most) ? next : most;
    return fast;
}
#ifndef GP_R
static void wheels_turn(Car *car) { if (!car->loose_heading) turn_step(car, car_body->pull_1 + car_body->pull_2 + car_body->pull_3); }
#endif

/* A slide ends by itself, sooner across the direction of travel */
static void slide_step(Car *car) {
    const CarType *t = &car_types[car->engine_type];
    if (car->loose_heading || car->grip >= ONE) return;
    s32 gain = fixed_mul(fixed_mul(size_of(COS(car->travel_angle)), t->grip_gain), time_step);
    s32 less = fixed_mul(size_of(COS(ANGLE(car->speed, car->slide_speed))), fixed_mul(t->slide_drag, time_step)), was = car->slide_speed;
    if (car_body->controls.throttle <= ONE / 2 && (car->speed <= -FAST || car->speed >= FAST)) return;
    if (was > 0) { car->slide_speed -= less; if (car->slide_speed > 0) return; }
    else if (was < 0) { car->slide_speed += less; if (car->slide_speed < 0) return; }
    car->slide_speed = 0; car->grip += gain;
    if (car->grip > ONE) car->grip = ONE;
}
/* Part of a turn becomes sliding */
static void turn_to_slide(Car *car, s32 a) {
    s32 s = SIN(a), c = COS(a), slide = fixed_mul(s, car->speed) + fixed_mul(c, car->slide_speed);
    car->speed = fixed_mul(c, car->speed) - fixed_mul(s, car->slide_speed); car->slide_speed = slide;
}
static void set_speeds(Car *car) {
    car->speed_x = fixed_mul(car->slide_speed, car->right_x) + fixed_mul(car->speed, car->forward_x);
    car->speed_z = fixed_mul(car->slide_speed, car->right_z) + fixed_mul(car->speed, car->forward_z);
}
void give_speeds(const Car *car) {
    car_body->turn_speed = car->steer; car_body->speed_x = car->speed_x; car_body->speed_z = car->speed_z; car_body->speed_y = car->fall_speed;
}
static void speeds_step(Car *car) {
#ifdef GP_R
    car_body->rolled = (s16)fixed_mul(car->speed, time_step);
#endif
    if (!car->loose_heading) {
        if (car->grip != ONE) turn_to_slide(car, fixed_mul(ONE - car->grip, fixed_mul(car->steer, time_step)));
        set_speeds(car);
    }
    give_speeds(car);
}

/* The driver of a hovering or leaning vehicle moves it over to one side, against its own weight */
static void balance_step(Car *car, int leans) {
    const CarType *t = &car_types[car->engine_type]; s32 side = car->side_lean = SIN(-car->wanted_steer - car->bank);
    s32 turn = fixed_mul(t->balance_steer, side), back = fixed_mul(t->balance_push, fixed_div(car_body->push, t->mass)) + ground_hold / 2;
    if (leans) turn += fixed_mul(t->middle_height, SIN(car->bank));
    turn = fixed_mul(ground_hold, turn) - fixed_mul(back, fixed_mul(t->balance_back, TAN(car->bank)));
    s32 drag = fixed_mul(car->bank_speed, fixed_mul(t->balance_speed_drag, size_of(car->speed)) + t->balance_drag);
    car->bank_speed += fixed_mul(fixed_mul(turn - drag, t->nose_rate), time_step);
    car->bank += fixed_mul(car->bank_speed, body_time_step);
    if (car->bank < -t->lean_limit || car->bank > t->lean_limit) { car->bank = within(car->bank, t->lean_limit); car->bank_speed = 0; }
    s32 pull = -fixed_mul(ground_hold, TAN(car->bank));
    if (leans) { if (!car->loose_heading) car_body->pull_2 = pull; car_body->pull_1 = 0; }
    else { if (!car->loose_heading) car_body->pull_1 = pull; car_body->pull_2 = 0; }
}

/* ---- the three ways to move ---- */
static void nod_step(Car *car, const CarType *t) {
    s32 length = t->front + t->rear, nod;
    spring_step(&t->nod_spring, &car->nod_spring, fixed_div(fixed_mul(t->middle_height, car_body->push - car_body->drag), length));
    nod = fixed_div(car->nod_spring.at, length) * 5;
    car->nod = nod > 2048 ? nod - 2048 : nod < -2048 ? nod + 2048 : 0;      /* small movements do not show */
}
void front_wheels(Car *car) {
    car->front_turn = (s16)(SIN(within(-fixed_mul(car->wanted_steer, car_types[car->engine_type].steer_force), ONE) / 4) / 2);
}
void revs_step(Car *car, int rolling) {
    const CarType *t = &car_types[car->engine_type];
    if (rolling) car->revs = fixed_div(fixed_mul(t->gear_ratio[car->gear], car->speed), fixed_mul(TWO_PI, t->wheel_size));
    car->revs = size_of(car->revs);
    if (car->revs >= t->top_revs) car->revs = t->top_revs - 1;
}
static s32 half_at_most(s32 a) { return a > ONE / 2 ? ONE / 2 : a; }
/* What the wheels do that can be heard and seen */
static void skids_step(Car *car) {
    revs_step(car, car->holding == ROLL && !car->loose_heading && car->grip == ONE);
    if (car->loose_heading == 1 || car->stuck_time) { car->screech = car->wheelspin = car->skid = 0; return; }
    s32 slide = size_of(fixed_mul(car->slide_speed, 82)), over = car->speed - 0xde44;
    car->wheelspin = car->holding == WHEELSPIN || car->frozen_time ? ONE - car_body->wheel_hold : 0;
    car->screech = slide; car->skid = slide + car->wheelspin;
    if (over > 0) car->screech += fixed_mul(over / 512, fixed_mul(size_of(car->type != 5 ? car->wanted_steer : car->bank), car_types[car->engine_type].steer_force));
    car->screech = half_at_most(car->screech); car->wheelspin = half_at_most(car->wheelspin); car->skid = half_at_most(car->skid);
}

#ifndef GP_R                                /* there: game/r/wheels.c */
void car_motion_wheels(Car *car) {
    const CarType *engine = &car_types[car->engine_type], *t = &car_types[car->type]; Body *b = car_body;
    if (!car_trick(car)) {
        b->slow_wheels = (s8)slow_wheels(car); b->air = air_force(car);
        grip_step(car); steer_force(car); forces_step(car); wheels_turn(car); slide_step(car); speeds_step(car);
    }
    car_step(car);
    b->shown_lean = fixed_div(fixed_mul(t->middle_height, fixed_mul(car->grip, fixed_mul(car->steer, car->speed))), t->width);
    b->shown_nod = fixed_div(fixed_mul(t->middle_height, fixed_div(b->push - b->drag, engine->mass)), t->front + t->rear);
    body_springs(car);
    car->travel_angle = size_of(car->speed) > 0x472 || size_of(car->slide_speed) > 0x472 ? ANGLE(car->slide_speed, car->speed) : 0;
    if (lean_enabled == 1) {
        s32 side = car->loose_heading ? 0 : fixed_mul(engine->mass, fixed_mul(car->steer, car->speed));
        spring_step(&t->lean_spring, &car->lean_spring, fixed_div(fixed_mul(t->middle_height, side), t->width));
        car->side_lean = fixed_div(car->lean_spring.at, t->width) * 16;
        nod_step(car, t);
    } else car->nod = car->side_lean = 0;
    skids_step(car); front_wheels(car); slide_show_start(car); wheels_by_drift(car);
}
#endif

void car_motion_leaning(Car *car) {
    const CarType *t = &car_types[car->engine_type]; Body *b = car_body;
    if (!car_trick(car)) {
        b->slow_wheels = (s8)slow_wheels(car); b->air = air_force(car);
        grip_step(car); forces_step(car); balance_step(car, 1);
        if (!car->loose_heading) {
            s32 to = car->bank >= 0 ? ONE : -ONE;
            b->pull_3 = fixed_mul(physics_c8c, b->roll);
            s32 steer = car->steer;
            if (turn_step(car, b->pull_1 + b->pull_2 + b->pull_3)) to = within(fixed_mul(steer * 16, ONE - car->grip), ONE);
            car->front_turn += (s16)fixed_mul((to - car->front_turn) * 8, time_step);
        }
        slide_step(car); speeds_step(car);
    }
    car_step(car);
    b->shown_lean = -fixed_mul(fixed_mul(car->wanted_steer, t->steer_force), gravity / 2); b->shown_nod = 0;
    body_springs(car);
    car->travel_angle = ANGLE(car->slide_speed, car->speed); car->nod = 0;
    skids_step(car); slide_show_start(car); wheels_by_drift(car);
}

/* The hovering one: a well-timed start gives it a dash */
static s32 start_dash(const Car *car) {
    s32 top = car_types[car->engine_type].top_revs, near;
    if (car->revs >= top || car->revs <= 0) return 0;
    near = ONE - size_of(fixed_div(car->revs, top) * -3 + 0x2400);     /* best at three quarters */
    return fixed_mul(TIME(60), fixed_mul(car->throttle, near < 0 ? 0 : near));
}
static void hover_forces(Car *car) {
    const CarType *t = &car_types[car->engine_type]; Body *b = car_body; const Controls *c = &b->controls;
    s32 stop = fixed_div(fixed_mul(car->brake, t->brake_force), t->wheel_size), heavy = car_types[car->type].resized_force;
    b->wheel_speed = car->speed; b->wheel_slip = 0;
    if (car->holding == ROLL_FREE) {
        car->revs += fixed_div(fixed_mul(engine_force(car, car->throttle), time_step), t->engine_mass);
        car->gear = 1; set_drive(0, stop, stop);
    } else {
        if (c->reverse) { if (car->speed > 0) car->gear = 0; }
        else if (car->speed < 0) car->gear = c->throttle ? 1 : 0;
        else gear_choose(car);
        set_drive(wheel_force(car, car->throttle), stop, stop);
    }
    if (car->holding == ROLL) { if (!c->engine_on) car->holding = ROLL_FREE; }
    else if (car->holding == ROLL_FREE && c->engine_on == 1) { car->holding = ROLL; car->dash_time = (u16)start_dash(car); }
    axle_forces(car);
    b->pull_3 = 0; b->drag = b->air; b->push = b->drive_front + b->drive_rear;
    if (car->heavy_time) b->push = fixed_mul(b->push, heavy);
    car->speed += fixed_mul(time_step, fixed_div(b->push + b->drag, t->mass));
    stop = b->brake_front + b->brake_rear;
    brakes_step(car, car->heavy_time ? fixed_mul(stop, heavy) : stop, 0);
    s32 less = fixed_mul(fixed_mul(car->throttle, size_of(COS(ANGLE(car->speed, car->slide_speed)))), fixed_mul(t->slide_drag, time_step)), was = car->slide_speed;
    if (was > 0) { car->slide_speed -= less; if (car->slide_speed <= 0) car->slide_speed = 0; }
    else if (was < 0) { car->slide_speed += less; if (car->slide_speed >= 0) car->slide_speed = 0; }
    if (car->finished) { b->push = 0; car->speed = 0; } else dash_step(car);
}
void car_motion_hover(Car *car) {
    const CarType *engine = &car_types[car->engine_type], *t = &car_types[car->type]; Body *b = car_body;
    car->grip = ONE - engine->slides;
    if (!car_trick(car)) {
        b->slow_wheels = 0; b->air = air_force(car);
        car->loose_heading = 0;
        hover_forces(car); balance_step(car, 0);
        s32 want = fixed_mul(fixed_mul(fixed_mul(b->pull_1, engine->turn_rate), PER_METRE), engine->cornering);
        car->steer += fixed_mul(want - fixed_mul(car->steer, engine->turn_drag), time_step);
        if (car->finished) car->steer = 0;
        turn_to_slide(car, fixed_mul(fixed_mul(car->steer, time_step), ONE - engine->slides));
        set_speeds(car); give_speeds(car);
    }
    car_step(car);
    b->shown_lean = b->shown_nod = 0;
    body_springs(car);
    car->travel_angle = ANGLE(car->slide_speed, car->speed);
    if (lean_enabled == 1) nod_step(car, t); else car->nod = 0;
    revs_step(car, car->holding == ROLL);
    car->screech = car->wheelspin = car->skid = 0;
    front_wheels(car); slide_show_start(car); wheels_by_drift(car);
}

/* ---- leaving the track, and coming back ---- */
/* Everything about a car except its place, its lap and its items */
void car_reset(Car *car) {
    car->off_road = car->off_track = 0; car->loose_heading = 0; car->steer_next = 0;
    car->dash_time = car->resized = car->dizzy_time = car->shield_time = car->heavy_time = car->frozen_time = 0;
    car->pace = car->size = car->catch_up = car->grip = ONE;
    car->slowed = car->slipstream = car->less_drag = 0;
    car->wanted_steer = car->throttle = car->brake = car->steer = car->travel_angle = 0;
    car->speed = car->slide_speed = car->speed_x = car->speed_z = car->fall_speed = car->nose_speed = car->bank_speed = 0;
    car->gear = 1; car->holding = ROLL; car->revs = 0; car->dial_speed = car->dial_revs = car->dial_power = 0;
    car->screech = car->wheelspin = car->skid = 0; car->landing = 0; car->hit_time = 0; car->landing_force = 0;
    car->front_turn = 0; car->shown_steer = car->lean = car->side_lean = car->nod = 0;
    corner_clear((Corner *)&car->lean_spring); corner_clear((Corner *)&car->nod_spring);
    for (int i = 0; i < 4; i++) car->wheel[i].travel = car->wheel[i].push = 0;
    car->trick = 0; car->trick_time = 0; car->front_spin = car->rear_spin = 0;
    for (int i = 0; i < TIME(6); i++) car->steer_before[i] = 0;
}

enum { PLACE_SAFE = -1, PLACE_NORMAL, PLACE_BLOWN_UP, PLACE_PIT, PLACE_CLOUD, PLACE_CARRIED };
/* What the ground under a wheel does with a car */
static s32 wheel_place(const Wheel *w) {
    static const s8 places[16] = { PLACE_SAFE, 0, 0, 0, 0, PLACE_SAFE, 0, 0, 0, 0, 0, PLACE_BLOWN_UP, PLACE_CLOUD, 0, PLACE_BLOWN_UP, PLACE_CARRIED };
    if ((w->kind & 15) == GROUND_PIT) return PLACE_PIT;
    return w->state < 0 ? PLACE_NORMAL : places[w->kind & 15];
}
static s32 car_place(const Car *car) {
    s32 found = PLACE_NORMAL;
    if (car->player == -1) return wheel_place(&car->wheel[0]);
    for (int i = 0; i < 4; i++) { s32 p = wheel_place(&car->wheel[i]); if (p > 0) return p; if (p == PLACE_SAFE) found = p; }
    return found;
}
static void put_down(Car *car) { guide_find(car); car_reset(car); }

/* Did the car fall off or get stuck? If so, brings it back after a while */
void car_places(Car *car) {
    if (!car->stuck_time) {
        s32 place = car_place(car);
        if (place > 0) { car_stuck(car, place); return; }
        if (place == PLACE_SAFE) car->rescue_distance = car->distance;
        if (rough_distance(car_body->old_x - car->draw_x, car_body->old_z - car->draw_z, car_body->old_y - car->draw_y) >= 300 / PER_SECOND) { car->still_time = 0; return; }
        if (++car->still_time > TIME(30)) car->still_time = TIME(30);
        if (car->still_time > 5 && car_body->hit) car_stuck(car, PLACE_CARRIED);
        return;
    }
    car->stuck_time--;
    if (car->stuck_how != PLACE_CARRIED) {
        if (car->stuck_time != TIME(30)) return;
        car_rescue(car); put_down(car);
        car->draw_y += 200; car->y += fixed_mul(200, TO_CAR);
        car_dash(car);
        s32 n = effect_new(EFFECT_PUFF);
        if (n != -1) effect_start(&effects[n], CAR_DRAWN(car), -1);
    } else if (car->stuck_time >= TIME(30)) {
        car->x += car->speed_x; car->z += car->speed_z; car->y += car->fall_speed;
        car->nose += car->nose_speed; car->bank += car->bank_speed; car->heading += car->steer;
        car->shadow_x = car->draw_x = fixed_mul(car->x, TO_TRACK); car->shadow_z = car->draw_z = fixed_mul(car->z, TO_TRACK);
        car->ground_y = car->draw_y = fixed_mul(car->y, TO_TRACK);
        car->shadow_nose = car->draw_nose = car->nose; car->shadow_bank = car->draw_bank = car->bank; car->shadow_heading = car->drift = car->heading;
        if (car->stuck_time == TIME(30)) {
            put_down(car);
            rotation_axes(&car->forward_x, &car->right_x, &car->up_x, car->nose, car->bank, car->heading);
            wheels_by_drift(car); car_dash(car);
        }
    }
}
