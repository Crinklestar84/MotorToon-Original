/* Weapons that fly or lie on the road, and short effects like blasts and puffs */
#include "game.h"
#define TO_CAR 0x28f5c
#define SIN(a) sine[(a) & 4095]
#define COS(a) sine[((a) + 1024) & 4095]
#define FAST 569000
enum { SOUND_HIT = 0x24, SOUND_CRUSH = 0x23 };

/* ---- effects ---- */
void effect_size_set(s32 kind) {
    static const EffectType t[8] = { { 100, 0x1000 }, { 100, 0x2000 }, { 0, 0x7000 }, { 0, 0 }, { 0, 0x5000 }, { 0, 0x14000 }, { 0, 0 }, { 0, 0 } };
    if (kind >= 0 && kind < 8) effect_types[kind] = t[kind];
}
void effects_clear(void) { for (int i = 0; i < 16; i++) effects[i].kind = -1; }

/* Takes a free place in the list. Returns its number or -1. */
s32 effect_new(s32 kind) {
    for (int i = 0; i < 16; i++) if (effects[i].kind == -1) { effects[i].kind = (s8)kind; return i; }
    return -1;
}

void effect_start(Effect *e, const Position *place, s32 owner) {
    static const struct { u8 live, model, shadow_model, time, falls, sprite, up; s16 size; } t[8] = {
        { 2, 13, 0, 0, 1, 0, 0, 0 }, { 1, 3, 0, 0, 1, 0, 0, 0 }, { 2, NO_MODEL, NO_MODEL, TIME(120), 0, 1, 0, 1024 }, { 1, NO_MODEL, NO_MODEL, TIME(24), 0, 1, 0, 512 },
        { 1, 16, NO_MODEL, 0, 1, 0, 0, 0 }, { 1, NO_MODEL, NO_MODEL, TIME(24), 0, 1, 0, 1024 }, { 1, 21, NO_MODEL, TIME(30), 0, 0, 0, 0 }, { 1, NO_MODEL, NO_MODEL, TIME(30), 0, 1, 1, 512 } };
    s32 kind = e->kind, ground, height = effect_types[kind].height;
    s32 floor = floor_below(place->x, place->z, place->y + 300, &ground);
    e->owner = (s8)owner;
    if (kind < -1 || kind > EFFECT_CLOUD) { e->kind = -1; return; }
    if (kind >= 0) {
        if (floor == NO_GROUND) {
            if (kind == EFFECT_COIN || kind == EFFECT_MINE || kind == EFFECT_OIL) { e->kind = -1; return; }       /* these need a road */
            floor = place->y - height;
        }
        e->sprite = 0;
        if (t[kind].sprite) {
            Billboard *p = e->sprite = (Billboard *)pool_take();
            if (!p) { e->kind = -1; return; }
            p->x = place->x; p->z = place->z; p->y = place->y + (t[kind].up ? 256 : 0); p->step = 0; p->size = t[kind].size;
            p->image = kind == EFFECT_SMOKE ? smoke_pictures[1] : kind == EFFECT_PUFF ? puff_picture : kind == EFFECT_BLAST ? blast_pictures[1] : cloud_pictures[0];
        }
        e->live = (s8)t[kind].live; e->model = t[kind].model; e->shadow_model = t[kind].shadow_model; e->time = t[kind].time; e->falls = t[kind].falls;
        if (kind == EFFECT_OIL || kind == EFFECT_SPLASH) { e->at.nose = place->nose; e->at.bank = place->bank; e->at.heading = place->heading; }
        else e->at.nose = e->at.bank = e->at.heading = 0;
    }
    if (e->falls && (ground & 15) == GROUND_PIT) e->falls = 2;              /* falls into the pit and is gone */
    e->fall_speed = 0; e->floor = floor;
    e->at.x = e->shadow.x = place->x; e->at.z = e->shadow.z = place->z; e->at.y = place->y + height; e->shadow.y = floor;
    e->shadow.nose = e->shadow.bank = e->shadow.heading = 0;
}

