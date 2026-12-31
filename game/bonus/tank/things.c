/* Tank Combat: the things on the field: how they begin, how they meet, what the walls, prizes and explosions do. */
#include "tank.h"
Actor *actor_new(const Kind *kind, Actor *list) {
    Actor *a = actor_add(list); Vertex none = { 0, 0, 0, 0 };
    if (!a) return 0;
    a->reach = *kind->reach; a->step = kind->step;
    a->at.x = kind->x; a->at.y = kind->y; a->at.z = kind->z;
    a->old.x = kind->x; a->old.y = kind->y; a->old.z = kind->z;
    a->turn.x = none.x; a->turn.y = none.y; a->turn.z = none.z; a->speed.x = none.x; a->speed.y = none.y; a->speed.z = none.z;
    a->shape = (s16)kind->shape; a->colour = kind->colour; a->size = kind->size; a->colours = kind->colours;
    a->timer = 0; a->step_timer = 0; a->bounces = 0; a->out = 0; a->phase = 0;
    a->shots = 0; a->shaking = 0; a->a96 = 0; a->ammo = 0; a->wait = 0; a->mine = 0;
    a->a0 = 0; a->a2 = 0; a->film_at = 0; a->film_timer = 0; a->a8 = 0; a->turning = 0; a->driving = 0;
    a->flags = kind->flags; a->picture = (s16)kind->picture;
    if (a->flags & A_FILM) { a->picture = films[kind->picture][0]; a->film = &films[kind->picture][1]; }
    return a;
}
Actor *actor_new_at(const Vertex *at, const Kind *kind, Actor *list) {
    Actor *a = actor_new(kind, list);
    if (a) { a->at.x = at->x; a->at.y = at->y; a->at.z = at->z; }
    return a;
}
/* the place is kept in the kind too */
Actor *actor_new_here(Kind *kind, Actor *list, s16 x, s16 y, s16 z) { kind->x = x; kind->y = y; kind->z = z; return actor_new(kind, list); }
/* every thing does what it does; those that are gone leave the list */
s16 actors_step(Actor *list) {
    s16 count = 0;
    for (Actor *a = list->next, *next; a; a = next) {
        next = a->next; count++;
        if (a->flags & A_GONE) actor_remove(a); else call_draw(a->step, a);
    }
    return count;
}
static s32 within(s32 v, s32 from, s32 to) { return from < v && v < to; }
static Vertex from_middle(const Vertex *p, const Actor *of) { Vertex v = { (s16)(p->x - of->at.x), (s16)(p->y - of->at.y), (s16)(p->z - of->at.z), 0 }; return v; }
/* marks all things of two lists that touch each other */
void lists_meet(Actor *ones, Actor *others) {
    for (Actor *a = ones->next, *next_a; a; a = next_a) {
        Reach r = a->reach;
        s16 z0 = (s16)(a->at.z + r.z0), z1 = (s16)(a->at.z + r.z1), x0 = (s16)(a->at.x + r.x0), x1 = (s16)(a->at.x + r.x1), y0 = (s16)(a->at.y + r.y0), y1 = (s16)(a->at.y + r.y1);
        next_a = a->next;
        for (Actor *b = others->next, *next; b; b = next) {
            const Reach *q = &b->reach; s32 meet;
            next = b->next;
            if (a->number == b->number) continue;
            if (a->turn.y) {
                Vertex v = from_middle(&b->at, a); s32 to[3];
                view_reset(); view_turn_y((s16)(a->turn.y & 0xfff)); point_seen(&v, to);
                meet = within(to[2], r.z0 + q->z0, r.z1 + q->z1) && within(to[0], r.x0 + q->x0, r.x1 + q->x1) && within(to[1], r.y0 + q->y0, r.y1 + q->y1);
            } else meet = within(b->at.z, z0 + q->z0, z1 + q->z1) && within(b->at.x, x0 + q->x0, x1 + q->x1) && within(b->at.y, y0 + q->y0, y1 + q->y1);
            if (meet) { a->hit = b; a->flags |= A_HIT; b->hit = a; b->flags |= A_HIT; }
        }
    }
}
/* the first thing after `from` that comes nearer to a than `margin`; a->near is then that thing */
s32 actor_near(const Actor *from, Actor *a, s32 margin) {
    matrix_push();
    for (Actor *b = from->next, *next; b; b = next) {
        const Reach *r = &b->reach; s32 meet;
        next = b->next;
        if (b->turn.y) {
            Vertex v = from_middle(&a->at, b); s32 to[3];
            view_reset(); view_turn_y((s16)(-b->turn.y & 0xfff)); point_seen(&v, to);
            meet = within(to[2], r->z0 - margin, r->z1 + margin) && within(to[0], r->x0 - margin, r->x1 + margin) && within(to[1], r->y0 - margin, r->y1 + margin);
        } else meet = within(a->at.z, (s16)(b->at.z + r->z0 - margin), (s16)(b->at.z + r->z1 + margin)) && within(a->at.x, (s16)(b->at.x + r->x0 - margin), (s16)(b->at.x + r->x1 + margin))
                   && within(a->at.y, (s16)(b->at.y + r->y0 - margin), (s16)(b->at.y + r->y1 + margin));
        if (meet) { a->near = b; matrix_pop(); return 1; }
    }
    matrix_pop();
    return 0;
}
/* which side of a wall a came from (0 -x, 1 -z, 2 +x, 3 +z), and the direction it bounces to */
s32 bounce(const Actor *a, const Actor *wall, s32 *side_) {
    Vertex v = from_middle(&a->old, wall); s32 to[3], angle;
    if (wall->turn.y) { matrix_push(); view_reset(); view_turn_y((s16)(-wall->turn.y & 0xfff)); point_seen(&v, to); matrix_pop(); }
    else { to[0] = a->old.x - wall->at.x; to[1] = a->old.y - wall->at.y; to[2] = a->old.z - wall->at.z; }
    s32 x = to[0] < 0 ? -to[0] : to[0], z = to[2] < 0 ? -to[2] : to[2];
    if (x < z) { angle = wall->turn.y + 0x400; *side_ = to[2] < 0 ? 1 : 3; } else { angle = wall->turn.y; *side_ = to[0] < 0 ? 0 : 2; }
    return (angle + angle - a->turn.y) & 0xfff;
}
/* moves a out of a wall, over the side it came from */
void push_out(Actor *a, const Actor *wall, s32 from, s32 margin) {
    const Reach *r = &wall->reach;
    if (wall->turn.y) {
        Vertex v = from_middle(&a->at, wall); s32 to[3];
        matrix_push();
        view_reset(); view_turn_y((s16)(-wall->turn.y & 0xfff)); point_seen(&v, to);
        if (from == 1 && to[2] > r->z0 - margin) to[2] = r->z0 - margin;
        if (from == 3 && to[2] < r->z1 + margin) to[2] = r->z1 + margin;
        if (from == 0 && to[0] > r->x0 - margin) to[0] = r->x0 - margin;
        if (from == 2 && to[0] < r->x1 + margin) to[0] = r->x1 + margin;
        v.x = (s16)to[0]; v.y = (s16)to[1]; v.z = (s16)to[2];
        view_reset(); view_turn_y((s16)(wall->turn.y & 0xfff)); point_seen(&v, to);
        a->at.x = (s16)(to[0] + wall->at.x); a->at.y = (s16)(to[1] + wall->at.y); a->at.z = (s16)(to[2] + wall->at.z);
        matrix_pop();
    } else {
        s32 x = wall->at.x, z = wall->at.z;
        if (from == 1 && a->at.z > z + r->z0 - margin) a->at.z = (s16)(z + r->z0 - margin);
        if (from == 3 && a->at.z < z + r->z1 + margin) a->at.z = (s16)(z + r->z1 + margin);
        if (from == 0 && a->at.x > x + r->x0 - margin) a->at.x = (s16)(x + r->x0 - margin);
        if (from == 2 && a->at.x < x + r->x1 + margin) a->at.x = (s16)(x + r->x1 + margin);
    }
}
void seen_set(Actor *a) { a->seen.x = a->at.x; a->seen.y = a->at.y; a->seen.z = a->at.z; }
void old_set(Actor *a) { a->old.x = a->at.x; a->old.y = a->at.y; a->old.z = a->at.z; }
void old_back(Actor *a) { a->at.x = a->old.x; a->at.y = a->old.y; a->at.z = a->old.z; }
s32 off_field(const Actor *a, s32 limit) { return a->at.x > limit || a->at.x < -limit || a->at.z > limit || a->at.z < -limit; }
/* a flat copy of a thing on the ground */
void shadow_draw(const Actor *a, s16 model) {
    static const Vertex middle = { 0, 0, 0, 0 }; Vertex v = { a->at.x, 0, a->at.z, 0 }; s32 at[3];
    view_set(&scene_view); point_seen(&v, at); view_turn_y(a->turn.y); view_place(at);
    point_seen(&middle, at);
    if (at[2] >= 16) model_add(&models[model]);
}

