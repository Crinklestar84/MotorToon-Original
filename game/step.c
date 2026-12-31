/* One step of the race: what the players do, the cars, their collisions, the weapons, the camera */
#include "game.h"

/* ---- what the players do ---- */
const Buttons *buttons_of(s32 player) { return player < 0 ? &no_buttons : player == 99 ? &buttons_99 : &player_buttons[player]; }
const Buttons *buttons_nothing(void) { return &no_buttons; }
void buttons_clear(s32 player) { static const Buttons none = { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }; player_buttons[player] = none; }

enum { BUTTONS = 1, STICK = 2 };
u32 buttons_pack(s32 player, s32 is_short) {
    const Buttons *b = &player_buttons[player]; u32 v; int at;
    if (b->kind == BUTTONS) { v = (b->steer & 3u) << 1 | (~b->gas & 1u) << 3 | (b->item & 1u) << 4 | (b->brake & 1u) << 5; at = 6; }
    else { v = 1 | (b->steer & 0xffu) << 1 | (~b->gas & 15u) << 9 | (b->item & 1u) << 13 | (b->brake & 15u) << 14; at = 18; }
    v |= (b->reverse & 1u) << at | (b->behind & 1u) << (at + 1);
    if (!is_short) v |= (b->start & 1u) << (at + 2) | (b->over & 1u) << (at + 3);
    return v;
}
void buttons_unpack(s32 player, u32 v) {
    Buttons b = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    if (!(v & 1)) { b.kind = BUTTONS; b.steer = (s8)((s32)(v << 29) >> 30); b.gas = !(v >> 3 & 1); b.item = v >> 4 & 1; b.brake = v >> 5 & 1; v >>= 6; }
    else { b.kind = STICK; b.steer = (s8)(v >> 1); b.gas = ~(v >> 9) & 15; b.item = v >> 13 & 1; b.brake = v >> 14 & 15; v >>= 18; }
    b.reverse = v & 1; b.behind = v >> 1 & 1; b.start = v >> 2 & 1; b.over = v >> 3 & 1;
    player_buttons[player] = b;
}

/* ---- the cars ---- */
void cars_clear(void) {
    for (int i = 0; i < 8; i++) {
        Car *car = &cars[i];
        mem_fill(car, 0, sizeof *car);
        car->number = (s8)i; car->player = car->engine_type = car->type = -1; car->rank = (u8)(i + 1);
    }
    for (int i = 0; i < CAR_TYPES; i++) car_loaded[i] = 0;
    car_count = 0;
    cars_unbend(); hits_clear();
}
void catch_up_clear(void) { for (int i = 0; i < car_count; i++) cars[i].catch_up = ONE; }

/* Does a storm by another car hold this one? */
static int in_storm(int number) { return storm_time > 0 && storm_owner != number; }

#ifndef GP_R                                /* there: game/r/update.c */
void car_update(Car *car, const Buttons *b) {
    const CarType *t = &car_types[car->engine_type]; int held;
    mem_fill(car_body, 0, sizeof *car_body);
    held = in_storm(car->number);
    body_start(car);
    time_step = body_time_step; car->pace = ONE; car_body->pace = ONE;
    if (car->hit_time) car->hit_time--;
    if (held || (car->stuck_time > 30 && car->stuck_how != 2)) {
        car->screech = car->wheelspin = car->skid = 0; car->revs = 0; car->dial_revs = car->dial_power = 0;
    } else if (car->player == -1) { timers_step(car); car_guided(car); }
    else {
        controls_read(car, b, &car_body->controls); controls_use(car); timers_step(car);
        if (car->by_computer) { car_drive(car); shadow_from_wheels(car); }
        else if (car->engine_type >= 0 && car->engine_type < 9) {
            if (car->engine_type == 4) car_motion_hover(car); else if (car->engine_type == 5) car_motion_leaning(car); else car_motion_wheels(car);
            car_show_now(car); shadow_from_wheels(car);
        }
    }
    if (!held) {
        contacts_expire(car); contacts_use(car); car_places(car);
        s32 revs = car->revs, power; int faster;
        car->dial_speed = (s16)(fixed_mul(car->speed, 0x2400) >> 12);
        if (revs < 0) revs = -revs;
        if (revs < 0x5000) revs = 0x5000;
        car->dial_revs = (s16)(revs * 60 / 4096);
        power = fixed_div(revs, t->top_revs); faster = car->dash_time || car->star_time;
        if (faster) { car->dial_speed = (s16)fixed_mul(car->dial_speed, car_body->pace); power = fixed_mul(power, car_body->pace); }
        if (power > ONE) power = ONE;
        car->dial_power += (s16)((power - car->dial_power) * 16 * body_time_step >> 12);
        if (car->dash_time) car->dash_time--;
        if (car->star_time) car->star_time--;
    }
    time_step = body_time_step;
    if (car->trick == 2) { car->screech = car->skid = car->loose_heading ? 0 : 1024; car->wheelspin = 0; }
}
#endif

void car_items(Car *car, const Buttons *b) {
    int held = in_storm(car->number);
    if (!items_on || mode_below_3() || held || car->stuck_time > TIME(30)) return;
    if (car->player == -1) { if (car->type != 8) items_computer(car); }
    else if (!car->by_computer) items_player(car, b);
}

/* How fast the sky and the ground go by */
static void scroll(s32 speed, s32 x, s32 z) {
    if (in_storm(camera_car)) { scroll_x = scroll_z = 0; return; }
    scroll_x = fixed_mul(speed, x); scroll_z = fixed_mul(speed, z);
}

void race_run(void) {
    for (int i = 0; i < car_count; i++) {
        const Buttons *b = race_mode == 5 || !mode_from_4() ? buttons_of(cars[i].player) : buttons_nothing();
        cars[i].behind = b->behind;
#ifdef GP_R
        if (cars[i].type == 10) brake_light_set(cars[i].colours, b->brake);
#endif
        car_update(&cars[i], b);
        car_dust(&cars[i]);
    }
#ifndef GP_R
    for (int i = 0; i < car_count; i++) car_items(&cars[i], mode_from_4() ? buttons_nothing() : buttons_of(cars[i].player));
#endif
    race_step();
    catch_up_clear();
    if (!mode_below_3()) {
        for (int i = 0; i < car_count; i++) if (cars[i].chased != -1) catch_up(&cars[cars[i].chased], &cars[i]);
        for (int i = 0; i < car_count; i++) hit_clear(&cars[i]);
        hits_clear();
        for (int i = 0; i < car_count - 1; i++) for (int j = i + 1; j < car_count; j++) cars_hit(&cars[i], &cars[j]);
        weapons_step();
    }
    Car *car = &cars[camera_car];
#ifndef GP_R
    const Weapon *w = &weapons[camera_car];
    if (w->kind == WEAPON_MISSILE && cars[w->owner].missile_view && w->time < 144) {
        camera_follow_weapon(&camera, w, buttons_of(car->player));
        scroll(w->speed, w->dir_x, w->dir_z);
        return;
    }
#endif
    camera_follow(&camera, car, buttons_of(car->player));
    scroll(car->pace, car->speed_x, car->speed_z);
}