void effect_end(Effect *e) {
    if (e->model == NO_MODEL) pool_release((Node *)e->sprite);
    e->kind = -1;
}
static void change(Effect *e, s32 kind) {
    effect_end(e);
    e->kind = (s8)kind;
    effect_start(e, &e->at, -1);
}
void effect_to_blast(Effect *e) { change(e, EFFECT_BLAST); play_sound(SOUND_HIT); }
void effect_to_puff(Effect *e) { change(e, EFFECT_PUFF); }

void effect_step(Effect *e) {
    s32 height = effect_types[e->kind].height, turn = 0, up = 0, life = 0, grow = 256; const s32 *pictures = 0;
    if (e->falls) {
        e->fall_speed -= fixed_mul(fixed_mul(gravity, time_step), 100);
        e->at.y += fixed_mul(e->fall_speed, time_step);
        if (e->at.y < e->floor + height) {
            if (e->falls == 2) effect_end(e); else { e->falls = 0; e->fall_speed = 0; e->at.y = e->floor + height; }
        }
    }
    switch (e->kind) {
    case EFFECT_COIN: turn = time_step; break;
    case EFFECT_MINE: turn = e->time == 0 ? time_step * 2 : time_step * -2; break;
    case EFFECT_SMOKE: life = TIME(120); grow = 512; pictures = smoke_pictures; break;
    case EFFECT_PUFF: life = TIME(24); up = 60 / PER_SECOND; break;
    case EFFECT_BLAST: life = TIME(24); grow = 512; pictures = blast_pictures; break;
    case EFFECT_SPLASH: if (--e->time == 0) effect_end(e); return;
    case EFFECT_CLOUD: life = TIME(30); up = 240 / PER_SECOND; pictures = cloud_pictures; break;
    }
    e->at.heading += turn; e->shadow.heading += turn;
    if (!life) return;
    e->sprite->y += up;
    e->sprite->size = (s16)((life - e->time) * grow / life + grow);
    e->sprite->image = pictures ? pictures[(life - e->time) * 4 / life] : puff_picture;
    if (--e->time == 0) effect_end(e);
    else if ((e->kind == EFFECT_SMOKE || e->kind == EFFECT_BLAST) && e->time == life - TIME(6)) e->live = 2;
}
void effects_step(void) { if (storm_time <= 0) for (int i = 0; i < 16; i++) effect_step(&effects[i]); }

/* Is this square of the map on the screen? */
static int square_seen(const Position *p) {
    s32 x = (p->x + 0x10000) / 4096, z = (p->z + 0x10000) / 4096;
    return view_extent.max >= z && z >= view_extent.min && x >= view_extent.left[z] && view_extent.right[z] >= x;
}
void effect_draw(const Effect *e) {
    const Position *p = &e->at, *s = &e->shadow;
    if (!square_seen(p)) return;
    if (e->model != NO_MODEL && (e->kind != EFFECT_SPLASH || e->time % 2 == 0)) {
        matrix_push();
        matrix_move(p->x, p->z, p->y); matrix_turn_z(p->heading); matrix_turn_y(p->bank); matrix_turn_x(p->nose);
        if (e->kind == EFFECT_MINE) matrix_scale(0x2000, 0x2000, 0x2000);
        polygons_drawn += model_draw(models, e->model, 0);
        matrix_pop();
    }
    if (e->shadow_model != NO_MODEL) {
        s32 size = e->kind == EFFECT_MINE ? 0x4000 : 0x2000;
        matrix_push();
        matrix_move(s->x, s->z, s->y); matrix_turn_z(s->heading); matrix_turn_y(s->bank); matrix_turn_x(s->nose);
        matrix_scale(size, size, size);
        polygons_drawn += model_draw(models, e->shadow_model, 0);
        matrix_pop();
    }
}
void effects_draw(void) { for (int i = 0; i < 16; i++) if (effects[i].kind != -1) effect_draw(&effects[i]); }