/* ---- steps ---- */
void film_step(Actor *a) {
    if (++a->film_timer > a->film[a->film_at]) { a->film_timer = 0; if (a->film[++a->film_at] < 0) { a->a8 = 0; a->shape = 0; a->flags |= A_GONE; } }
    a->at.x = (s16)(a->at.x + a->speed.x); a->at.z = (s16)(a->at.z + a->speed.z);
}
void bang_step(Actor *a) {
    a->flags |= A_FROM_FIRST | A_FROM_SECOND;
    if (++a->timer > 20) a->flags |= A_GONE;
    if (++a->step_timer > 7) { a->step_timer = 0; a->picture++; }
}
void still_step(Actor *a) { (void)a; }
void drift_step(Actor *a) { a->at.x = (s16)(a->at.x + 40); }
void turn_step(Actor *a) { a->turn.y = (s16)((a->turn.y + 4) & 0xfff); }
void text_step(Actor *a) { if (--a->timer < 0) a->flags |= A_GONE; small_text_draw(a->text, a->at.x, a->at.y, a->at.z, a->at.z); }
static void come_nearer(Actor *a) { a->at.z = (s16)(a->at.z + 128); if (a->at.z >= -99) a->flags |= A_GONE; }
void tumble_step(Actor *a) { a->turn.y = (s16)((a->turn.y + 32) & 0xfff); a->turn.x = (s16)((a->turn.x + 32) & 0xfff); a->turn.z = (s16)((a->turn.z + 32) & 0xfff); come_nearer(a); }
void star_step(Actor *a) {
    u32 *p = packet_room(3);
    p[0] = 0x02000000; project_corner(&a->at); p[1] = 0x68a0a0a0; p[2] = projected_xy(2);
    packet_add(order_slots + 2045, p);
    come_nearer(a);
}
/* a prize: makes the tank that takes it quicker, or lets it fire twice at a time */
void prize_step(Actor *a) {
    static const Vertex upright = { 0x400, 0, 0, 0 }, place = { 0, 0, 0x280, 1 };
    if (++a->step_timer > 16) { a->step_timer = 0; if (++a->film_at > 2) a->film_at = 0; }
    if (!(a->flags & A_HIT) || !(a->hit->flags & A_TANK)) return;
    sound_a = 13; sound_b = 14; a->flags |= A_GONE; game_flags |= F_NEW_WORDS;
    s32 second = (a->hit->flags & A_SECOND) != 0, own = second == (is_second != 0);
    Actor *tank = second ? tank_two : tank_one;
    if (a->colours == 0 && tank->power > 0) { tank->strength = (s16)((speed_level + 2) * 0xc0); if (own) letters_fly("SPEED UP", &place, &upright, 120); }
    if (a->colours == 1) { if (tank->shots_most == 1) tank->shots_most++; if (own) letters_fly("POWER UP", &place, &upright, 120); }
}
static Actor *smoke(s16 x, s16 y, s16 z) { Actor *a = actor_new_here(&bang_kind, flying, x, y, z); a->at.y = 300; a->size = 0x80; return a; }
/* a small thing that a shot breaks; now and then a prize is left */
void breakable_step(Actor *a) {
    if (!(a->flags & A_HIT)) return;
    a->flags &= ~(u32)A_HIT;
    if (!(a->hit->flags & A_SHOT)) return;
    a->flags |= A_GONE;
    smoke((s16)(a->at.x - 20), a->at.y, a->at.z);
    sound_c = 9; sound_d = 10;
    if (chance_next() & 1) { Actor *p = actor_new_here(&prize_kind, extras, a->at.x, a->at.y, a->at.z); p->colours = (s16)(chance_next() & 1); }
}
/* a building that blows up to all sides */
void building_step(Actor *a) {
    if (!(a->flags & A_HIT) || !(a->hit->flags & A_SHOT)) return;
    s16 x = a->at.x, y = a->at.y, z = a->at.z, speed = a->flags & A_WIDE ? 90 : 50;
    smoke((s16)(x - 20), y, z)->speed.x = (s16)-speed;
    smoke((s16)(x + 20), y, z)->speed.x = speed;
    smoke(x, y, (s16)(z - 20))->speed.z = (s16)-speed;
    smoke(x, y, (s16)(z + 20))->speed.z = speed;
    sound_a = 9; sound_b = 10; a->flags |= A_GONE;
}
/* a tank falls apart; the player looks along with the last part of their own */
void parts_fly(const Actor *a) {
    Actor *p = 0;
    for (int i = 0; i < 8; i++) {
        p = actor_new_at(&a->at, &part_kind, flying);
        p->picture = (s16)(a->which * 3 + 55 + chance_next() % 3);
        p->turn.y = (s16)(chance_next() & 0xfff);
        p->speed.y = (s16)(-40 - (s32)(chance_next() & 31));
        p->strength = (s16)(30 - (chance_next() & 31));
    }
    if (((a->flags & A_SECOND) != 0) == (is_second != 0)) p->flags |= A_WATCHED;
}
void part_step(Actor *a) {
    if (++a->timer > 600) a->flags |= A_OVER;
    if (a->flags & A_HIT) {
        const Actor *wall = a->hit;
        a->flags &= ~(u32)A_HIT;
        if (wall->flags & A_STANDING) {
            if (++a->bounces > 10) a->flags |= A_OVER;
            if (-a->old.y < -wall->at.y - wall->reach.y0 - a->reach.y0 && a->speed.y > 0) a->speed.y = -20;
            else { s32 from; a->turn.y = (s16)bounce(a, wall, &from); push_out(a, wall, from, a->reach.x0); }
            old_back(a);
        }
    }
    old_set(a);
    if (a->step_timer == 0) go_ahead(a, 30);
    a->at.y = (s16)(a->at.y - a->speed.y); a->speed.y++;
    a->turn.x = (s16)(a->turn.x + 128); a->turn.z = (s16)(a->turn.z + 128);
    if (a->at.y < 0) { sound_a = 9; a->at.y = 0; sound_b = 10; a->flags |= A_OVER; }
    if (off_field(a, 0x2000)) a->flags |= A_OVER;
    if (a->flags & A_OVER) { a->flags |= A_GONE; actor_new_here(&bang_kind_small, extras, a->at.x, a->at.y, a->at.z); }
    if (a->flags & A_WATCHED) {
        view_places[0][0] = -a->at.x; view_places[0][1] = -a->at.y; view_places[0][2] = -a->at.z;
        view_turns[0].x = 0; view_turns[0].z = 0; view_offsets[0][1] = 0; view_offsets[0][2] = 400;
        view_turns[0].y = a->at.x;
    }
}
