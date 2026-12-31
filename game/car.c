/* The car's body, engine and gears */
#include "game.h"
#define TO_CAR 0x28f5c                       /* track units to car units: 40.96 */
#define TO_TRACK 100                         /* and back: 100 / 4096 */
#define GEAR_MARGIN 0x8e4
#define HARD_LANDING 0x2c75

void spring_step(const SpringType *t, Spring *s, s32 force) {
    s32 square = fixed_mul(s->at, s->at);
    s->pull = -fixed_mul(t->damping, s->speed) - fixed_mul(t->drag, s->at < 0 ? -square : square);
    s->speed += fixed_mul(fixed_mul(s->pull + force, time_step), t->rate);
    s->at += fixed_mul(s->speed, time_step);
    if (s->at > t->limit) { s->at = t->limit; s->speed = 0; }
    else if (s->at < -t->limit) { s->at = -t->limit; s->speed = 0; }
}

/* The direction part of the way from one angle to another, the short way round */
s32 turn_toward(s32 from, s32 to, s32 amount) {
    s32 d = to - from;
    if (d > 2048) d -= 4096; else if (d < -2048) d += 4096;
    return ((d * amount >> 12) + from) & 4095;
}

s32 angle_difference(s32 a, s32 b) {
    a = wrap_angle(a); b = wrap_angle(b);
    if (a - b > 2048) b += 4096;
    if (b - a > 2048) a += 4096;
    return a - b;
}

s32 engine_force(Car *car, s32 throttle) {
    const CarType *t = &car_types[car->engine_type];
    s32 force = fixed_mul(curve_at(&t->engine_curve, car->revs), throttle) - fixed_mul(car->revs, t->engine_drag);
    return car->boosting ? fixed_mul(force, car->boost) : force;
}

s32 wheel_force(Car *car, s32 throttle) {
    s32 force = fixed_mul(engine_force(car, throttle), car_types[car->engine_type].gear_force[car->gear]);
    return car->gear ? force : -force;                        /* gear 0 is reverse */
}

void gear_choose(Car *car) {
    const CarType *t = &car_types[car->engine_type];
    if (car->speed < 0) car->gear = 0;
    else if (car->speed < t->box.gear_speed[1] + GEAR_MARGIN) car->gear = 1;
    else if (car->gear >= 2 && car->speed < t->box.gear_speed[car->gear - 1] - GEAR_MARGIN) car->gear--;
    else if (car->gear < t->box.gears && car->speed > t->box.gear_speed[car->gear] + GEAR_MARGIN) car->gear++;
}

/* How much higher or lower each corner is when the car leans */
static void tilt(const Car *car, s32 pitch, s32 roll, s32 drop[4]) {
    const CarType *t = &car_types[car->type];
    s32 front = fixed_mul(pitch, car->size * t->front >> 12), rear = fixed_mul(pitch, car->size * t->rear >> 12);
    s32 side = fixed_mul(roll, (car->size * t->width >> 12) / 2);
    drop[0] = front - side; drop[1] = front + side; drop[2] = -rear - side; drop[3] = -rear + side;
}
void tilt_wheels(Car *car) {
    s32 drop[4];
    tilt(car, car->pitch, car->roll, drop);
    for (int i = 0; i < 4; i++) car->wheel[i].drop = (s16)drop[i];
}
void tilt_body(Car *car) { tilt(car, body->pitch, body->roll, body->corner); }

void wheels_by_heading(Car *car) { place_wheels(car, car->heading); }
void wheels_by_drift(Car *car) { tilt_wheels(car); place_wheels(car, car->drift + car->lean); }

void wheel_ground(Car *car, Wheel *w, s32 y, s32 *ground, s32 *bridge) {
    *ground = find_floor(fixed_mul(w->x + car->x, TO_TRACK), fixed_mul(w->z + car->z, TO_TRACK), y, &w->kind, bridge);
}

/* Lifts the car out of the ground where a wheel is below it. Returns one bit for each wheel in the air. */
s32 car_on_ground(Car *car, s32 body_y) {
    const CarType *t = &car_types[car->type];
    s32 at[4], y[4], ground[4], bridge[4], lift = 0, touching = 0, in_air = 0;
    wheels_by_heading(car);
    for (int i = 0; i < 4; i++) { at[i] = car->wheel[i].drop + car->y; y[i] = fixed_mul(at[i], TO_TRACK); }
    for (int i = 0; i < 4; i++) wheel_ground(car, &car->wheel[i], y[i], &ground[i], &bridge[i]);
    s32 radius = fixed_mul(car->resized ? fixed_mul(car->size, t->height) : t->height, TO_TRACK);

    for (int i = 0; i < 4; i++) {
        /* a bridge overhead pushes the car down */
        if (bridge[i] == NO_GROUND || bridge[i] >= y[i] + lift + radius) continue;
        lift = bridge[i] - radius - y[i]; touching = 1;
    }
    if (touching) {
        if (car->player == 0 && car->fall_speed >= HARD_LANDING) {
            car->landing = 5; car->landing_force = fixed_mul(car->fall_speed, 41);
            play_sound(32);
        }
        for (int i = 0; i < 4; i++) at[i] = fixed_mul(y[i] + lift, TO_CAR);
        car->y += fixed_mul(lift, TO_CAR);
        if (car->fall_speed > 0) { car->fall_speed = 0; body->speed_y = 0; }
    }
    for (int i = 0; i < 4; i++) {
        contact_update(car, &car->wheel[i], body->corner[i] + body_y, ground[i], at[i]);
        if (car->wheel[i].state > 0) in_air |= 1 << i;
    }
    return in_air;
}

void car_move(Car *car, s32 heading) {
    car->x += fixed_mul(motion->speed_x, time_step);
    car->z += fixed_mul(motion->speed_z, time_step);
    car->y += fixed_mul(motion->speed_y, time_step);
    s32 off = angle_difference(car->heading, heading);
    if (!car->loose_heading && (off < -512 || off > 512)) { car->heading = heading; return; }
    s32 h = car->heading + fixed_mul(motion->turn_speed, time_step);
    if (h >= 4096) h -= 4096;
    if (h <= -4096) h += 4096;
    car->heading = h;
}