/* ---- weapons ---- */
void weapon_size_set(s32 kind) {
    static const s32 reach[5] = { 0x3000, 0x3000, 0x3000, 0, 0x800 };
    if (kind >= 0 && kind < 5) weapon_reach[kind] = reach[kind];
}
void weapons_clear(void) { for (int i = 0; i < 8; i++) weapons[i].kind = -1; }
void things_clear(void) {
    for (int i = 0; i < 5; i++) weapon_size_set(i);
    for (int i = 0; i < 8; i++) effect_size_set(i);
    weapons_clear(); effects_clear();
}

static s32 size_of(s32 a) { return a < 0 ? -a : a; }
static void put_in_order(s32 *a, s32 *b) { if (*a < *b) { s32 t = *a; *a = *b; *b = t; } }

/* Does a thing touch the car? where: how far it is to the right, to the front and above. */
s32 car_touches(const Car *car, const Position *thing, s32 reach, s32 *where) {
    const CarType *t = &car_types[car->type];
    s32 dx = thing->x - car->draw_x, dz = thing->z - car->draw_z, dy = thing->y - car->draw_y;
    s32 a = size_of(dx), b = size_of(dz), c = size_of(dy);
    put_in_order(&a, &b); put_in_order(&a, &c);
    if (fixed_mul(reach + 0x3000, 100) < ((b + c) >> 2) + a) return 0;      /* far away */
    s32 front = car->size * t->front >> 12, rear = car->size * t->rear >> 12, half = (car->size * t->width >> 12) / 2, top = car->size * t->height >> 12;
    dx = fixed_mul(dx, TO_CAR); dz = fixed_mul(dz, TO_CAR); dy = fixed_mul(dy, TO_CAR);
    s32 forward = fixed_mul(car->pitch, dy) + fixed_mul(car->forward_x, dx) + fixed_mul(car->forward_z, dz);
    if (forward < -(rear + reach) || forward > front + reach) return 0;
    s32 right = fixed_mul(car->roll, dy) + fixed_mul(car->right_x, dx) + fixed_mul(car->right_z, dz);
    if (right < -(half + reach) || right > half + reach) return 0;
    s32 up = fixed_mul(car->up_y, dy) + fixed_mul(car->up_x, dx) + fixed_mul(car->up_z, dz);
    if (up < -reach || up > top + reach) return 0;
    where[0] = right; where[1] = forward; where[2] = up;
    return 1;
}

/* A thing cannot hit the car that made it until it has once been clear of it */
static int may_hit(s8 *live, s32 owner, const Car *car, s32 touches) {
    if (*live == 2) return touches && !car->stuck_time;
    if (car->number == owner && !touches) *live = 2;
    return 0;
}

