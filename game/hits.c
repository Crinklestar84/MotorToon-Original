/* Cars that touch, block or follow each other */
#include "game.h"
#define FAST 0x1bc88
#define ROOM 0xa000                         /* the space a car keeps behind another one */
typedef struct { Car *car; s32 front, rear, width, top, ahead, side, up, speed[3]; int guided; } Party;      /* ahead, side, up: where the other one is */
static s32 size_of(s32 a) { return a < 0 ? -a : a; }
static s32 along(const s32 *axis, s32 x, s32 z, s32 y) { return fixed_mul(axis[0], x) + fixed_mul(axis[1], z) + fixed_mul(axis[2], y); }

void hits_clear(void) { hit_strength = 0; }
void hit_clear(Car *car) { car->slipstream = 0; car->slowed = 0; }
/* Remembers the hardest hit of this step for the player */
void hit_note(s32 strength, s32 side, s32 front) {
    if (!mode_from_4() && hit_strength < strength) { hit_strength = strength; hit_side = side; hit_front = front; }
}

static Party party(Car *car, const Car *other, int way) {
    const CarType *t = &car_types[car->type]; Party p; s32 x = other->x - car->x, z = other->z - car->z, y = other->y - car->y;
    p.car = car; p.guided = car->player == -1 || car->player == 99;
    p.front = t->front * car->size >> 12; p.rear = t->rear * car->size >> 12; p.width = t->width * car->size >> 12; p.top = t->height * car->size >> 12;
    p.ahead = way * along(&car->forward_x, way * x, way * z, way * y); p.side = way * along(&car->right_x, way * x, way * z, way * y); p.up = y;
    p.speed[0] = car->speed_x; p.speed[1] = car->speed_z; p.speed[2] = car->fall_speed;
    if (car->pace != ONE) for (int i = 0; i < 3; i++) p.speed[i] = fixed_mul(car->pace, p.speed[i]);
    return p;
}

/* A computer's car slows down behind another one */
static void keep_room(const Party *p, const Party *o) {
    s32 gap = p->ahead - o->rear - p->front;
    if (!(p->guided || p->car->by_computer) || gap <= ONE || gap >= ROOM || size_of(p->side) >= o->width) return;
    p->car->slowed += fixed_div(ROOM - gap, ROOM);
    if (p->car->slowed > ONE) p->car->slowed = ONE;
}
/* A player close behind a fast car has less wind */
static void follow(const Party *p, const Party *o) {
    s32 v = o->car->speed;
    if (p->guided || v <= FAST || o->ahead >= 0 || o->ahead <= -v || size_of(o->side) >= o->width) return;
    p->car->slipstream += fixed_div(v + o->ahead, v);
    if (p->car->slipstream > ONE) p->car->slipstream = ONE;
}

static int overlap(const Party *a, const Party *b) {
    s32 half = (a->width + b->width) / 2, before = a->front + b->rear, after = a->rear + b->front;
    return a->up >= -b->top && a->up <= a->top && a->ahead <= before && a->ahead >= -after && b->ahead <= after && b->ahead >= -before && size_of(a->side) <= half && size_of(b->side) <= half;
}
static void hit_by_star(Party *p) {
    s32 n = effect_new(EFFECT_BLAST);
    if (n != -1) effect_start(&effects[n], CAR_DRAWN(p->car), -1);
    play_sound(0x24);
    car_blow_up(p->car, TIME(6), p->side, p->ahead, 10000);
}

