/* The things a car can win on the reel and use against the others */
#include "game.h"
#define FAR_AHEAD 40000

#ifndef GP_R
void storms_clear(void) { storm_time = 0; storm_owner = -1; quake_time = 0; quake_owner = -1; }

/* After a quake all cars but the one that made it spin */
void storms_step(void) {
    if (storm_time > 0) { storm_time--; return; }
    if (quake_time <= 0 || --quake_time != 60) return;
    for (s32 i = 0; i < car_count; i++) if (i != quake_owner) car_spin(&cars[i], 60);
    quake_owner = -1;
}
s32 storm_start(s32 car) {
    if (storm_time) return -1;
    storm_time = 90; storm_owner = car; return 0;
}
s32 quake_start(s32 car) { quake_time = 90; quake_owner = car; return 0; }
#endif

void coin_take(Car *car) {
    if (car->coins >= 99) return;
    if (car->player == 0) play_sound(9);
    car->coins++;
}

/* Chooses what can be on the reel, by place, lap and distance, and starts it. Returns 0 when it runs. */
s32 item_reel(Car *car) {
    s32 laps, distance, place = car->rank;
    if (!reel_is_idle(car->player)) return -1;
    if (race_mode == 0 || race_mode == 1) {
        if (place == 1) {
            cars_lead(car, &cars[car_ranks[1]], &laps, &distance);
            if (laps > 0 || distance > FAR_AHEAD) place = 0;
        } else if (place == car_count) {
            cars_lead(&cars[car_ranks[car_count - 2]], car, &laps, &distance);
            if (laps > 0 || distance > FAR_AHEAD) place = car_count + 1;
        }
        if (place > 9) place = 9;
        s32 lap = car->lap == 0 ? 0 : car->lap > 0 ? car->lap - 1 : -1 - car->lap;
        const u8 *set = item_sets[lap * 2 + car->past_half][place];
        for (int i = 0; i < 3; i++) for (int k = 0; k < 8; k++) reel_choice[i][k] = item_triples[set[i]][k];
        reel_items(car->player, reel_choice, 3);
    } else if (race_mode == 4) {
        int music = race_music == 1 || race_music == 2 ? (int)race_music : 0, who;
        if (place == 1) cars_lead(car, &cars[car_ranks[1]], &laps, &distance); else cars_lead(&cars[car_ranks[0]], car, &laps, &distance);
        who = laps > 0 || distance > FAR_AHEAD ? (place == 1 ? 0 : 3) : place == 1 ? 1 : 2;
        reel_items(car->player, match_items[music][who], 16);
    } else if (race_mode != 3) return -1;
    return reel_start(car->player);
}

void item_say(s32 item, s32 car) { if (item_voice[item] != -1) play_sound_of(item_voice[item], car); }

void item_drop(Car *car) {
    if (car->item != ITEM_NONE) {
        car->item = ITEM_NONE;
        if (car->player != -1) reel_drop(car->player);
    }
    car->item_time = car->item_soon = 0;
}

static int fire(Car *car, s32 kind, s32 sound) {
    Weapon *w = &weapons[car->number];
    if (w->kind != -1) return 0;                            /* one at a time */
    w->kind = (s8)kind;
    weapon_fire(w, car);
    play_sound(sound);
    return 1;
}
static int show_effect(Car *car, s32 kind, const Position *place) {
    s32 n = effect_new(kind);
    if (n == -1) return 0;
    effect_start(&effects[n], place, car->number);
    return 1;
}
static int steal(Car *car) {
    s32 n = rival_find(car);
    if (n == -1 || cars[n].item == ITEM_NONE || cars[n].item_time > 0) { item_drop(car); return 0; }
    car->item = cars[n].item;
    reel_change(car->player, car->item);
    item_drop(&cars[n]);
    play_sound(0x1f);
    return 1;
}

void item_use(Car *car) {
    int mine = car->player == 0, used = 1;
    switch (car->item) {
    case ITEM_BULLETS: car->item_time = 18; return;         /* item_fire_step does the rest */
    case ITEM_STEAL: used = steal(car); goto done;
    case 1: used = fire(car, 0, 0x0c); break;
    case 2: used = fire(car, 1, 0x0b); break;
    case 5: used = fire(car, 2, 0x0f); break;
    case 11: used = fire(car, 3, 0x12); break;
    case 15: used = fire(car, 4, 0x14); break;
    case ITEM_DASH: car_dash(car); break;
    case ITEM_JUMP: car_jump(car); break;
    case ITEM_QUAKE: quake_start(car->number); play_sound(0x0d); break;
    case ITEM_STORM: used = storm_start(car->number) == 0; if (used) play_sound(0x1d); break;
    case ITEM_SHIELD: car->shield_time = 300; show_effect(car, 3, CAR_DRAWN(car)); if (mine) play_sound(0x1e); break;
    case ITEM_TRAP:
        used = show_effect(car, 4, CAR_SHADOW(car));
        if (used) play_sound(0x15);
        item_drop(car); goto done;
    case ITEM_BOOST:
        if (car->boosting < 4) { car->boosting++; car->boost += 2048; if (mine) play_sound(0x21); } else used = 0;
        item_drop(car); goto done;
    case ITEM_STAR:
        car->star_time = 300; car->dizzy_time = car->heavy_time = car->frozen_time = car->resized = 0; car->size = ONE;
        if (mine) play_sound(0x16);
        break;
    case ITEM_GROW: car->resized = 300; car->size = 6144; if (mine) play_sound(0x17); break;
    case ITEM_SHRINK: car->resized = 210; car->size = 3072; if (mine) play_sound(0x47); break;
    }
    if (used) item_drop(car);
done:
    if (!used && mine) play_sound(0x0a);
}