void things_hit_car(Car *car) {
    const CarType *t = &car_types[car->type];
    s32 where[3];
    for (Effect *e = effects; e < effects + 16; e++) {
        s32 reach = effect_types[e->kind].reach;
        switch (e->kind) {
        case EFFECT_COIN: if (e->live == 2 && car_touches(car, &e->at, reach, where)) { coin_take(car); effect_end(e); } break;
        case EFFECT_MINE:
            if (!may_hit(&e->live, e->owner, car, car_touches(car, &e->at, reach, where))) break;
            if (!car->star_time) { e->at = *CAR_DRAWN(car); car_blow_up(car, TIME(6), where[0], where[1], 20000); }
            effect_to_blast(e);
            break;
        case EFFECT_SMOKE:
            if (car->trick == 2 || car->trick == 3 || car->star_time || car->stuck_time) break;
            if (car_touches(car, &e->at, reach, where)) car_blow_up(car, TIME(6), where[0], where[1], 15000);
            break;
        case EFFECT_OIL: {
            s32 live = e->live, hit = may_hit(&e->live, e->owner, car, car_touches(car, &e->at, reach, where));
            if (live != 2 || !hit || car->type == 4 || car->loose_heading) break;
            if (!car->star_time) { play_sound(0x0a); car->frozen_time = TIME(150); }
            effect_to_puff(e);
            break; }
        }
    }
    for (Weapon *w = weapons; w < weapons + 8; w++) {
        if (w->kind < 0 || w->kind > WEAPON_WEIGHT || w->kind == WEAPON_BOMB) continue;
        if (!may_hit(&w->live, w->owner, car, car_touches(car, &w->at, weapon_reach[w->kind], where))) continue;
        if (w->kind == WEAPON_DIZZY) { if (!car->star_time) { play_sound(0x10); car->dizzy_time = TIME(300); } weapon_puff(w); }
        else if (w->kind == WEAPON_WEIGHT) {
            if (!car->star_time) {
                car->speed_x = fixed_mul(car->speed_z, t->resized_force);   /* speed_z twice: so in the original */
                car->speed_z = fixed_mul(car->speed_z, t->resized_force);
                car->speed = fixed_mul(car->speed, t->resized_force); car->slide_speed = fixed_mul(car->slide_speed, t->resized_force);
                if (car->loose_heading == 1) car->fall_speed = w->speed_y;
                car->heavy_time = TIME(300);
            }
            play_sound(SOUND_CRUSH); weapon_puff(w);
        } else {
            if (!car->star_time) { w->at = *CAR_DRAWN(car); car_blow_up(car, TIME(6), where[0], where[1], w->kind == WEAPON_SHELL ? 15000 : 40000); }
            weapon_blast(w);
        }
    }
}

/* The nearest car within 60 degrees of a direction, or -1 */
s32 target_find(s32 car, s32 dir_x, s32 dir_z) {
    s32 best = 200000, found = -1;
    for (s32 i = 0; i < car_count; i++) {
        if (i == car || cars[i].engine_type == -1) continue;
        s32 dx = cars[i].draw_x - cars[car].draw_x, dz = cars[i].draw_z - cars[car].draw_z;
        if (dx < -100000 || dx > 100000 || dz < -100000 || dz > 100000) continue;
        s32 distance = square_root(fixed_mul(dz, dz) + fixed_mul(dx, dx));
        if (distance > 100000 || distance > best || (fixed_mul(dz, dir_z) + fixed_mul(dx, dir_x)) * 2 < distance) continue;
        best = distance; found = i;
    }
    return found;
}

static void send(Weapon *w, s32 speed, u8 model, u8 shadow) {
    w->speed = speed; w->speed_x = fixed_mul(w->dir_x, speed); w->speed_z = fixed_mul(w->dir_z, speed); w->speed_y = fixed_mul(w->dir_y, speed);
    w->model = model; w->shadow_model = shadow;
}
void weapon_fire(Weapon *w, Car *car) {
    s32 s = SIN(car->lean), c = COS(car->lean);
    w->dir_x = fixed_mul(c, car->forward_x) - fixed_mul(s, car->forward_z);
    w->dir_z = fixed_mul(c, car->forward_z) + fixed_mul(s, car->forward_x);
    w->dir_y = car->pitch;
    w->owner = car->number;
    w->target = car->player != -1 || car->chased != -1 ? (s8)target_find(car->number, w->dir_x, w->dir_z) : -1;
    w->live = 1;
    w->speed = w->speed_x = w->speed_z = w->spin = w->turn = 0; w->time = 0; w->speed_y = car->fall_speed;
    w->at = *CAR_DRAWN(car); w->shadow = *CAR_SHADOW(car);
    w->at.heading = w->shadow.heading = car->drift + car->lean;
    if (w->kind >= WEAPON_SHELL && w->kind <= WEAPON_WEIGHT) w->sprite = 0;
    switch (w->kind) {
    case WEAPON_SHELL: {
        send(w, FAST, NO_MODEL, NO_MODEL);
        Billboard *p = w->sprite = (Billboard *)pool_take();
        if (!p) { w->kind = -1; break; }
        p->x = car->draw_x; p->z = car->draw_z; p->y = car->draw_y; p->step = 0; p->image = shell_picture; p->size = 512;
        break; }
    case WEAPON_MISSILE: send(w, FAST, 17, 0); w->time = TIME(150); break;
    case WEAPON_DIZZY: send(w, FAST, 4, 0); break;
    case WEAPON_BOMB:                                       /* rolls out behind the car */
        w->speed = (car->resized && car->size < ONE ? fixed_mul(car->size, car->speed) : car->speed) - 56900;
        w->time = TIME(30); w->model = 6; w->shadow_model = 0;
        break;
    case WEAPON_WEIGHT:                                     /* falls on the target */
        if (w->target != -1) {
            const Car *to = &cars[w->target];
            w->at = *CAR_DRAWN(to); w->shadow = *CAR_SHADOW(to);
            w->dir_x = to->forward_x; w->dir_z = to->forward_z; w->dir_y = to->pitch; w->speed_x = to->speed_x; w->speed_z = to->speed_z;
        } else { w->speed_x = fixed_mul(113800, w->dir_x) + car->speed_x; w->speed_z = fixed_mul(113800, w->dir_z) + car->speed_z; }
        w->speed_y = 0; w->at.y += 1000; w->model = 21; w->shadow_model = 0;
        break;
    }
    w->at.nose = w->at.bank = w->shadow.nose = w->shadow.bank = 0;
}