static void turn_full(s32 *angle) {
    if (*angle >= 4096) *angle -= 4096;
    if (*angle <= -4096) *angle += 4096;
}

static void place_note(Place *p, const Car *car) {
    p->x = car->x; p->z = car->z; p->y = car->y; p->heading = car->heading;
    for (int i = 0; i < 4; i++) p->wheel[i] = car->wheel[i].height;
}

/* Moves the car one step. When a wheel leaves the ground, halves the step three times to get as far as it can go.
   Returns the wheels in the way, one bit each. */
s32 car_try_step(Car *car) {
    car->x += body->step_x; car->z += body->step_z; car->y += body->step_y; car->heading += body->step_heading;
    turn_full(&car->heading);
    s32 wheels = car_on_ground(car, body->body_height + body->step_body);
    if (wheels == 0) return 0;
    for (int i = 0; i < 3; i++) {
        body->step_x /= 2; body->step_z /= 2; body->step_y /= 2; body->step_heading /= 2;
        car->x = body->free.x + body->step_x; car->z = body->free.z + body->step_z;
        car->y = body->free.y + body->step_y; car->heading = body->free.heading + body->step_heading;
        body->step_body /= 2;
        body->body_height = body->free.body_height + body->step_body;
        s32 now = car_on_ground(car, body->body_height);
        if (now) wheels = now;
        else { place_note(&body->free, car); body->free.body_height = body->body_height; }
    }
    car->x = body->free.x; car->z = body->free.z; car->y = body->free.y; car->heading = body->free.heading;
    for (int i = 0; i < 4; i++) car->wheel[i].height = body->free.wheel[i];
    return wheels;
}

void car_step(Car *car) {
    place_note(&body->free, car);
    body->body_height = body->free.body_height = fixed_mul(car->ground_y, TO_CAR);
    tilt_body(car);
    s32 rise = fixed_mul(car->speed, body->pitch); rise = fixed_mul(car->slide_speed, body->roll) + rise;
    s32 step = car->resized && car->size < ONE ? fixed_mul(time_step, car->size) : time_step;     /* a shrunk car is slower */
    body->step_x = fixed_mul(body->speed_x, step); body->step_z = fixed_mul(body->speed_z, step);
    body->step_y = fixed_mul(body->speed_y, step); body->step_body = fixed_mul(rise, step);
    body->step_heading = fixed_mul(body->turn_speed, time_step);
    s32 wheels = car_try_step(car) & 0xff;
    if (wheels == 0) { car->landing_force = 0; body->hit = 0; return; }
    body->hit = 1;
    car->landing = (u8)landing_kind[wheels];
    if (wheels == 15) car_stuck(car, 1);
    else if (wheels != 6 && wheels != 9) car_bounce(car, wheels);
}

/* Opponents: goes on to the next guide point when the last one is passed, and brakes in time for a corner */
void car_follow_guides(Car *car, s32 set_target) {
    const GuideList *list = guides->path[car->path];
    if (car->next_guide == list->count && car->distance < track_path->part[track_path->count - 1].end / 2) {
        car->next_guide = 0;                                /* a new lap */
        guide_choose(car);
    }
    if (car->next_guide < list->count) {
        const Guide *g = &list->point[car->next_guide];
        if (car->distance >= g->distance) {
            if (set_target) { car->nose = g->nose; car->bank = g->bank; }
            car->steer = 0; car->next_guide++; car->heading = g->heading;
            guide_choose(car);
        }
    }
    if (car->can_brake && car->speed > car->corner_speed) {
        s32 room = fixed_div(fixed_mul(car->speed, car->speed) - fixed_mul(car->corner_speed, car->corner_speed), car->brake_force * 2);
        if (room >= fixed_mul(list->point[car->next_guide].distance - car->distance, TO_CAR))
            car->pedal = car->pedal == 0 ? PEDAL_BRAKE : PEDAL_BRAKE_HARD;
    }
}

/* How the body leans in corners and nods when braking */
void car_lean(Car *car) {
    const CarType *t = &car_types[car->type];
    s32 pull = fixed_mul(car->grip, fixed_mul(car->steer, car->speed));
    if (car->type == 4 || car->type == 5) {
        s32 v = car->draw_bank + fixed_mul((-pull / 32 - car->draw_bank) * 2, time_step);
        car->draw_bank = v > t->lean_limit ? t->lean_limit : v < -t->lean_limit ? -t->lean_limit : v;
    }
    if (lean_enabled != 1) car->nod = car->side_lean = 0;
    else {
        if (car->loose_heading) car->nod = car->side_lean = 0;
        else { car->side_lean = fixed_mul(t->mass, pull); car->nod = motion->push; }
        spring_step(&t->lean_spring, &car->lean_spring, fixed_div(fixed_mul(t->middle_height, car->side_lean), t->width));
        car->side_lean = fixed_div(car->lean_spring.at, t->width) * 16;
        spring_step(&t->nod_spring, &car->nod_spring, fixed_div(fixed_mul(t->middle_height, car->nod), t->front + t->rear));
        s32 nod = fixed_div(car->nod_spring.at, t->front + t->rear) * 5;
        car->nod = nod > 2048 ? nod - 2048 : nod < -2048 ? nod + 2048 : 0;      /* small movements do not show */
    }
    car->front_turn = 0;
    if (car->type != 4 && !car->loose_heading && !car->stuck_time) {
        s32 slide = fixed_mul(car->slide_speed, 82);
        car->wheel[2].state = car->wheel[3].state = 0;
        car->screech = car->skid = (ONE - car->grip) / 4 + (slide < 0 ? -slide : slide); car->wheelspin = 0;
    } else {
        car->wheel[2].state = car->wheel[3].state = -1;
        car->screech = car->wheelspin = car->skid = 0;
    }
}

