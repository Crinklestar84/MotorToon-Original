/* Tank Combat: what a tank fires: two kinds of shots, one that flies high, one that is steered, and one that waits. */
#include "tank.h"
/* forward, as far as `speed` */
void go_ahead(Actor *a, s16 speed) {
    Vertex turn = { 0, (s16)(a->turn.y & 0xfff), 0, 0 }, ahead = { 0, 0, speed, 0 }; Matrix m; s32 by[3];
    matrix_turn(&turn, &m); point_turned(by, &ahead, &m);
    a->at.x = (s16)(a->at.x + by[0]); a->at.z = (s16)(a->at.z + by[2]);
}
static s16 speed_of(s32 v) { return (s16)((speed_level + 2) * v / 2); }
static const TankData *data_of(const Actor *shot) { return &tank_data[shot->owner->which]; }
static Actor *bang(const Actor *a, Actor *list) { return actor_new_here(&bang_kind, list, a->at.x, a->at.y, a->at.z); }
static void bang_after_shot(const Actor *a, s32 own) { Actor *b = bang(a, flying); if (own) b->flags &= ~(u32)A_SHOT; sound_a = 20; }
/* whether a shot has hit the tank that did not fire it, or now may hit its own */
static s32 hit_tank(const Actor *a) { return (a->flags & (a->hit->flags & A_SECOND ? A_FROM_FIRST : A_FROM_SECOND)) != 0; }
static void ring(const Actor *wall) { sound_d = 17; if (wall->flags & A_RINGS_LOW) sound_d = 18; if (wall->flags & A_RINGS_HIGH) sound_d = 19; }
static void shot_counted(Actor *owner) { if (--owner->shots < 0) owner->shots = 0; }