void weapon_end(Weapon *w) {
    if (w->model == NO_MODEL) pool_release((Node *)w->sprite);
    if (w->kind == WEAPON_MISSILE && cars[w->owner].missile_view && mode_is_3()) car_by_player(&cars[w->owner]);        /* the computer drove while the player watched the missile */
    w->kind = -1;
}
static void end_with(Weapon *w, s32 effect) {
    s32 n = effect_new(effect);
    if (n != -1) effect_start(&effects[n], &w->at, -1);
    if (effect != EFFECT_PUFF) play_sound(SOUND_HIT);
    weapon_end(w);
}
void weapon_smoke(Weapon *w) { end_with(w, EFFECT_SMOKE); }
void weapon_blast(Weapon *w) { end_with(w, EFFECT_BLAST); }
void weapon_puff(Weapon *w) { end_with(w, EFFECT_PUFF); }

/* Turns toward the target, on the circle that goes through it */
void weapon_steer(Weapon *w) {
    static const s16 most[3] = { 1536, 4096, 1024 };
    const Car *to = &cars[w->target];
    s32 dx = fixed_mul(to->draw_x - w->at.x, TO_CAR), dz = fixed_mul(to->draw_z - w->at.z, TO_CAR);
    s32 square = fixed_mul(dz / 16, dz / 16) + fixed_mul(dx / 16, dx / 16);
    if (square < 16) return;
    s32 side = fixed_mul(w->dir_z, dx) - fixed_mul(w->dir_x, dz);
    s32 turn = -fixed_mul(fixed_div(fixed_mul(side / 256, w->speed), square), 652);
    s32 limit = cars[w->owner].player == -1 ? 512 : w->kind >= 0 && w->kind < 3 ? most[w->kind] : 0;
    w->turn = turn > limit ? limit : turn < -limit ? -limit : turn;
    w->at.heading += fixed_mul(w->turn, time_step);
    w->dir_x = -SIN(w->at.heading); w->dir_y = 0; w->dir_z = COS(w->at.heading);
}

static s32 moved(s32 speed) { return fixed_mul(fixed_mul(speed, time_step), 100); }

/* In the original the height goes where the shadow's z belongs */
static void shadow_put(Weapon *w, s32 floor) { w->shadow.x = w->at.x; w->shadow.z = w->at.y; w->shadow.y = floor; }