/* Works out where the car is drawn; it follows the real position a little late */
void car_show(Car *car) {
    car->draw_x = fixed_mul(car->x, TO_TRACK); car->draw_z = fixed_mul(car->z, TO_TRACK); car->draw_y = fixed_mul(car->y, TO_TRACK);
    car->draw_nose = car->nose;
    if (car->type != 4 && car->type != 5) car->draw_bank += fixed_mul((car->bank - car->draw_bank) * 4, time_step);
    car->drift += fixed_mul(angle_difference(car->heading, car->drift), time_step) * 8;
    turn_full(&car->drift);
    car->shown_steer += fixed_mul(car->steer / 8 - car->shown_steer, time_step) * 8;
    if (car->type == 4) car->grip -= ONE;
    car_slide_show(car);
    if (car->type == 4) car->grip += ONE;
}

/* One step of driving */
void car_drive(Car *car) {
    const CarType *engine = &car_types[car->engine_type], *t = &car_types[car->type];
    car_forces(car, 0);
    car_step(car);
    motion->shown_lean = fixed_div(fixed_mul(t->middle_height, fixed_mul(car->grip, fixed_mul(car->steer, car->speed))), t->width);
    motion->shown_nod = fixed_div(fixed_mul(t->middle_height, fixed_div(motion->push, engine->mass)), t->front + t->rear);
    body_springs(car);
    car_lean(car);
    car_show(car);
    wheels_by_drift(car);
}

static s32 size_of(s32 a) { return a < 0 ? -a : a; }
static s32 length_of(s32 a, s32 b) { a = size_of(a); b = size_of(b); return a + b - ((a < b ? a : b) >> 1); }   /* roughly */
#define SIN(a) sine[(a) & 4095]
#define COS(a) sine[((a) + 1024) & 4095]

/* Opponents: how fast the car can take the next corner */
void guide_choose(Car *car) {
    const GuideList *list = guides->path[car->path];
    const CarType *t = &car_types[car->engine_type];
    car->pedal = car->can_brake;
    car->corner_speed_now = car->corner_speed;
    car->can_brake = car->next_guide != list->count ? (s8)list->point[car->next_guide].pedal : 0;
    if (car->can_brake == 0) car->corner_speed = t->top_speed;
    else if (car->can_brake == PEDAL_SLOW || car->can_brake == PEDAL_SLIDE) {
        s32 hold = fixed_mul(ground_hold, t->cornering), n = car->next_guide;
        if (car->can_brake == PEDAL_SLIDE) hold = fixed_mul(5120, hold);
        while (n >= list->count) n -= list->count;
        car->corner_speed = fixed_mul(square_root(size_of(fixed_mul(list->point[n].bend, hold))), car->cornering);
        if (car->corner_speed > t->top_speed) car->corner_speed = t->top_speed;
    }
}

/* Opponents: turns toward the next guide point */
static void guide_steer(Car *car) {
    const GuideList *list = guides->path[car->path];
    s32 n = car->next_guide, square = 0;
    while (n >= list->count) n -= list->count;
    s32 dx = fixed_mul(list->point[n].x, TO_CAR) - car->x, dz = fixed_mul(list->point[n].z, TO_CAR) - car->z;
    int arc = car->pedal == PEDAL_SLOW || car->pedal == PEDAL_SLIDE || car->pedal == PEDAL_BRAKE_HARD;
    if (arc) { square = fixed_mul(dz, dz) + fixed_mul(dx, dx); if (square < 0x10000) arc = 0; }
    if (arc) {                                              /* the circle that goes through the point */
        s32 side = fixed_mul(COS(car->heading), dx) - fixed_mul(-SIN(car->heading), dz);
        car->steer = fixed_mul(fixed_div(fixed_mul(side, car->speed), square), 652) * -2;
    } else {
        s32 want = fixed_mul(0xa000, angle_difference(ANGLE(-dx, dz), car->heading));
        car->steer += fixed_mul(want - fixed_mul(0x5000, car->steer), time_step);
    }
    motion->turn_speed = car->dizzy_time && (car->dizzy_time > TIME(285) || car->dizzy_time < TIME(15)) ? -car->steer : car->steer;
}

/* The force of the engine or the brakes of an opponent's car */
static s32 guide_force(Car *car) {
    const CarType *engine = &car_types[car->engine_type], *t = &car_types[car->type];
    s32 force = 0;
    if (car->pedal == PEDAL_SLIDE && car->speed < engine->top_speed / 3) car->pedal = PEDAL_SLOW;
    if (car->pedal >= PEDAL_GO && car->pedal <= PEDAL_BRAKE_HARD && car->pedal != PEDAL_SLIDE) {
        s32 limit = car->pedal == PEDAL_SLOW ? car->corner_speed_now : car->corner_speed;
        if (car->pedal != PEDAL_GO && car->speed > limit) force = -fixed_mul(car->brake_force, engine->mass);
        else {
            force = fixed_mul(car->power, wheel_force(car, ONE));
            if (force > engine->top_force) force = engine->top_force;
        }
    }
    if (car->slowed) force -= fixed_mul(engine->top_force, car->slowed);
    if (car->heavy_time) force = fixed_mul(force, t->resized_force);
    return force - fixed_mul(fixed_mul(engine->mass, slope_pull), car->pitch);
}

