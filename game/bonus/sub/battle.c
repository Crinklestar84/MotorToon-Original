/* Submarine-X: what the things on the sea do: marks, bombs, splashes, holes, smoke and the moving eye. */
#include "sub.h"
enum { P_HOLE = 24, P_HOLE_NEAR, P_HOLE_HIT };          /* models of a square that was hit: water, near a unit, smoking */
enum { P_AIMS = 30, P_FIRES };
Actor *actor_new(const Kind *k, Actor *list) {
    Actor *a = actor_add(list);
    if (!a) return 0;
    a->step = k->step; a->at.x = k->x; a->at.y = k->y; a->at.z = k->z;
    a->size.x = k->size_x; a->size.y = k->size_y; a->size.z = k->size_z;
    a->drawn = k->drawn; a->flags = k->flags;
    a->grow_out = 0; a->grow_up = 0; a->timer = 0; a->step_timer = 0; a->turns = 0; a->out = 0; a->whose = 0; a->stock = 0;
    a->speed.x = 0; a->speed.y = 0; a->speed.z = 0; a->x = 0; a->y = 0;
    a->picture = 0; a->unused_7a = 0; a->film_at = 0; a->unused_7e = 0; a->unused_7c = 0; a->phase = 0;
    a->model = k->picture;
    if (a->drawn == K_PICTURE) {
        a->picture = k->picture;
        if (a->flags & A_FILM) { a->picture = films[k->picture][0]; a->film_end = films[k->picture][1]; }
    }
    return a;
}
/* every thing does what it does; those that are gone leave the list */
s16 actors_step(Actor *list) {
    s16 count = 0;
    for (Actor *a = list->next, *next; a; a = next) {
        next = a->next; count++;
        if (a->flags & A_GONE) actor_remove(a); else call_draw(a->step, a);
    }
    return count;
}
static s16 square_at(s16 which, s16 most) { return (s16)((which - most / 2) * 2048 + 1024); }
static void put_on_square(Actor *a) { a->at.y = 0; a->at.x = square_at(a->x, field_w); a->at.z = square_at(a->y, field_h); }
static s16 length(s16 v) { return (s16)(v < 0 ? -v : v); }
/* The eye moves to a new place. goals: for its turn, its place and the point it looks at, x, y and z: how quickly, and where to. */
Actor *flight_start(const Goal *goals) {
    u32 was = game_flags; Actor *a;
    game_flags &= ~(u32)F_ARRIVED;
    if (was & F_FLYING) flight->flags |= A_GONE;
    game_flags |= F_FLYING;
    a = actor_new(&flight_kind, extras); flight = a;
    if (!a) return 0;
    a->at.x = goals[6][1]; a->at.y = goals[7][1]; a->at.z = goals[8][1];
    for (int i = 0; i < 9; i++) for (int j = 0; j < 2; j++) a->goals[i][j] = goals[i][j];
    for (int i = 0; i < 3; i++) {                         /* the short way round */
        const s16 *now = &view_turns[0].x; s16 *by = &a->goals[i][0], to_go = (s16)((a->goals[i][1] & 0xfff) - (now[i] & 0xfff));
        *by = length(*by);
        a->left[i] = length(to_go);
        if (a->left[i] > 0x800) { a->left[i] = (s16)(0x1000 - a->left[i]); *by = (s16)-*by; }
        if (to_go < 0) *by = (s16)-*by;
    }
    for (int i = 0; i < 6; i++) {
        s32 now = i < 3 ? view_places[0][i] : view_middles[0][i - 3]; s16 *g = a->goals[3 + i];
        g[0] = length(g[0]);
        if (g[1] < now) g[0] = (s16)-g[0];
    }
    return a;
}
void flight_step(void *state) {
    Actor *a = state; s32 arrived = 0;
    for (int i = 0; i < 3; i++) {
        s16 *now = &view_turns[0].x + i, by = a->goals[i][0];
        if (!by) { arrived++; continue; }
        *now += by; a->left[i] -= length(by);
        if (a->left[i] < 0) { arrived++; *now = a->goals[i][1]; a->left[i] = 0; }
    }
    for (int i = 0; i < 6; i++) {
        s32 *now = i < 3 ? &view_places[0][i] : &view_middles[0][i - 3]; const s16 *g = a->goals[3 + i];
        if (g[0]) { *now += g[0]; if (g[0] > 0 ? *now < g[1] : g[1] < *now) continue; *now = g[1]; }
        arrived++;
    }
    if (arrived == 9) { game_flags = (game_flags & ~(u32)F_FLYING) | F_ARRIVED; a->flags |= A_GONE; }
}
/* a bomb flies to the square of a mark, while the eye goes to see it */
void bomb_start(s16 whose, const Actor *from) {
    Actor *a = actor_new(&bomb_kind, whose ? seconds : firsts); s16 to_x, angle; s32 pictures_long;
    if (!a) return;
    a->whose = whose; a->x = from->x; a->y = from->y;
    a->at.y = 0x2400; a->at.z = -0x5000; a->at.x = 0;
    to_x = square_at(from->x, field_w);
    angle = (s16)direction(-0x5000, a->at.x, square_at(from->y, field_h), to_x);
    a->size.y = angle; a->size.x = 0x100;
    a->speed.x = (s16)(sine(angle) / 8); a->speed.z = (s16)(cosine(angle) / 8);
    pictures_long = (a->at.x - to_x) / a->speed.x; if (pictures_long < 0) pictures_long = -pictures_long;
    a->timer = pictures_long - 2; a->speed.y = (s16)(-0x2000 / a->timer);
    view_middles[0][0] = 0x2800 - (s32)(chance_next() % 0x5000); view_middles[0][2] = 0x2800 - (s32)(chance_next() % 0x5000);
    view_places[0][2] = (s32)(chance_next() & 0x1fff); view_places[0][1] = (s32)((chance_next() & 0x1ff) + 800);
    view_turns[0].x = (s16)((chance_next() & 0xff) - 0x80);
    bomb_goals[4][1] = (s16)((chance_next() & 0x1ff) + 0x200); bomb_goals[5][1] = 0;
    bomb_goals[4][0] = (s16)(view_places[0][1] / 20); bomb_goals[5][0] = (s16)(view_places[0][2] / 20);
    flight_start(bomb_goals);
    game_flags |= F_BOMB; turns_done++;
}
enum { MISSED, NEARLY, HIT };
/* what a bomb has done: marks the square and leaves a hole there */
s32 hole_make(s16 whose, const Actor *from, Actor *list) {
    Square *q = &fields[whose != 0][from->x][from->y]; u8 unit = q->unit; s32 outcome = MISSED; Actor *a;
    hole_kind.picture = P_HOLE;
    if (sides_taken(fields[whose != 0], from->x, from->y)) { hole_kind.picture = P_HOLE_NEAR; outcome = NEARLY; q->flags |= Q_EDGE; }
    if (unit) { hole_kind.picture = P_HOLE_HIT; units[whose != 0][unit - 1].left--; outcome = HIT; }
    if ((a = actor_new(&hole_kind, list)) != 0) {
        a->at.x = from->at.x; a->at.y = from->at.y; a->at.z = from->at.z;
        a->whose = whose; a->x = from->x; a->y = from->y; a->turn = turns_done;
    }
    q->unit = 0; q->flags = (u8)((q->flags | Q_HIT) & ~Q_TAKEN);
    if (whose) squares_second = (s16)squares_count(fields[1]);
    squares_first = (s16)squares_count(fields[0]);
    return outcome;
}
s32 splash_make(s16 whose, const Actor *from, Actor *list) {
    Column *f = fields[whose != 0]; u8 unit = f[from->x][from->y].unit; s32 outcome = MISSED; Actor *a;
    splash_kind.picture = 20; sound_c = 14; sound_d = 15;
    if (sides_taken(f, from->x, from->y)) outcome = NEARLY;
    if (unit) { outcome = HIT; splash_kind.picture = 22; sound_c = 9; sound_d = 10; }
    if ((a = actor_new(&splash_kind, list)) != 0) {
        a->at.x = from->at.x; a->at.y = from->at.y; a->at.z = from->at.z;
        a->whose = whose; a->x = from->x; a->y = from->y; a->timer = 0;
    }
    return outcome;
}
void bomb_step(void *state) {
    static const Vertex at = { 0, 0, 1000, 0 }, lean = { 0x400, 0, 0, 0 }; static const char words[3][8] = { "MISS", "NEARLY", "HIT" };
    Actor *a = state;
    view_turns[0].y = (s16)(-direction((s16)-view_middles[0][2], (s16)-view_middles[0][0], a->at.z, a->at.x) & 0xfff);
    if (a->timer) {
        a->at.x += a->speed.x; a->at.y += a->speed.y; a->at.z += a->speed.z;
        if (--a->timer) return;
        put_on_square(a); a->drawn = K_NONE;
        a->whose = (s16)splash_make(a->whose != 0, a, a->whose ? seconds : firsts);           /* from now on: what happened */
        unused_c38 = 1;
        return;
    }
    if (a->whose >= MISSED && a->whose <= HIT) letters_draw(words[a->whose], &at, &lean);
    if (a->out == 0) { if (a->whose == MISSED) sound_a = 7; if (a->whose == NEARLY) sound_a = 8; if (a->whose == HIT) sound_a = 6; }
    if (++a->out > 60 && !(game_flags & F_FLYING)) { game_flags &= ~(u32)F_BOMB; a->flags |= A_GONE; view_begin(); }
}
void splash_step(void *state) {
    Actor *a = state;
    if (a->timer == 0) { a->grow_out += 0x200; if (a->grow_out > 0x1000) { a->grow_out = 0x1000; a->timer = 1; } }
    if (a->timer == 1) { a->grow_up += 0x200; if (a->grow_up > 0x1000) a->timer = 2; }
    if (a->timer == 2) { a->grow_up -= 0x100; if (a->grow_up < 0) a->timer = 3; }
    if (a->timer == 3) { a->grow_out -= 0x200; if (a->grow_out < 0) a->timer = 4; }
    if (a->timer != 4) return;
    put_on_square(a); a->drawn = K_NONE; a->flags |= A_GONE;
    a->whose = (s16)hole_make(a->whose != 0, a, a->whose ? seconds : firsts);
}
/* a square that was hit smokes for six more turns */
void hole_step(void *state) {
    Actor *a = state, *smoke;
    if (a->turn != turns_done) { a->turn = turns_done; a->turns++; }
    if (a->turns < 7 && a->model == P_HOLE_HIT && --a->step_timer < 0) {
        a->step_timer = 16;
        if ((smoke = actor_new(&smoke_kind, a->whose ? seconds : firsts)) != 0) { smoke->at.x = a->at.x; smoke->at.y = a->at.y; smoke->at.z = a->at.z; }
    }
    if (a->model == P_HOLE_NEAR && !(fields[a->whose != 0][a->x][a->y].flags & Q_EDGE)) a->model = P_HOLE;
}
void smoke_step(void *state) {
    Actor *a = state;
    a->picture = 12;
    if (--a->timer < 0) { a->timer = 3; a->film_at = (s16)(chance_next() & 3); }
    a->at.y += 32;
    a->at.x += (s16)((32 - (s32)(chance_next() & 63)) * 2);
    a->at.z += (s16)((32 - (s32)(chance_next() & 63)) * 2);
    if (++a->step_timer > 120) a->flags |= A_GONE;
}
/* 1 while a mark may move; with no shots left, or the battle over, it goes away */
static s32 mark_waits(Actor *a, u32 done) {
    if (game_flags & F_OVER) { a->flags |= A_GONE; return 0; }
    if (game_flags & F_BOMB) return 0;
    if (a->stock <= 0) { game_flags |= done; a->flags |= A_GONE; return 0; }
    return 1;
}
/* the player's mark on the other one's field */
void attack_mark_step(void *state) {
    Actor *a = state;
    if (!mark_waits(a, F_ATTACK_DONE)) return;
    a->picture = P_AIMS;
    mark_move(a, 1, 1); put_on_square(a);
    attack_x = a->x; attack_y = a->y;
    shots_draw(a->stock);
    if (!(pads_new & P_YES)) return;
    a->picture = P_FIRES; sound_a = 31;
    if (!(fields[1][a->x][a->y].flags & Q_HIT)) { bomb_start(1, a); a->stock--; }
}
/* the other player's, through the cable */
void rival_mark_step(void *state) {
    Actor *a = state; u32 b;
    if (!mark_waits(a, F_RIVAL_DONE)) return;
    b = pads_new >> 16;
    mark_move(a, 1, 1); put_on_square(a);
    rival_x = a->x; rival_y = a->y;
    shots_draw(a->stock);
    if (!(b & P_YES)) return;
    if (!(fields[0][a->x][a->y].flags & Q_HIT)) { bomb_start(0, a); a->stock--; }
    sound_a = 12; sound_b = 13;
}
/* the computer's: it shows some other squares before it goes to the one it wants */
void computer_mark_step(void *state) {
    Actor *a = state;
    if (!mark_waits(a, F_RIVAL_DONE)) return;
    if (a->step_timer == 0) { a->timer = aim_choose(&a->aim_x, &a->aim_y); a->step_timer = (s32)(chance_next() & 3) + 2; a->turns = 15; }
    a->picture = a->step_timer < 2 ? P_FIRES : P_AIMS;
    shots_draw(a->stock);
    if (--a->turns < 0) {
        sound_a = 11; a->turns = 15;
        do { a->x = (s16)(chance_next() % 10); a->y = (s16)(chance_next() % 10); } while (fields[0][a->x][a->y].flags & Q_HIT);
        if (--a->step_timer < 2) { a->turns = 30; a->x = a->aim_x; a->y = a->aim_y; }
        if (a->step_timer == 0) {
            a->x = a->aim_x; a->y = a->aim_y;
            bomb_start(0, a); a->stock--;
            if (squares_first == 0 || squares_second == 0) a->stock = -1;
        }
    }
    put_on_square(a);
    rival_x = a->x; rival_y = a->y;
}
/* putting down the units, one after the other */
void place_mark_step(void *state) {
    Actor *a = state; s16 which = a->whose; const s32 of = a->second != 0; UnitKind *k = &unit_kinds[of][which]; u32 b = of ? pads_new >> 16 : pads_new;
    if (b & P_NO) { k->turned ^= 1; sound_a = 12; sound_b = 13; }
    mark_move(a, k->turned ? k->h : k->w, k->turned ? k->w : k->h);
    put_on_square(a);
    if (!of || cheat) unit_shadow_draw(k, which, a->x, a->y);
    if (!(b & P_YES) || !unit_try(a, fields[of], of ? placed_second : placed_first, unit_kinds[of])) return;
    a->stock--; a->whose++;
    unit_set(&units[of][which], unit_kinds[of], which, a->x, a->y);
    if (of) placed_second++; else placed_first++;
    sound_a = 12; sound_b = 13;
    if (a->stock > 0) return;
    players_placing--;
    if (!of) game_flags |= F_WAIT;
    a->flags |= A_GONE;
}