static void fly(Weapon *w) {
    s32 step = fixed_mul(w->speed, time_step), dx = fixed_mul(fixed_mul(step, w->dir_x), 100), dz = fixed_mul(fixed_mul(step, w->dir_z), 100);
    s32 before = w->at.y, floor = 0, ahead = 0; int end = 0;
    w->speed_y -= fixed_mul(gravity, time_step);
    s32 dy = moved(w->speed_y);
    if (w->target != -1 && !cars[w->target].shield_time) weapon_steer(w);
    w->at.x += dx; w->at.z += dz; w->at.y += dy;
    if (w->time) {
        if (--w->time == 0) end = 1;
        else if (w->kind == WEAPON_MISSILE && cars[w->owner].missile_view && mode_is_3() && w->time == TIME(144)) car_start_guides(&cars[w->owner]);
    }
    if (!end) {
        floor = floor_below(w->at.x, w->at.z, w->at.y + 300, 0);
        ahead = floor_below(fixed_mul(w->dir_x, 100) + w->at.x, fixed_mul(w->dir_z, 100) + w->at.z, w->at.y + 300, 0);
        if (floor == NO_GROUND || ahead == NO_GROUND) { w->at.x -= dx; w->at.z -= dz; end = 1; }
    }
    if (end) { if (w->kind == WEAPON_DIZZY) weapon_puff(w); else weapon_blast(w); return; }
    s32 slope = fixed_mul(ahead - floor, TO_CAR);
    if (w->at.y < floor + 50) {
        w->speed_y = fixed_mul(w->speed, slope > 256 ? 256 : slope < -256 ? -256 : slope);
        w->at.y = floor + 50;
    }
    if (w->kind == WEAPON_SHELL) { w->sprite->x = w->at.x; w->sprite->z = w->at.z; w->sprite->y = w->at.y; return; }
    w->shadow.nose = ANGLE(slope, ONE); w->at.nose = ANGLE(fixed_mul(w->at.y - before, TO_CAR), FAST);
    w->spin += time_step;
    shadow_put(w, floor);
}
static void roll(Weapon *w) {
    s32 step = fixed_mul(w->speed, time_step);
    w->at.x += fixed_mul(fixed_mul(step, w->dir_x), 100); w->at.z += fixed_mul(fixed_mul(step, w->dir_z), 100);
    w->speed_y -= fixed_mul(gravity, time_step); w->at.y += moved(w->speed_y);
    s32 floor = floor_below(w->at.x, w->at.z, w->at.y + 300, 0);
    if (--w->time == 0 || floor == NO_GROUND) { weapon_smoke(w); return; }
    if (w->at.y < floor + 50) w->at.y = floor + 50;
    w->spin += (w->speed > 0 ? -4080 : 4080) / PER_SECOND;
    shadow_put(w, floor);
}
static void drop(Weapon *w) {
    const Car *to = &cars[w->target];
    int follows = w->target != -1 && !to->shield_time;
    if (follows) {                                          /* pulled toward the target like on a spring */
        s32 slow_x = fixed_mul(w->speed_x, ONE), slow_z = fixed_mul(w->speed_z, ONE);
        w->speed_x -= fixed_mul(slow_x, time_step); w->speed_z -= fixed_mul(slow_z, time_step);
        s32 dx = fixed_mul(to->draw_x - w->at.x, TO_CAR), dz = fixed_mul(to->draw_z - w->at.z, TO_CAR);
        s32 distance = square_root(dx * dx + dz * dz);
        if (distance > 0x64000) { s32 part = fixed_div(0x64000, distance); dx = fixed_mul(dx, part); dz = fixed_mul(dz, part); }
        w->speed_x += fixed_mul(fixed_mul(dx, 0x80000), time_step); w->speed_z += fixed_mul(fixed_mul(dz, 0x80000), time_step);
    }
    w->at.x += moved(w->speed_x); w->at.z += moved(w->speed_z);
    if (follows) w->at.heading = to->drift;
    w->speed_y -= fixed_mul(gravity, time_step); w->at.y += moved(w->speed_y);
    s32 floor = floor_below(w->at.x, w->at.z, w->at.y + 300, 0);
    if (floor != NO_GROUND && w->at.y >= floor) { shadow_put(w, floor); return; }
    play_sound(SOUND_CRUSH);
    if (floor == NO_GROUND) floor = w->at.y;
    s32 n = effect_new(EFFECT_SPLASH);
    w->at.y = floor;
    if (n != -1) effect_start(&effects[n], &w->at, -1);
    w->at.y = floor + 50;
    weapon_puff(w);
}
void weapon_step(Weapon *w) {
    if (storm_time > 0 && storm_owner != w->owner) return;
    if (w->kind >= WEAPON_SHELL && w->kind <= WEAPON_DIZZY) fly(w); else if (w->kind == WEAPON_BOMB) roll(w); else if (w->kind == WEAPON_WEIGHT) drop(w);
    w->shadow.heading = w->at.heading;
}
void weapons_step(void) { for (int i = 0; i < 8; i++) weapon_step(&weapons[i]); }