/* Works out the speed and turning of an opponent's car for this step */
void car_forces(Car *car, s32 set_target) {
    const CarType *engine = &car_types[car->engine_type], *t = &car_types[car->type];
    if (car_trick(car) || car->finished) return;
    s32 fixed_speed = mode_below_3() ? car_types[0].top_speed * 3 / 4 : 0;
    car_follow_guides(car, set_target);
    car->throttle = ONE;
    int driving = !car->loose_heading && !car->frozen_time;
    if (fixed_speed) car->speed = fixed_speed;
    else {
        s32 force = driving ? guide_force(car) : 0;
        s32 drag = -fixed_mul(car->speed, fixed_mul(car->speed, engine->air_drag));
        if (car->heavy_time) drag = fixed_mul(drag, t->resized_force);
        motion->push = force + drag;
        car->speed += fixed_mul(fixed_div(force + drag, engine->mass), time_step);
        if (car->dash_time) {
            s32 dash = time_step * 45520 >> 12;
            car->speed += car->heavy_time ? fixed_mul(dash, t->resized_force) : dash;
            if (car->speed > engine->top_speed) car->speed = engine->top_speed;
        }
        if (car->speed < 0) car->speed = 0;
    }
    if (driving) {
        gear_choose(car);
        car->revs = size_of(fixed_div(fixed_mul(engine->gear_ratio[car->gear], car->speed), fixed_mul(25736, engine->wheel_size)));   /* 2 pi */
        if (car->revs >= engine->top_revs) car->revs = engine->top_revs - 1;
    }
    if (car->slide_speed > 0) {
        car->slide_speed -= fixed_mul(engine->slide_drag, time_step);
        if (car->slide_speed < 0) car->slide_speed = 0;
    } else if (car->slide_speed < 0) {
        car->slide_speed += fixed_mul(engine->slide_drag, time_step);
        if (car->slide_speed > 0) car->slide_speed = 0;
    }
    if (car->pedal == PEDAL_SLIDE) {
        car->grip -= fixed_mul(engine->grip_loss, time_step);
        if (car->grip < 3072) car->grip = 3072;
    } else if (car->grip != ONE) {
        car->grip += fixed_mul(engine->grip_gain, time_step);
        if (car->grip > ONE) car->grip = ONE;
    }
    if (driving) guide_steer(car); else motion->turn_speed = 0;
    if (car->grip != ONE) {                                 /* part of the turn becomes sliding */
        s32 a = fixed_mul(ONE - car->grip, fixed_mul(motion->turn_speed, time_step)), s = SIN(a), c = COS(a);
        s32 slide = fixed_mul(s, car->speed) + fixed_mul(c, car->slide_speed);
        car->speed = fixed_mul(c, car->speed) - fixed_mul(s, car->slide_speed);
        car->slide_speed = slide;
    }
    car->wanted_steer = 0;
    motion->speed_x = car->speed_x = fixed_mul(car->right_x, car->slide_speed) + fixed_mul(car->forward_x, car->speed);
    motion->speed_z = car->speed_z = fixed_mul(car->right_z, car->slide_speed) + fixed_mul(car->forward_z, car->speed);
    motion->speed_y = car->fall_speed;
#ifdef GP_R
    motion->rolled = (s16)fixed_mul(car->speed, time_step);
#endif
}

/* The car hit a wall with some of its wheels: it keeps only its speed along the wall and is pushed off */
#ifdef GP_R
/* Turned about its front or rear axle by hitting a wall: another turn the same way adds up */
static void bounce_turn(Car *car, s32 off, s32 length) {
    s32 more = fixed_div(off, fixed_mul(25736, length));
    if ((car->steer > 0 && more < 0) || (car->steer < 0 && more > 0)) car->steer = more; else car->steer += more;
}
#define PUSH(a) ((a) / 2)
#else
#define PUSH(a) (a)
#endif
void car_bounce(Car *car, s32 wheels) {
    static const struct { s16 forward, side, turn; } push[16] = {
        { 0, 0, 0 }, { -ONE, ONE, -56 }, { -ONE, -ONE, 56 }, { -ONE, 0, 0 }, { ONE, ONE, 56 }, { 0, ONE, 0 }, { 0, 0, 0 }, { -ONE, ONE, -56 },
        { ONE, -ONE, -56 }, { 0, 0, 0 }, { 0, -ONE, 0 }, { -ONE, -ONE, 56 }, { ONE, 0, 0 }, { ONE, ONE, 56 }, { ONE, -ONE, -56 }, { 0, 0, 0 } };
    s32 wall, bend, old_x = car->speed_x, old_z = car->speed_z;
    if (car->astray == 3) wall = hit_direction[wheels] + car->heading;
    else path_direction(track_path, car->across, car->distance, &wall, &bend);
    s32 along_x = -SIN(wall), along_z = COS(wall);
    s32 strength = fixed_mul(164, length_of(old_x, old_z));
    strength = strength > ONE ? ONE : strength < 512 ? 512 : strength;
#ifdef GP_R
    s32 out = fixed_mul(along_x, old_z) - fixed_mul(along_z, old_x);
    if ((car->across > 0 && out > 0) || (car->across < 0 && out < 0)) car->landing_force = 1;       /* already going away from the wall */
    else {
#endif
    s32 along = fixed_mul(old_z, along_z) + fixed_mul(old_x, along_x);
    if (wheels == 3) along = fixed_mul(along, 2048); else if (wheels == 12) along = 0;
    car->speed_x = fixed_mul(along, along_x); car->speed_z = fixed_mul(along, along_z);
    s32 force = fixed_mul(length_of(old_x - car->speed_x, old_z - car->speed_z), 41);
    car->landing_force = force > ONE ? ONE : force <= 0 ? 1 : force;
#ifdef GP_R
    }
#endif
    if (car->hit_time < TIME(18)) car->hit_time = TIME(30);
#ifdef GP_R
    s32 back = (fixed_mul(car->right_z, car->speed_z - old_z) + fixed_mul(car->right_x, car->speed_x - old_x)) / 16;       /* part of the force comes back */
    car->speed_x += fixed_mul(back, car->right_x); car->speed_z += fixed_mul(back, car->right_z);
    if (wheels == 1 || wheels == 2 || wheels == 7 || wheels == 11) bounce_turn(car, -back, car_types[car->type].front);
    else if (wheels == 4 || wheels == 8 || wheels == 13 || wheels == 14) bounce_turn(car, back, car_types[car->type].rear);
#endif
    s32 forward = PUSH(push[wheels].forward), side = PUSH(push[wheels].side), turn = PUSH(push[wheels].turn);
    s32 off = angle_difference(wall, car->heading);
    if (off > -682 && off < 682) turn = fixed_mul(off * 4, time_step);          /* within 60 degrees: turns along the wall */
    forward = fixed_mul(forward, strength); side = fixed_mul(side, strength); turn = fixed_mul(turn, strength);
    body->step_x = fixed_mul(car->right_x, side) + fixed_mul(car->forward_x, forward);
    body->step_z = fixed_mul(car->right_z, side) + fixed_mul(car->forward_z, forward);
    body->step_y = body->step_body = 0; body->step_heading = turn;
    if (wheels != 6 && wheels != 9 && wheels != 15) car_try_step(car);
}