static s32 slower(const Car *car, s32 v) { return car->pace == ONE ? v : fixed_div(v, car->pace); }
/* Gives a car its new speed and says how far to move it out of the way */
static void bounce(const Party *p, const Party *o, const s32 *way, const s32 *speed, int is_first, s32 *move) {
    Car *car = p->car; s32 ahead = size_of(along(&car->forward_x, way[0], way[1], way[2])), side = size_of(along(&car->right_x, way[0], way[1], way[2]));
    s32 up = size_of(along(&car->up_x, way[0], way[1], way[2])); const s32 *axis;
    move[0] = move[1] = 0;
    if (up >= ahead && up >= side) {
        move[2] = p->up > 0 || (p->up == 0 && is_first) ? p->up - p->top * 5 / 4 : p->up + o->top * 5 / 4;
        car->fall_speed = slower(car, speed[2]);
        return;
    }
    axis = side < ahead ? &car->forward_x : &car->right_x;
    s32 room = (p->width + o->width) * 5 / 8, by = p->side >= 0 ? p->side - room : p->side + room;
    if (side < ahead) by = p->ahead >= 0 ? p->ahead - (p->front + o->rear) * 5 / 4 : p->ahead + (p->rear + o->front) * 5 / 4;
    if (!car->loose_heading) {
        s32 v = slower(car, along(axis, speed[0], speed[1], speed[2]));
        if (side < ahead) car->speed = v; else car->slide_speed = v;
        car->speed_x = fixed_mul(car->right_x, car->slide_speed) + fixed_mul(car->forward_x, car->speed);
        car->speed_z = fixed_mul(car->right_z, car->slide_speed) + fixed_mul(car->forward_z, car->speed);
    } else {
        car->speed_x = slower(car, speed[0]); car->speed_z = slower(car, speed[1]); car->fall_speed = slower(car, speed[2]);
        car->speed = along(&car->forward_x, car->speed_x, car->speed_z, car->fall_speed);
        car->slide_speed = along(&car->right_x, car->speed_x, car->speed_z, car->fall_speed);
    }
    for (int i = 0; i < 3; i++) move[i] = fixed_mul(by, axis[i]);
}
static void shift(Car *car, const s32 *by, int way) { car->x += way * by[0]; car->z += way * by[1]; car->y += way * by[2]; }
static int cannot_hit(const Car *car) { return car->player == 2 || car->stuck_time || car->trick == 2 || car->trick == 3; }

void cars_hit(Car *first, Car *second) {
    s32 far = rough_distance(first->x - second->x, first->z - second->z, first->y - second->y), way[3], for_a[3], for_b[3], move_a[3], move_b[3];
    if (storm_time > 0 || cannot_hit(first) || cannot_hit(second) || far > 0x64000) return;
    Party a = party(first, second, 1), b = party(second, first, -1);
    if (a.up < -b.top - 0x5000 || a.up > a.top + 0x5000) return;
    if (!first->loose_heading && !second->loose_heading) {
        if (far <= 0x14000) { keep_room(&a, &b); keep_room(&b, &a); }
        follow(&a, &b); follow(&b, &a);
    }
    if (far > 0xa000 || !overlap(&a, &b)) return;
    if (first->star_time && !second->star_time) { hit_by_star(&b); return; }
    if (!first->star_time && second->star_time) { hit_by_star(&a); return; }

    s32 mass = car_types[first->type].mass, share = fixed_div(mass, mass + car_types[second->type].mass);      /* as if they stuck together, and half of the other's speed */
    for (int i = 0; i < 3; i++) {
        s32 both = fixed_mul(ONE - share, b.speed[i]) + fixed_mul(share, a.speed[i]);
        for_a[i] = (both + b.speed[i]) / 2; for_b[i] = (both + a.speed[i]) / 2;
        way[i] = b.speed[i] - a.speed[i];
    }
    s32 strength = rough_distance(way[0], way[1], way[2]);
    if (strength <= FAST) { way[0] = second->x - first->x; way[1] = second->z - first->z; way[2] = second->y - first->y; }
    if (first->player == 0) hit_note(strength, a.side, a.ahead); else if (second->player == 0) hit_note(strength, b.side, b.ahead);
    bounce(&a, &b, way, for_a, 1, move_a); bounce(&b, &a, way, for_b, 0, move_b);
    for (int i = 0; i < 3; i++) { move_a[i] /= 2; move_b[i] /= 2; }
    if (first->hit_time == TIME(30)) { shift(second, move_b, 1); shift(second, move_a, -1); }       /* one that just hit a wall stays where it is */
    else if (second->hit_time == TIME(30)) { shift(first, move_a, 1); shift(first, move_b, -1); }
    else { shift(first, move_a, 1); shift(second, move_b, 1); }
}