void weapon_draw(const Weapon *w) {
    const Position *p = &w->at, *s = &w->shadow;
    if (!square_seen(p)) return;
    if (w->model != NO_MODEL) {
        s32 size = w->kind == WEAPON_MISSILE ? 0x4000 : 0x2000;
        matrix_push();
        matrix_move(p->x, p->z, p->y);
        matrix_turn_z(w->kind == WEAPON_DIZZY ? p->heading + w->spin : p->heading);
        if (w->kind == WEAPON_MISSILE) { matrix_turn_x(p->nose); matrix_turn_y(w->spin); } else if (w->kind == WEAPON_BOMB) matrix_turn_x(w->spin);
        matrix_scale(size, size, size);
        polygons_drawn += model_draw(models, w->model, 0);
        matrix_pop();
    }
    if (w->shadow_model != NO_MODEL) {
        matrix_push();
        matrix_move(s->x, s->z, s->y); matrix_turn_z(s->heading);
        polygons_drawn += model_draw(models, w->shadow_model, 0);
        matrix_pop();
    }
}
void weapons_draw(void) { for (int i = 0; i < 8; i++) if (weapons[i].kind != -1) weapon_draw(&weapons[i]); }

/* ---- everything that can touch: cars, weapons and what lies on the track ---- */
static int near(const Position *a, const Position *b, s32 reach) { return rough_distance(a->x - b->x, a->z - b->z, a->y - b->y) <= fixed_mul(reach, 100); }
void weapon_hits_things(Weapon *w) {
    Effect *found = 0;
    for (int i = 0; i < 16 && !(found && w->kind == WEAPON_DIZZY); i++) {
        Effect *e = &effects[i];
        if (e->kind != 1 || !near(&e->at, &w->at, weapon_reach[w->kind] + effect_types[1].reach)) continue;
        found = e;
        if (w->kind != WEAPON_DIZZY) effect_to_blast(e);
    }
    if (!found) return;
    if (w->kind == WEAPON_DIZZY) { weapon_puff(w); found->time = (u16)(1 - found->time); }
    else if (w->kind != WEAPON_WEIGHT) weapon_end(w);
}
void blast_hits_things(const Effect *blast) {
    for (int i = 0; i < 16; i++) if (effects[i].kind == 1 && near(&blast->at, &effects[i].at, 0x16000)) effect_to_blast(&effects[i]);
}
void things_step(void) {
    for (int i = 0; i < car_count; i++) if (cars[i].engine_type >= 0) things_hit_car(&cars[i]);
    for (int i = 0; i < car_count; i++) if (weapons[i].kind >= WEAPON_SHELL && weapons[i].kind <= WEAPON_WEIGHT && weapons[i].live == 2) weapon_hits_things(&weapons[i]);
    for (int i = 0; i < 16; i++) if ((effects[i].kind == 2 || effects[i].kind == 5) && effects[i].live == 2) blast_hits_things(&effects[i]);
}