/* When the car slides, it is drawn turned further than it goes */
void car_slide_show(Car *car) {
    if (car->trick == 2) { car->lean += 8192 / PER_SECOND; return; }
#ifdef GP_R
    car->lean = 0;
#else
    s32 slide = (car_types[car->type].slide_show * (ONE - car->grip) >> 12) * car->shown_steer >> 12;
    car->lean += fixed_mul((slide - car->lean) * 4, time_step);
#endif
}

/* A trick or accident that is going on. Returns 0 when there is none. */
s32 car_trick(Car *car) {
    if (car->trick_time == 0) return 0;
    if (car->trick == 1) trick_knocked(car); else if (car->trick == 2) trick_spin(car); else if (car->trick == 3) trick_blown(car);
    if (--car->trick_time == 0) car->trick = 0;
    return 1;
}

static void speed_clamp(s32 *v, s32 limit) { if (*v > limit) *v = limit; else if (*v < -limit) *v = -limit; }
static void lean_step(s32 *angle, s32 *speed, s32 force, s32 rate) {
    *speed += fixed_mul(fixed_mul(force, rate), body_time_step);
    *angle += fixed_mul(*speed, body_time_step);
    if (*angle < -512) { *angle = -512; *speed = 0; } else if (*angle > 512) { *angle = 512; *speed = 0; }
}

/* The car's weight on its four springs: height, nose up or down, and lean */
void body_springs(Car *car) {
    const CarType *t = &car_types[car->type];
    s32 height[4], force[4]; int low = 0;
    for (int i = 0; i < 4; i++) {
        height[i] = fixed_mul(car->wheel[i].drop + car->y - car->wheel[i].height, car->up_y);
        if (height[i] < t->lowest) low |= 1 << i;
    }
    for (int i = 0; i < 4; i++) if (low >> i & 1) {
        s32 up = t->lowest - height[i];
        car->y += up;
        for (int k = 0; k < 4; k++) height[k] += up;
    }
    if (low) {                                              /* on the ground: may only fall as fast as the slope goes down */
        s32 along = fixed_mul(car->fall_speed, spring_body->pitch) + fixed_mul(car->speed_x, spring_body->forward_x) + fixed_mul(car->speed_z, spring_body->forward_z);
        s32 across = fixed_mul(car->fall_speed, spring_body->roll) + fixed_mul(car->speed_x, spring_body->right_x) + fixed_mul(car->speed_z, spring_body->right_z);
        s32 fall = fixed_mul(across, spring_body->roll) + fixed_mul(along, spring_body->pitch);
        if (fall > 0) fall = 0;
        if (car->fall_speed < fall) car->fall_speed = fall;
    }
    springs_at_stop = 0;
    s32 nod = spring_body->shown_nod /= 2, lean = spring_body->shown_lean /= 2;
    for (int i = 0; i < 4; i++) force[i] = car->wheel[i].push = suspension_force(car, &car->wheel[i], height[i]) + gravity / 4;
    force[0] += nod + lean; force[1] += nod - lean; force[2] += lean - nod; force[3] -= nod + lean;
    lean_step(&car->nose, &car->nose_speed, force[0] + force[1] - force[2] - force[3], t->nose_rate);
    if (car->type != 5 && car->type != 4) lean_step(&car->bank, &car->bank_speed, force[0] + force[2] - force[1] - force[3], t->bank_rate);
    if (!car->loose_heading) {
        if (springs_at_stop == 4) {                         /* all wheels off the ground */
            car->loose_heading = 1;
            speed_clamp(&car->steer, 256); speed_clamp(&car->nose_speed, 128); speed_clamp(&car->bank_speed, 128);
        }
    } else if (springs_at_stop < 4) {
        if (car->player == 0 && car->type != 4) play_sound(0x29);
        car->loose_heading = 0;
    }
    rotation_axes(&car->forward_x, &car->right_x, &car->up_x, car->nose, car->bank, car->heading);
    s32 push = fixed_mul(force[0] + force[1] + force[2] + force[3], body_time_step);
    car->speed_x += fixed_mul(push, car->up_x); car->speed_z += fixed_mul(push, car->up_z);
    car->fall_speed += fixed_mul(push, car->up_y); car->fall_speed -= fixed_mul(gravity, body_time_step);
    car->y += fixed_mul(car->fall_speed, body_time_step);
    if (spring_body->hit) {
        car->speed = fixed_mul(car->pitch, car->fall_speed) + fixed_mul(car->forward_x, car->speed_x) + fixed_mul(car->forward_z, car->speed_z);
        car->slide_speed = fixed_mul(car->roll, car->fall_speed) + fixed_mul(car->right_x, car->speed_x) + fixed_mul(car->right_z, car->speed_z);
    }
}

/* The first guide point after the place where the car has to be put back */
s32 guide_ahead(const Car *car) {
    const GuideList *list = guides->path[car->rescue_path];
    s32 length = track_path->part[track_path->count - 1].end, at = car->rescue_distance;
    while (at < 0) at += length;
    while (at >= length) at -= length;
    for (s32 i = 0; i < list->count; i++) if (at < list->point[i].distance) return i;
    return 0;
}

/* The car is stuck, fell in a pit or was hit; in the end (4) it is carried back to the road in 42 steps */
void car_stuck(Car *car, s32 how) {
    static const u8 sound[4] = { 0, 0x24, 0x13, 0x57 };
    car->stuck_how = (u8)how;
    if (how < 1 || how > 4) return;
    if (how == 1 || how == 3) {
        s32 n = effect_new(how == 1 ? 5 : 7);
        if (n != -1) effect_start(&effects[n], CAR_DRAWN(car), -1);
    }
    if (how < 4 && car->player == 0) play_sound(sound[how]);
    if (how == 2) car->speed_x = car->speed_z = car->fall_speed = 0;
    if (how == 4) {
        const Guide *g = &guides->path[car->rescue_path]->point[guide_ahead(car)];
        car->speed_x = (fixed_mul(g->x, TO_CAR) - car->x) / TIME(42); car->speed_z = (fixed_mul(g->z, TO_CAR) - car->z) / TIME(42);
        car->fall_speed = (fixed_mul(g->y, TO_CAR) + car_types[car->type].ride_height - car->y) / TIME(42);
        car->nose_speed = angle_difference(g->nose, car->nose) / TIME(42); car->bank_speed = angle_difference(g->bank, car->bank) / TIME(42);
        car->steer = angle_difference(g->heading, car->heading) / TIME(42);
        car->lean = car->speed = car->slide_speed = 0; car->grip = ONE;
    }
    car->stuck_time = TIME(72);
}