/* bounces off the walls */
void shot_step(Actor *a) {
    s32 own = 0;
    if (++a->timer > 240) a->flags |= A_GONE;
    if (a->flags & A_HIT) {
        a->flags &= ~(u32)A_HIT;
        if (++a->bounces > 10) a->flags |= A_OVER;
        if (a->hit->flags & A_TANK) { if (hit_tank(a)) { own = 1; a->flags |= A_GONE; } }
        else { s32 from; a->flags |= A_FROM_FIRST | A_FROM_SECOND; a->turn.y = (s16)bounce(a, a->hit, &from); ring(a->hit); old_back(a); }
    }
    old_set(a);
    go_ahead(a, speed_of(data_of(a)->shot));
    if (off_field(a, 0x2000)) a->flags |= A_GONE;
    if (a->flags & A_GONE) { shot_counted(a->owner); bang_after_shot(a, own); }
    seen_set(a);
    shadow_draw(a, 73);
}
/* the direct ones stop at everything: returns whether a tank was hit */
static s32 stopped(Actor *a) {
    if (!(a->flags & A_HIT)) return 0;
    a->flags &= ~(u32)A_HIT;
    if (!(a->hit->flags & A_TANK)) { a->flags |= A_OVER; return 0; }
    if (!hit_tank(a)) return 0;
    a->flags |= A_OVER;
    return 1;
}
void fast_shot_step(Actor *a) {
    if (++a->timer > 240) a->flags |= A_OVER;
    s32 own = stopped(a);
    old_set(a);
    go_ahead(a, speed_of(data_of(a)->fast));
    if (off_field(a, 0x2000)) a->flags |= A_OVER;
    if (a->flags & A_OVER) { a->flags |= A_GONE; shot_counted(a->owner); bang_after_shot(a, own); }
    seen_set(a);
    shadow_draw(a, 74);
}
static void high_shot_hits(Actor *a) {
    const Actor *wall = a->hit; s32 from;
    a->flags &= ~(u32)A_HIT;
    if (++a->bounces > 10) a->flags |= A_OVER;
    if (wall->flags & A_TANK) { if (a->flags & (a->owner->flags & A_SECOND ? A_FROM_FIRST : A_FROM_SECOND)) a->flags |= A_OVER; return; }
    a->flags |= A_FROM_FIRST | A_FROM_SECOND;
    if (-a->old.y < -wall->at.y - wall->reach.y0 - a->reach.y0 && a->speed.y > 0) { a->speed.y = -20; if (!(a->flags & A_LANDED)) ring(wall); return; }
    a->turn.y = (s16)bounce(a, wall, &from);
    if (!(a->flags & A_LANDED)) ring(wall);
    old_back(a);
    push_out(a, wall, from, a->reach.x0);
}
/* flies up and comes down; its tank looks along and steers it */
void high_shot_step(Actor *a) {
    Actor *owner = a->owner; s32 second = (owner->flags & A_SECOND) != 0, view = second != (is_second != 0); u16 held = (u16)(view ? pads >> 16 : pads);
    if (held & P_LEFT) a->turn.y = (s16)(a->turn.y - (speed_level + 2) * 2);
    if (held & P_RIGHT) a->turn.y = (s16)(a->turn.y + (speed_level + 2) * 2);
    if (a->timer == 0) { high_shot_turns[second].x = 0; high_shot_turns[second].z = 0; high_shot_turns[second].y = a->turn.y; }
    if (++a->timer > 600) a->flags |= A_OVER;
    if (a->step_timer > 2) a->flags |= A_OVER;
    if ((a->flags & (A_OVER | A_HIT)) == A_HIT && a->step_timer == 0) high_shot_hits(a);
    old_set(a);
    { s16 x = a->at.x, z = a->at.z; go_ahead(a, speed_of(data_of(a)->high_shot)); if (a->step_timer) { a->at.x = x; a->at.z = z; } }
    a->at.y = (s16)(a->at.y - a->speed.y); a->speed.y++;
    if (a->at.y < 0) {
        a->at.y = 0; a->flags |= A_LANDED;
        if (a->step_timer == 0) { a->shape = -1; bang(a, extras); sound_a = 20; }
        a->step_timer++;
    }
    if (off_field(a, 0x2000)) a->flags |= A_OVER;
    if (a->flags & A_OVER) {
        owner->flags &= ~(u32)A_AIMING; a->flags |= A_GONE; shot_counted(owner);
        if (a->step_timer == 0) { bang(a, extras); sound_a = 20; }
    }
    seen_set(a);
    Vertex *turn = &view_turns[view]; s32 *place = view_places[view], *offset = view_offsets[view];
    place[0] = -a->at.x; place[1] = -a->at.y; place[2] = -a->at.z;
    turn->x = (s16)(aim_heights[second] * -6 - (a->speed.y > 0 ? a->speed.y * 8 : 0)); turn->y = (s16)-high_shot_turns[second].y; turn->z = 0;
    a->turn.x = (s16)(-turn->x / 2);
    offset[1] = 0; offset[2] = aim_heights[second] * 16 + 400;
    shadow_draw(a, 72);
}
/* the player steers it, and sees what it sees */
void missile_step(Actor *a) {
    Actor *owner = a->owner; s32 second = (owner->flags & A_SECOND) != 0, view = second != (is_second != 0), own; u16 held = (u16)(view ? pads >> 16 : pads);
    Matrix m; Vertex ahead = { 0, 0, 0, 0 }; s32 by[3]; s16 *lean = &missile_leans[second];
    if (a->timer == 0) *lean = 0;
    if (++a->timer > 360) a->flags |= A_OVER;
    own = stopped(a);
    if (held & P_LEFT) a->turn.y = (s16)(a->turn.y - 2 - speed_level);
    if (held & P_RIGHT) a->turn.y = (s16)(a->turn.y + 2 + speed_level);
    if (!(held & (P_LEFT | P_RIGHT))) { if (*lean < 0) *lean += 2; if (*lean > 0) *lean -= 2; }
    old_set(a);
    matrix_turn(&a->turn, &m); ahead.z = speed_of(data_of(a)->missile); point_turned(by, &ahead, &m);
    a->at.x = (s16)(a->at.x + by[0]); a->at.z = (s16)(a->at.z + by[2]);
    if (off_field(a, 0x1f51)) a->flags |= A_OVER;
    if (a->flags & A_OVER) { owner->flags &= ~(u32)A_AIMING; owner->shots--; a->flags |= A_GONE; bang_after_shot(a, own); return; }
    Vertex *turn = &view_turns[view]; s32 *place = view_places[view], *offset = view_offsets[view];
    place[0] = -a->at.x; place[1] = -a->at.y; place[2] = -a->at.z;
    turn->x = (s16)-a->turn.x; turn->y = (s16)-a->turn.y; turn->z = (s16)(*lean / 2);
    offset[0] = 0; offset[1] = 60 - a->at.y; offset[2] = -160;
    shadow_draw(a, 75);
}
/* creeps ahead until something meets it or its button is pressed again */
void mine_step(Actor *a) {
    u16 now = (u16)((a->which != 0) != (is_second != 0) ? pads_new >> 16 : pads_new);
    if (++a->timer > 600) a->flags |= A_OVER;
    if (a->timer > 2 && now & 8) a->flags |= A_OVER;
    stopped(a);
    old_set(a);
    go_ahead(a, speed_of(data_of(a)->fast / 4));
    if (off_field(a, 0x2000)) a->flags |= A_OVER;
    if (a->flags & A_OVER) { a->flags |= A_GONE; a->owner->mine = 0; actor_new_here(&mine_bang_kind, flying, a->at.x, 0x100, a->at.z); sound_a = 20; }
    seen_set(a);
}
