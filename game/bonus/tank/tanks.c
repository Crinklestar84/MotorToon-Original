/* Tank Combat: the two tanks: driving, firing, being hit, and what the computer does with the second one. */
#include "tank.h"
/* the buttons of a tank and the view it is seen in; `lost`: it has no lives left */
typedef struct { u16 held, now; s16 which; s32 lost; } Pads;
static Pads pads_of(Actor *a) {
    s32 second = (a->flags & A_SECOND) != 0, view = second != (is_second != 0);
    Pads p = { (u16)(view ? pads >> 16 : pads), (u16)(view ? pads_new >> 16 : pads_new), (s16)second, 0 };
    now_side = (s16)view; now_second = (s16)second;
    if ((second ? lives_second : lives_first) <= 0) a->flags |= A_LOST;
    a->shape = a->flags & (A_OVER | A_LOST) ? 0 : 1;
    p.lost = (a->flags & A_LOST) != 0;
    return p;
}
/* how fast it turns or drives follows the buttons slowly */
static s16 follow(s16 v, u16 held, u16 less, u16 more) {
    if (held & less) v = (s16)(v - 128);
    if (held & more) v = (s16)(v + 128);
    if (v > 4096) v = 4096;
    if (v < -4096) v = -4096;
    if (!(held & (less | more))) { if (v > 0) v = (s16)(v - 128); if (v < 0) v = (s16)(v + 128); }
    return v;
}
void tank_drive(Actor *a) {
    Pads p = pads_of(a);
    if (p.lost || a->out || a->flags & A_AIMING) return;
    const TankData *t = &tank_data[a->which]; s16 strength = a->strength; Matrix m; s32 way[3], by[3];
    if (!(p.held & 0x40)) a->flags |= A_READY;
    a->turning = follow(a->turning, p.held, P_LEFT, P_RIGHT);
    a->turn.y = (s16)((a->turn.y + a->turning * t->turn * strength / 0x100000) & 0xfff);
    Vertex turn = { 0, a->turn.y, 0, 0 }, ahead = { 0, 0, (s16)t->drive, 0 };
    matrix_turn(&turn, &m); point_turned(way, &ahead, &m);
    a->driving = follow(a->driving, p.held, P_DOWN, P_UP);
    for (int i = 0; i < 3; i++) by[i] = a->driving * way[i] * strength / 0x100000;
    a->at.x = (s16)(a->at.x + by[0]); a->at.y = (s16)(a->at.y + by[1]); a->at.z = (s16)(a->at.z + by[2]);
    seen_set(a);
}
/* a blinking arrow while the other tank is behind */
static void arrow_draw(const Actor *a, const Actor *other) {
    s32 behind = (a->turn.y & 0xfff) - (direction(a->at.z, a->at.x, other->at.z, other->at.x) & 0xfff), away = behind < 0 ? -behind : behind, blink = arrow_time / 16 % 3 * 32, right = away > 0x800;
    if (right) away = 0x1000 - away;
    if (behind < 0) right = 1;
    if (behind < -0x800) right = 0;
    if (away > 480) {
        s16 at[2] = { (s16)(right ? blink + 0x208 : 0x78 - blink), 160 };
        if (lives_second > 0 && lives_first > 0) sprite_flat(at, &pictures[right ? 36 : 35], 24, order_slots + 2);
        arrow_time++;
    } else arrow_time = 0;
}
static void keep_out(Actor *a, const Actor *of) { s32 from; bounce(a, of, &from); push_out(a, of, from, 350); }
void tank_step(Actor *a) {
    Pads p = pads_of(a);
    if (p.lost) return;
    s32 second = (a->flags & A_SECOND) != 0; const Actor *others = second ? firsts : seconds, *from = walls;
    view_offsets[now_side][0] = 0; view_offsets[now_side][1] = 200; view_offsets[now_side][2] = 0;
    a->picture = (s16)(a->flags & A_DAMAGED ? a->which + 50 : a->which);
    if (now_side == 0) arrow_draw(a, second ? tank_one : tank_two);
    if (a->flags & A_OVER) return;
    if (a->shots < 0) a->shots = 0;
    old_set(a);
    tank_drive(a);
    while (actor_near(from, a, 350)) { from = a->near; keep_out(a, from); }
    if (actor_near(others, a, 350)) keep_out(a, a->near);
    seen_set(a);
    if (a->at.x > 0x1ea2) a->at.x = 0x1ea2;
    if (a->at.x < -0x1ea2) a->at.x = -0x1ea2;
    if (a->at.z > 0x1ea2) a->at.z = 0x1ea2;
    if (a->at.z < -0x1ea2) a->at.z = -0x1ea2;
    a->turn.x = 0; a->turn.z = 0;
}
enum { SHOT, FAST_SHOT, HIGH_SHOT, MINE, MISSILE };                    /* in shot_kinds */
static Actor *fire(Actor *a, s32 kind, Actor *list, s16 height) {
    Actor *s = actor_new_here(&shot_kinds[kind], list, a->at.x, height, a->at.z);
    s->turn.x = a->turn.x; s->turn.y = a->turn.y; s->turn.z = a->turn.z; s->owner = a;
    s->flags |= a->flags & A_SECOND ? A_FROM_SECOND : A_FROM_FIRST;
    sound_c = kind == MINE ? 11 : 12;
    return s;
}
void tank_fire(Actor *a) {
    Pads p = pads_of(a);
    if (p.lost || !a->stock || a->flags & (A_OVER | A_AIMING) || a->out) return;
    s32 *aim = &aim_heights[p.which];
    if (p.held & 0x40 && a->flags & A_READY) {                         /* while it aims high, the view goes up */
        view_offsets[now_side][1] += *aim * 2; view_offsets[now_side][2] += *aim * 16;
        a->turn.x = (s16)(*aim * -2); view_turns[now_side].x = (s16)(view_turns[now_side].x - *aim * 8);
    }
    if (p.now & 0x20 && a->shots < a->shots_most) { a->shots++; fire(a, SHOT, flying, 80); }
    if (p.now & 0x80 && a->shots < a->shots_most) { a->shots++; fire(a, FAST_SHOT, flying, 80); }
    if (*aim > 80) *aim = 80;
    if (a->flags & A_READY) {
        if (p.held & 0x40) ++*aim;
        else {
            if (*aim != 20 && a->shots == 0) { a->shots++; a->flags |= A_AIMING; fire(a, HIGH_SHOT, flying, 80)->speed.y = (s16)-*aim; }
            *aim = 20;
        }
    }
    if (p.now & 0x10 && a->shots == 0) { *aim = 20; a->turn.x = 0; a->shots++; a->flags |= A_AIMING; fire(a, MISSILE, flying, 80); }
    if (p.now & 8 && a->mine == 0) { Actor *m = fire(a, MINE, p.which ? mines_second : mines_first, 0); m->which = p.which; a->mine = 1; }
}
/* after a while it comes back at a free place */
static void tank_return(Actor *a, s16 which) {
    a->out = 0; a->flags &= ~(u32)A_OVER;
    game_flags &= ~(now_second ? 2u : 1u);
    aim_heights[which] = 20; a->turning = 0; a->driving = 0;
    do {
        a->at.x = (s16)(6000 - (s32)(chance_next() % 12000)); a->at.y = 0; a->at.z = (s16)(6000 - (s32)(chance_next() % 12000));
        a->turn.y = (s16)(chance_next() & 0xfff);
        seen_set(a);
    } while (actor_near(walls, a, 350));
}
static void words(const char *text, s16 y) { static const Vertex upright = { 0x400, 0, 0, 0 }; Vertex at = { 0, y, 0x280, 1 }; letters_fly(text, &at, &upright, 240); }
static void tank_lost(Actor *a) {
    a->out = 127;
    if (now_second) lives_second--; else lives_first--;
    sound_b = 9; sound_c = 10;
    a->flags = (a->flags | A_OVER) & ~(u32)A_DAMAGED;
    parts_fly(a);
    actor_new_here(&fall_kind, flying, a->at.x, 300, a->at.z);
    game_flags |= F_NEW_WORDS;
    if ((now_side != 0) == (is_second != 0) ? lives_first <= 0 : lives_second <= 0) { words(now_side ? "YOU WON" : "YOU LOST", 0); sound_d = now_side ? 2 : 3; }
    else { words(now_side ? "ENEMY" : "YOU", 128); words("DIED", -128); }
}
void tank_after(Actor *a) {
    Pads p = pads_of(a);
    if (p.lost) return;
    tank_fire(a);
    if (!(a->flags & A_AIMING)) {
        s32 *place = view_places[now_side]; Vertex *turn = &view_turns[now_side];
        place[0] = -a->at.x; place[1] = -a->at.y; place[2] = -a->at.z;
        turn->x = a->turn.x; turn->y = (s16)-a->turn.y; turn->z = (s16)-a->turn.z;
        if ((is_second ? lives_first : lives_second) <= 0 && now_side == 0) {              /* won: the view moves away and around */
            a->film_timer++; view_offsets[0][2] += a->film_timer * 12; view_offsets[0][1] += a->film_timer * 2; view_turns[0].y = (s16)(view_turns[0].y + (a->film_timer << 5));
        }
    }
    if (a->flags & A_OVER) {
        a->at.y = 1000; a->shots_most = 1; a->shaking = 0; a->flags &= ~(u32)A_HIT; a->out--; a->strength = (s16)((speed_level + 2) << 7);
        if (a->out < 0) tank_return(a, p.which);
        return;
    }
    if (a->shaking) {
        view_offsets[now_side][0] = (s32)((0x80 - chance_next()) & 63) * 8;
        view_offsets[now_side][1] = (s32)((0x80 - chance_next()) & 63) * 4 + 200;
    }
    if (--a->shaking < 0) a->shaking = 0;
    if ((a->flags & (A_OVER | A_HIT)) != A_HIT) return;
    a->flags &= ~(u32)A_HIT;
    Actor *by = a->hit;
    if (!(by->flags & (now_second ? A_FROM_FIRST : A_FROM_SECOND)) || !(by->flags & A_SHOT)) return;
    by->flags &= ~(u32)A_SHOT;
    if (!(a->flags & A_DAMAGED)) { a->flags |= A_DAMAGED; a->shaking = 16; return; }
    tank_lost(a);
}