/* Opponents that left the road are moved back along it */
void car_push_along(Car *car, s32 direction) {
    s32 x = fixed_mul(COS(direction) * 30, time_step), z = fixed_mul(SIN(direction) * 30, time_step);
    s32 turn = fixed_mul(angle_difference(direction, car->heading) * 15, time_step);
    if (car->across >= 0) { car->x -= x; car->z -= z; } else { car->x += x; car->z += z; }
    car->heading += turn; car->drift += turn;
    car->speed = fixed_mul(car->speed, 3600); car->slide_speed = fixed_mul(car->slide_speed, 3600);
    car->draw_x = fixed_mul(car->x, TO_TRACK); car->draw_z = fixed_mul(car->z, TO_TRACK);
}

void car_dash(Car *car) {
    if (car->player == 0) play_sound(0x22);
    car->dash_time = TIME(60);
}

/* Puts the car on a guide point, standing still */
void car_put_back(Car *car, s32 guide) {
    const Guide *g = &guides->path[car->rescue_path]->point[guide];
    car->nose = car->draw_nose = car->shadow_nose = g->nose;
    car->bank = car->draw_bank = car->shadow_bank = g->bank;
    car->heading = car->drift = car->shadow_heading = g->heading;
    car->draw_x = car->shadow_x = g->x; car->draw_z = car->shadow_z = g->z; car->draw_y = car->ground_y = g->y;
    car->x = fixed_mul(g->x, TO_CAR); car->z = fixed_mul(g->z, TO_CAR); car->y = fixed_mul(g->y, TO_CAR);
    car->across = g->across; car->distance = g->distance;
    car->steer = car->nose_speed = car->bank_speed = car->speed = car->slide_speed = 0; car->grip = ONE;
    rotation_axes(&car->forward_x, &car->right_x, &car->up_x, car->nose, car->bank, car->heading);
    wheels_by_drift(car);
}
void car_rescue(Car *car) { car_put_back(car, guide_ahead(car)); }

static void lean_limit(s32 *a) { if (*a > 512) *a = 512; else if (*a < -512) *a = -512; }

/* One step of an opponent far from the player: follows the guide points and the height of the road, without real springs */
void car_guided(Car *car) {
    const CarType *t = &car_types[car->type];
    const GuideList *list = guides->path[car->path];
    s32 direction, bend, before_y = car->draw_y;
    path_direction(track_path, car->across, car->distance, &direction, &bend);
    car_forces(car, 1);
    if (car->loose_heading) car->fall_speed -= fixed_mul(gravity, time_step);
    else car->fall_speed = fixed_mul(car->roll, car->slide_speed) + fixed_mul(car->pitch, car->speed);
    motion->speed_y = car->fall_speed;
    car_move(car, direction);
    car_show(car);
    if (car->astray == 3 && !car->loose_heading) {
        if (++car->off_track >= 8) { car_rescue(car); car->stuck_time = TIME(30); car->off_track = 0; car_dash(car); }
        else car_push_along(car, direction);
    } else car->off_track = 0;

    s32 ride = fixed_mul(t->ride_height, TO_TRACK);
    s32 ground = floor_below(car->draw_x, car->draw_z, car->draw_y + 300, &car->wheel[0].kind);
    if (ground == NO_GROUND) {
        if (car->hit_time < TIME(18)) {
            car->hit_time = TIME(30); car->landing = 5;
            car->landing_force = fixed_mul(car->speed, 41);
            if (car->landing_force > ONE) car->landing_force = ONE;
            if (car->player == 0) play_sound(0x43);
        }
        if (++car->off_road >= 4) { car_rescue(car); car->stuck_time = TIME(30); car->off_road = 0; }
        else car_push_along(car, direction);
        ground = car->draw_y - ride;
    } else {
        car->landing_force = 0;
        if (car->off_road) car->off_road--;
    }
    car->shadow_x = car->draw_x; car->shadow_z = car->draw_z; car->shadow_bank = car->draw_bank; car->shadow_heading = car->drift;
    s32 moved = fixed_mul(car->speed, time_step);
    if (moved >= 12300 / PER_SECOND) car->shadow_nose = ANGLE(fixed_mul(ground - car->ground_y, TO_CAR), moved); else moved = 0;
    car->ground_y = ground;

    if (!car->loose_heading) {
        if (ground + ride + 50 < car->draw_y) {             /* the road falls away: flies */
            car->loose_heading = 1; car->nose_speed = car->bank_speed = 0;
            if (car->fall_speed > 40141) car->fall_speed = 40141;
        } else { car->draw_y = ground + ride; car->y = fixed_mul(car->draw_y, TO_CAR); }
    } else if (ground + ride >= car->draw_y) {              /* lands */
        car->loose_heading = 0; car->draw_y = ground + ride; car->y = fixed_mul(car->draw_y, TO_CAR);
        if (car->nose_speed) {
            s32 n = car->next_guide + list->count - 1;
            while (n >= list->count) n -= list->count;
            car->nose = car->nose_speed = car->bank_speed = 0; car->bank = list->point[n].bank;
        }
    }
    if ((!car->loose_heading || car->nose_speed == 0) && moved) car->nose = ANGLE(fixed_mul(car->draw_y - before_y, TO_CAR), moved);
    if (car->loose_heading) {
        car->nose += fixed_mul(car->nose_speed, time_step); lean_limit(&car->nose);
        car->bank += fixed_mul(car->bank_speed, time_step); lean_limit(&car->bank);
    }
    car->draw_nose += fixed_mul((car->nose - car->draw_nose) * 4, body_time_step);
    car->behind = mode_is_3() && car->slowed > 0;
    if (car->loose_heading) {
        if ((car->wheel[0].kind & 15) == GROUND_PIT) car->wheel[0].kind &= 0xf0;
        car->wheel[0].state = -1;
    } else car->wheel[0].state = 0;
    rotation_axes(&car->forward_x, &car->right_x, &car->up_x, car->nose, 0, car->heading);
    car_lean(car);
    wheels_by_drift(car);
}