/* Three shots, 6 steps apart */
void item_fire_step(Car *car) {
    if (car->item_time == 0) return;
    if (car->item == ITEM_BULLETS && car->item_time <= 18 && car->item_time % 6 == 0)
        if (show_effect(car, 1, CAR_DRAWN(car)) && car->item_time == 18) play_sound(0x0e);
    if (--car->item_time == 0) item_drop(car);
}

void items_player(Car *car, const Buttons *b) {
    int mine = car->player == 0, use = 0;
    if (car->item == ITEM_NONE) {
        s32 won = reel_result(car->player);
        if (won != -1) { car->item = (s8)won; car->item_soon = 0; if (mine) item_say(car->item, car->number); }
    }
    if (b->item) {
        s32 sound = 0x0a;
        if (car->item_time) ;
        else if (car->item != ITEM_NONE) { use = 1; sound = -1; }
        else if (reel_stop(car->player) == 0) sound = 7;
        else if (car->coins && item_reel(car) == 0) { sound = 7; car->coins--; }
        if (mine && sound != -1) play_sound(sound);
    }
    if (car->item_soon && --car->item_soon == 0) use = 1;
    if (use) item_use(car);
    item_fire_step(car);
}

/* Is a player just ahead (1) or just behind (0) of a computer's car? */
s32 rival_near(Car *car) {
    s32 laps, distance, place = car->rank - 1;
    if (car_count == 1) return -1;
    if (place != 0) {
        Car *front = &cars[car_ranks[place - 1]];
        if (front->player != -1) {
            cars_lead(front, car, &laps, &distance);
            if (laps <= 0) { if (distance < 0) return -1; if (distance <= rival_near_distance) return 1; }
        }
    }
    if (place + 1 != car_count) {
        Car *behind = &cars[car_ranks[place + 1]];
        if (behind->player != -1) {
            cars_lead(car, behind, &laps, &distance);
            if (laps <= 0 && distance >= 0 && distance <= rival_near_distance) return 0;
        }
    }
    return -1;
}

/* Computer cars do not use the reel */
void items_computer(Car *car) {
    static const u8 wait[13] = { 78, 60, 60, 6, 6, 60, 0, 0, 0, 60, 0, 60, 6 };
    s32 place = car->rank - 1, laps, distance;
    if (car->item == ITEM_BULLETS) item_fire_step(car);
    else if (car->item == ITEM_READY) {
        s32 item = rival_near(car);
        if (item == -1) return;
        car->item = (s8)item;
        item_say(car->item, car->number);
        if (item >= 0 && item < 13 && wait[item]) car->item_time = wait[item];
    } else if (car->item == ITEM_NONE) {
        if (car->item_time) {
            if (--car->item_time) return;
            if (--car->item_count == 0) { car->item = ITEM_READY; car->item_count = (u8)car->item_wait; } else car->item_time = 30;
        } else if (car->coins && car_count >= 2) {
            if ((place != 0 && cars[car_ranks[place - 1]].player != -1) || (place + 1 != car_count && cars[car_ranks[place + 1]].player != -1)) { car->coins--; car->item_time = 30; }
        }
    } else if (car->item_time && --car->item_time == 0) {
        car->item_time = 1;
        if (place == 0) return;
        Car *front = &cars[car_ranks[place - 1]];
        if (front->player == 2) return;
        cars_lead(front, car, &laps, &distance);
        if (distance >= item_far_enough) item_use(car);
    }
}

/* ---- the reel of each player ---- */
enum { REEL_IDLE, REEL_COMES, REEL_STARTS, REEL_RUNS, REEL_SLOWS, REEL_STOPPED, REEL_FALLS, REEL_DONE };
static Reel *reel_of(s32 player) { return &reels[player == 2 ? 1 : player]; }
s32 reel_is_idle(s32 player) { return reels[player].state == REEL_IDLE; }
void reel_items(s32 player, const void *items, s32 count) { reels[player].count = (u16)count; reels[player].items = items; }
s32 reel_result(s32 player) { Reel *r = reel_of(player); return r->state == REEL_DONE ? r->result : -1; }
s32 reel_drop(s32 player) { Reel *r = reel_of(player); if (r->state != REEL_DONE) return -1; r->state = REEL_IDLE; return 0; }
s32 reel_change(s32 player, s32 item) { Reel *r = reel_of(player); if (r->state != REEL_DONE) return -1; r->result = (s16)item; return 0; }

