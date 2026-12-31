/* Puts the cars where a race starts and sets how good the rivals are. */
#include "game.h"

/* `across` is measured from the middle of the road, `distance` from the starting line. Returns 1 when there is no road there */
s32 car_put(Car *car, s32 across, s32 distance, s32 y) {
    const TrackPath *path = track_path; const CarType *t = &car_types[car->type];
    s32 length = path->part[path->count - 1].end, kind, part;
    while (distance < 0) distance += length;
    while (distance >= length) distance -= length;
    car->across = across; car->distance = distance;
    car->track_part = path_point(path, across, distance, &car->draw_x, &car->draw_z, &car->drift);
    part = path_find(path, car->track_part, car->draw_x, car->draw_z, &across, &distance);
    if (part == -1) return 1;
    car->track_part = part; car->across = across; car->distance = distance;
    car->draw_nose = car->draw_bank = 0;
    car->draw_y = ground_query(car->draw_x, car->draw_z, y, &kind);
    if (car->draw_y == NO_GROUND) return 1;
    if ((kind & 15) == GROUND_BRIDGE || (kind & 15) == GROUND_WALL) {     /* the ground under it */
        car->draw_y = ground_query(car->draw_x, car->draw_z, car->draw_y - 100, &kind);
        if (car->draw_y == NO_GROUND) return 1;
    }
    car->draw_y += fixed_mul(t->ride_height, 100);
    car->shadow_x = car->draw_x; car->shadow_z = car->draw_z; car->ground_y = car->draw_y;
    car->shadow_nose = car->draw_nose; car->shadow_bank = car->draw_bank; car->shadow_heading = car->drift;
    car->x = fixed_mul(car->draw_x, 0x28f5c); car->z = fixed_mul(car->draw_z, 0x28f5c); car->y = fixed_mul(car->draw_y, 0x28f5c);       /* 40.96 */
    for (int i = 0; i < 4; i++) { car->wheel[i].kind = 0; car->wheel[i].state = 0; car->wheel[i].height = car->draw_y; }
    car->nose = car->draw_nose; car->bank = car->draw_bank; car->heading = car->drift;
    rotation_axes(&car->forward_x, &car->right_x, &car->up_x, car->nose, car->bank, car->heading);
    wheels_by_drift(car);
    return 0;
}
void item_sets_reset(void) { memory_copy((void *)item_sets, first_item_sets, 180); }
void cars_tune(void) { physics_setup(); for (s32 i = 0; i < CAR_TYPES; i++) car_tune(i);
#ifndef GP_R
    item_sets_reset();
#endif
}

static s32 near_of(s32 v) { return v * 100 - 10100; }
static s32 percent(s32 v) { return (v << 12) / 100; }
static s32 percent_more(s32 v) { return ((v << 12) - ONE) / 100; }
void car_start(Car *car, s32 across, s32 distance, s32 engine_type, s32 type, s32 chased, s32 may_split, s32 missile_view) {
    const LevelSettings *all = &level_settings; const CarType *t = &car_types[(s8)engine_type]; s32 force;
    car->engine_type = (s8)engine_type; car->type = (s8)type; car->missile_view = (u8)missile_view;
    car->by_computer = 0; car->stuck_time = 0; car->stuck_how = 0; car->chased = (s8)chased;
    car->colours = car_loaded[type] != 0;                             /* the second of two equal cars has other colours */
    car_loaded[type]++; car_count++;
    car_reset(car); car->star_time = 0;
    car_put(car, across, distance, 100000);
    car->camera_view = 1; car->astray = 0;
    car->distance_before = car->rescue_distance = car->distance;
    car->lap = distance > 0;
    car->path = may_split == 1 ? (s8)guides_split() : 0; car->rescue_path = (s8)guide_other_path(car->path);
    if (car->player == -1) { car->power = percent(all->power[race_level]); car->cornering = percent(all->cornering[race_level]); }
    else car->power = car->cornering = ONE;
    car->item_wait = car->item_count = all->item_wait[race_level];
    force = fixed_div(t->brake_force, t->wheel_size);
    if (force > t->top_force) force = t->top_force;
    car->brake_force = fixed_div(force, t->mass);
    car->corner_speed_now = car->corner_speed = t->top_speed;
    guide_find(car);
    catch_up_near = near_of(all->near[race_level]); catch_up_far = all->far[race_level] * 1000; catch_up_most = percent_more(all->most[race_level]);
    for (int i = 0; i < 2; i++) { handicap_near[i] = near_of(all->linked[i][0]); handicap_far[i] = all->linked[i][1] * 1000; handicap_most[i] = percent_more(all->linked[i][2]); }
    rival_near_distance = all->rival_near * 1000; item_far_enough = all->item_far * 1000;
    car->lap_time = 0; car->past_half = 0; car->on_coin = car->on_dash = car->on_jump = 0; car->coins = 0;
    car->item = -1; car->item_time = car->item_soon = 0; car->boosting = 0; car->boost = ONE;
    car->finished = 0; car->behind = 0; car->still_time = 0;
}