/* ---- the computer ---- */
static s16 turned_from(const Actor *a, s16 way) { return (s16)(a->turn.y - way); }
/* plan: 0 back, 1 ahead, 2 back and left, 3 back and right */
void computer_plan(s32 second, Actor *a) {
    u32 held = 0, now = 0; const Actor *other, *wall = walls; s16 way = 0, off; s32 blocked = 0;
    if ((s16)plan_time < 0) { plan_time = (s16)(random_number() & 0xff); plan = (u16)(random_number() % 3); }
    plan_time--;
    other = second ? tank_one : tank_two;
    if (!other->out) way = (s16)direction(a->at.z, a->at.x, other->at.z, other->at.x);
    if ((u16)(plan - 2) >= 2 && actor_near(flying, a, 2000)) {
        plan = (u16)((random_number() + 2) & 1);
        a->ammo--;
        if (stage >= 6 && a->ammo < 0) { a->wait = 20; now |= 8; a->ammo = (s16)((chance_next() & 7) * 64 + 64); }
    }
    off = turned_from(a, way);
    if ((off < 0 ? -off : off) >= 5) held |= (off & 0xfff) < 0x801 ? P_LEFT : P_RIGHT;
    else {
        while (actor_near(wall, a, 1500)) {
            wall = a->near; way = (s16)direction(a->at.z, a->at.x, wall->at.z, wall->at.x); off = turned_from(a, way);
            if ((off < 0 ? -off : off) < 0x200) blocked = 1;
        }
        if (--a->wait < 0) {
            a->wait = 0;
            if (!blocked) { a->wait = 6; s32 r = random_number() & 3; if (r == 0) now |= 0x20; if (r == 1) now |= 0x80; }
        }
    }
    if ((s16)plan == 1) held |= P_UP;
    if ((s16)plan == 0) held |= P_DOWN;
    if ((s16)plan == 2) held |= P_LEFT | P_DOWN;
    if ((s16)plan == 3) held |= P_RIGHT | P_DOWN;
    if (second) { pads = (u16)pads | held << 16; pads_new = (u16)pads_new | now << 16; }
    else { pads = (pads & 0xffff0000u) | held; pads_new = (pads_new & 0xffff0000u) | now; }
}