void reel_clear(s32 player) { Reel *r = &reels[player]; r->steps = 0; r->state = REEL_IDLE; r->count = 3; r->items = first_items; }
void reels_clear(void) {
    reel_copy[1][0] = reel_copy[0][0]; reel_copy[1][1] = reel_copy[0][1];
    reel_clear(0); reel_clear(1);
}
s32 reel_start(s32 player) {
    Reel *r = reel_of(player);
    if (r->state != REEL_IDLE) return -1;
    r->angle = (r->steps & 7) << 9; r->state = REEL_COMES; r->speed = 15; r->offset = 120;
    r->showing = r->items + r->steps % r->count * 8;
    return 0;
}
s32 reel_stop(s32 player) {
    Reel *r = reel_of(player);
    if (r->state != REEL_RUNS) return -1;
    r->stopped = (s16)(((2048 - r->angle) & 4095) / 512); r->stop_angle = (2048 - 512 * r->stopped) & 4095;
    r->x = 520; r->y = 220; r->z = -918; r->fall = 0; r->state = REEL_SLOWS;
    r->result = r->showing[r->stopped];
    return 0;
}
void reels_step(s32 unused) {
    (void)unused;
    for (int i = 0; i < 2; i++) {
        Reel *r = &reels[i]; u16 before = r->angle;
        if (storm_time && i != cars[storm_owner].player) continue;          /* a storm stops the others */
        r->steps++;
        switch (r->state) {
        case REEL_COMES: r->offset -= r->speed; if (--r->speed == 0) r->state = REEL_STARTS; continue;
        case REEL_STARTS:
            r->speed += 15; if (r->speed >= 150) r->state = REEL_RUNS;
            r->time = 120; r->angle = (r->angle + r->speed) & 4095;
            break;
        case REEL_RUNS: r->angle = (r->angle + r->speed) & 4095; if (--r->time == 0) reel_stop(i); break;
        case REEL_SLOWS:
            if (r->speed > 30) r->speed -= 3;
            r->angle = (r->angle + r->speed) & 4095;
            if (r->speed <= 90 && r->angle >= r->stop_angle && r->angle < r->speed + r->stop_angle) { r->angle = r->stop_angle; r->time = 15; r->state = REEL_STOPPED; }
            break;
        case REEL_STOPPED: if (--r->time == 0) { r->speed = 0; r->state = REEL_FALLS; r->bounces = 2; } continue;
        case REEL_FALLS:                                    /* the reel leaves; what was won falls down and bounces */
            if (r->speed < 15) { r->speed++; r->offset += r->speed; }
            r->fall += 4; r->time++;
            r->x -= 31; r->y = (s16)(r->y - r->fall); r->z += 19;
            if (r->fall == 0 || r->y >= -185) continue;
            r->fall = (u16)-(r->fall >> 1);
            if (--r->bounces) { play_sound(8); continue; }
            r->x = -358; r->y = -185; r->z = -512; r->state = REEL_DONE; r->turn = 0;
            continue;
        case REEL_DONE: r->turn = (r->turn + 64) & 4095; continue;
        default: continue;
        }
        if (before >> 9 != r->angle >> 9) play_sound(8);
    }
}
void reel_draw(void) {
    const Reel *r = &reels[0]; u16 state = r->state;
    if (state == REEL_IDLE) return;
    if (state == REEL_DONE) { matrix_use(0); text_style(1); text_move(24, 220); set_shade(0xffffff); text_draw(item_names[r->result]); }
    if (state >= REEL_STOPPED && state <= REEL_DONE && item_models[r->result] >= 0) {
        matrix_push();
        matrix_move(r->x, r->y, r->z);
        if (state == REEL_DONE) matrix_turn_y(r->turn);
        matrix_turn_x(-1136); matrix_turn_z(-2240);
        model_draw(models, item_models[r->result], 0);
        matrix_pop();
    }
    if (state == REEL_DONE || (state == REEL_STOPPED && r->steps & 1) || (state == REEL_FALLS && r->speed >= 15)) return;
    matrix_move((r->offset * 1200 + 115200) / 160, (r->offset * 1200 + 67200) / 160, -1200);
    matrix_turn_z(512); matrix_turn_y(512); matrix_turn_z(r->angle);
    for (int i = 0; i < 8; i++) {
        s32 model = item_models[r->showing[i]];
        if (model < 0 || ((state == REEL_FALLS || state == REEL_STOPPED) && i == r->stopped)) continue;
        matrix_push();
        matrix_turn_z(i * 512); matrix_move(400, 0, 0);
        matrix_turn_z(-r->angle); matrix_turn_z(-i * 512); matrix_turn_y(-512); matrix_turn_z(-512); matrix_turn_x(-1136); matrix_turn_z(-2240);
        model_draw(models, model, 0);
        matrix_pop();
    }
}

/* The first other player */
s32 rival_find(const Car *car) {
    if (car->player == -1) return -1;
    for (s32 i = 0; i < car_count; i++) {
        s32 p = cars[i].player;
        if (p == -1 || p == 2) return -1;
        if (p != car->player) return i;
    }
    return -1;
}