static void curve_set(Curve *c, s32 count, const s32 *at, const s32 *value) { c->open_low = c->open_high = 0; c->at = at; c->value = value; c->count = (s16)count; }

void physics_setup(void) {
    const s32 tenth = 40141;                                /* 9.8 metres: the settings are in tenths of the earth's gravity */
    ground_hold = physics_settings[1] * tenth / 10; gravity = physics_settings[0] * tenth / 10;
    hold_to_gravity = fixed_div(ground_hold, gravity);
    slope_pull = physics_settings[2] * tenth / 10; physics_c8c = physics_settings[3] * tenth / 10; physics_c94 = (physics_settings[4] << 12) / 10;
    time_step = STEP_TIME;                                    /* one step, of 4096 for a second */
    curve_set(&curve_3950, curve_3950_count, curve_3950_at, curve_3950_value);
    curve_set(&curve_d440, curve_d440_count, curve_d440_at, curve_d440_value);
    curve_set(&curve_d450, curve_d440_count, curve_d450_at, curve_d450_value);
    curve_set(&curve_3930, curve_3930_count, curve_3930_at, curve_3930_value);
    curve_set(&curve_3940, curve_3940_count, curve_3940_at, curve_3940_value);
}
void corner_clear(Corner *c) { c->x = c->y = c->z = 0; }

/* ---- accidents ---- */

/* Hit from one side: landing is 1 to 9, as on a number pad */
void trick_knocked(Car *car) {
    s32 along = car->trick_time * 227600 / TIME(12), across = car->trick_time * 113800 / TIME(12), d = car->landing;
    const s32 *forward = &car->forward_x, *right = &car->right_x;
    s32 *speed = &car_body->speed_x;
#ifdef GP_R
    car_body->rolled = (s16)fixed_mul(along, time_step);
#endif
    if (d < 1 || d > 9 || d == 5) return;
    for (int i = 0; i < (car->loose_heading ? 2 : 3); i++) {
        s32 f = d <= 3 ? fixed_mul(forward[i], along) : d >= 7 ? -fixed_mul(forward[i], along) : 0;
        s32 r = d % 3 == 1 ? fixed_mul(right[i], across) : d % 3 == 0 ? -fixed_mul(right[i], across) : 0;
        speed[i] = f + r;
    }
}
static s32 slow_down(s32 v, s32 by) { return v > by ? v - by : v < -by ? v + by : 0; }
void trick_spin(Car *car) {
    s32 by = fixed_mul(0x855c, time_step);
    car->speed = slow_down(car->speed, by); car->slide_speed = slow_down(car->slide_speed, by);
#ifdef GP_R
    car_body->rolled = (s16)fixed_mul(car->speed, time_step);
#endif
    if (car->loose_heading) { car_body->speed_x = car->speed_x; car_body->speed_z = car->speed_z; car_body->speed_y = car->fall_speed; return; }
    car_body->speed_x = fixed_mul(car->right_x, car->slide_speed) + fixed_mul(car->forward_x, car->speed);
    car_body->speed_z = fixed_mul(car->right_z, car->slide_speed) + fixed_mul(car->forward_z, car->speed);
    car_body->speed_y = fixed_mul(car->roll, car->slide_speed) + fixed_mul(car->pitch, car->speed);
}
void trick_blown(Car *car) { car_body->speed_x = car_body->speed_z = 0; car_body->speed_y = car->fall_speed; }

s32 jump_speed(const Car *car, s32 height) {
    const CarType *t = &car_types[car->type];
    return square_root(fixed_mul(t->resized_force, fixed_div(height / 256 * 0x1399a, t->mass))) * 16;
}
static void jump(Car *car, s32 height) {
    if (car->fall_speed < 0) car->fall_speed = 0;
    car->fall_speed += jump_speed(car, height);
    car->y += fixed_mul(car->fall_speed, time_step);
}
void car_jump(Car *car) {
    if (car->player == 0) play_sound(0x27);
    car->loose_heading = 1;
    jump(car, 20000);
    speed_clamp(&car->steer, 256);
    car->nose_speed = car->bank_speed = 0;
}
/* Throws the car in the air; side and front say which way it turns over */
void car_blow_up(Car *car, s32 time, s32 side, s32 front, s32 height) {
    car->trick = 3; car->trick_time = (u16)time;
    if (car->loose_heading == 1) { car->speed_x = fixed_mul(car->speed_x, 3072); car->speed_z = fixed_mul(car->speed_z, 3072); }
    else {
        car->loose_heading = 1;
        car->speed = fixed_mul(car->speed, 3072); car->slide_speed = fixed_mul(car->slide_speed, 3072);
        car->speed_x = fixed_mul(car->right_x, car->slide_speed) + fixed_mul(car->forward_x, car->speed);
        car->speed_z = fixed_mul(car->right_z, car->slide_speed) + fixed_mul(car->forward_z, car->speed);
    }
    car->steer = 0;
    jump(car, height);
    car->bank_speed = side == 0 ? 0 : side > 0 ? -341 : 341;
    car->nose_speed = front == 0 ? 0 : front > 0 ? 341 : -341;
}
void car_spin(Car *car, s32 time) {
    if (car->player == 0) play_sound(0x1b);
    car->trick = 2; car->trick_time = (u16)time;
}

/* ---- special road squares ---- */
void contacts_expire(Car *car) { for (int i = 0; i < (car->player == -1 ? 1 : 4); i++) contact_expire(&car->wheel[i]); }
void contacts_use(Car *car) {
    s32 dash = 0, jumps = 0, coin = 0, x, z, across;
    for (int i = 0; i < (car->player == -1 ? 1 : 4); i++) {
        s32 a, b, c;
        contact_side(&car->wheel[i], &a, &b, &c);
        dash |= a; jumps |= b; coin |= c;
    }
    if (!dash) car->on_dash = 0;
    else if (!car->on_dash) {
        path_point(track_path, car->across, car->distance, &x, &z, &across);
        if (COS(across - car->heading) > 2048) { car->on_dash = 1; car_dash(car); }        /* only in the right direction */
    }
    if (!jumps) car->on_jump = 0; else if (!car->on_jump) { car->on_jump = 1; car_jump(car); }
    if (items_on) { if (!coin) car->on_coin = 0; else if (!car->on_coin) { car->on_coin = 1; coin_take(car); } }
}

/* ---- controls and time ---- */
void controls_read(Car *car, const Buttons *b, Controls *out) {
    s32 limit = car_types[car->engine_type].lean_limit;
    if (b->kind == 1) {                                  /* the mean of the last fifth of a second */
        car->steer_before[car->steer_next++] = (s8)-b->steer;
        while (car->steer_next >= TIME(6)) car->steer_next -= TIME(6);
        s32 sum = 0;
        for (int i = 0; i < TIME(6); i++) { s32 v = car->steer_before[i]; if (v == 1) sum += limit; else if (v == -1) sum -= limit; }
        out->steer = sum / TIME(6);
        out->reverse = b->reverse != 0;
        out->throttle = b->reverse || b->gas ? ONE : 0;
        out->brake = b->brake ? car->brake + 16384 / PER_SECOND : 0;
        if (out->brake > ONE) out->brake = ONE;
    } else {
        s32 v = -limit * b->steer / 127;
        out->steer = v > limit ? limit : v < -limit ? -limit : v;
        out->reverse = b->reverse != 0;
        out->throttle = b->reverse ? ONE : pedal_curve[b->gas];
        out->brake = pedal_curve[b->brake];
    }
    if (car->finished == 1) out->engine_on = 0;
    else if (!car->holding) out->engine_on = out->brake != ONE && car->revs > 0;
    else out->engine_on = !(out->brake == ONE && car->speed == 0);
}
void controls_use(Car *car) {
    car->wanted_steer = car->dizzy_time ? -car_body->controls.steer : car_body->controls.steer;
    car->brake = car_body->controls.brake; car->throttle = car_body->controls.throttle;
}

/* The computer drives this car from now on, when it is on the track and points forward */
void car_start_guides(Car *car) {
    s32 direction, bend;
    if (car->astray) return;
    path_direction(track_path, car->across, car->distance, &direction, &bend);
    s32 off = angle_difference(direction, car->heading);
    if (off < -682 || off > 682) return;
    guide_find(car);
    car->by_computer = 1;
}

/* Time goes faster for a car with a dash or a star, and for one that is far behind */
void timers_step(Car *car) {
    s32 dash = ONE, star = ONE; int changed = 0;
    if (car->dash_time) { dash = curve_at(&curve_3930, ((60 - car->dash_time) << 12) / 60); changed = 1; }
    if (car->star_time) { star = curve_at(&curve_3940, ((300 - car->star_time) << 12) / 300); changed = 1; }
    car->pace = changed ? (dash > star ? dash : star) : ONE;
    car_body->pace = car->pace;
    if (car->catch_up != ONE) { car->pace = car->catch_up * car->pace >> 12; changed = 1; }
    time_step = changed ? car->pace * body_time_step >> 12 : body_time_step;
    if (car->dizzy_time) car->dizzy_time--;
    if (car->shield_time) car->shield_time--;
    if (car->resized && --car->resized == 0) car->size = ONE;
    if (car->heavy_time && !car->loose_heading) car->heavy_time--;
    if (car->frozen_time && !car->loose_heading) car->frozen_time--;
}

/* ---- what is drawn ---- */
void shadow_from_wheels(Car *car) {
    const CarType *t = &car_types[car->type];
    s32 length = t->front + t->rear, width = t->width, share = fixed_div(t->front, length), rest = ONE - share;
    const Wheel *w = car->wheel;
    if (car->resized) { length = length * car->size >> 12; width = width * car->size >> 12; }
    s32 front = (w[0].height + w[1].height) / 2, rear = (w[2].height + w[3].height) / 2;
    s32 left = fixed_mul(w[2].height, share) + fixed_mul(w[0].height, rest), right = fixed_mul(w[3].height, share) + fixed_mul(w[1].height, rest);
    car->ground_y = fixed_mul(left + right, TO_TRACK) / 2;
    car->shadow_bank = ANGLE(left - right, width); car->shadow_nose = ANGLE(front - rear, length);
    car->shadow_x = fixed_mul(car->x, TO_TRACK); car->shadow_z = fixed_mul(car->z, TO_TRACK); car->shadow_heading = car->heading;
}
void body_start(Car *car) {
    car_body->old_x = car->draw_x; car_body->old_z = car->draw_z; car_body->old_y = car->draw_y;
    car->distance_before = car->distance;
    if (car->player != -1) rotation_axes(&car_body->forward_x, &car_body->right_x, &car_body->up_x, car->shadow_nose, car->shadow_bank, car->shadow_heading);
}
#ifdef GP_R
void slide_show_start(Car *car) { car->shown_steer = 0; car_slide_show(car); }
#else
void slide_show_start(Car *car) { car->shown_steer = car->steer / 8; car_slide_show(car); }
#endif
void car_show_now(Car *car) {
    car->draw_x = fixed_mul(car->x, TO_TRACK); car->draw_z = fixed_mul(car->z, TO_TRACK); car->draw_y = fixed_mul(car->y, TO_TRACK);
    car->draw_nose = car->nose; car->draw_bank = car->bank; car->drift = car->heading;
}

/* A car far behind gets faster; for a player only with a handicap */
void catch_up(Car *ahead, Car *car) {
    s32 laps, distance, far, near, most;
    if (car->player != -1 && !handicap) return;
    cars_lead(ahead, car, &laps, &distance);
    if (laps < 0) return;
    if (car->player == -1) { far = catch_up_far; near = catch_up_near; most = catch_up_most; }
    else { far = handicap_far[handicap - 1]; near = handicap_near[handicap - 1]; most = handicap_most[handicap - 1]; }
    if (laps > 0 || distance > far) car->catch_up = most + ONE;
    else car->catch_up = distance > near ? most * (distance - near) / (far - near) + ONE : ONE;
}
void car_by_player(Car *c) { c->by_computer = 0; }
