/* The race: where the cars are, best times, gaps, and the points of a two player match */
#include "game.h"
#define STEP 1000
#define STEPS_A_SECOND PER_SECOND
#define NO_TIME (PER_SECOND * 6000000 - 1)
#define TO_CAR 0x28f5c
enum { MODE_RIVALS_0, MODE_RIVALS_1, MODE_RECORD, MODE_SINGLE_LAPS, MODE_TWO_PLAYERS };
enum { MUSIC_NORMAL, MUSIC_LAST_LAP, MUSIC_FINISH };
enum { SOUND_LINE = 4, SOUND_LAST_LAP = 0x4c, SOUND_RECORD = 0x4e };

/* The point at a distance along the track, `side` off its middle line, and the direction across the track. Returns the track part. */
s32 path_point(const TrackPath *path, s32 side, s32 at, s32 *x, s32 *z, s32 *angle) {
    s32 length = path->part[path->count - 1].end, low = 0, high = path->count;
    while (at >= length) at -= length;
    while (at < 0) at += length;
    while (high - low != 1) {
        s32 mid = (low + high) / 2;
        if (at < path->part[mid - 1].end) high = mid; else low = mid;
    }
    const TrackPart *p = &path->part[low], *q = &path->part[(low + 1) % path->count];
    s32 from = low ? path->part[low - 1].end : 0, to = p->end;
    s32 a[4] = { p->x, p->z, p->along_x, p->along_z }, b[4] = { q->x, q->z, q->along_x, q->along_z }, m[4];
    if (at == from) for (int i = 0; i < 4; i++) m[i] = a[i];
    else for (;;) {
        s32 mid = (from + to) / 2;
        for (int i = 0; i < 4; i++) m[i] = (a[i] + b[i]) / 2;
        if (at == mid) break;
        if (at < mid) { to = mid; for (int i = 0; i < 4; i++) b[i] = m[i]; } else { from = mid; for (int i = 0; i < 4; i++) a[i] = m[i]; }
    }
    *x = fixed_mul(m[2], side) + m[0]; *z = fixed_mul(m[3], side) + m[1];
    *angle = ANGLE(m[3], m[2]);
    return low;
}

/* Height and slope of the road under a car. Returns 1 when part of it is off the road. */
s32 ground_slope(s32 *height, s32 *nose, s32 *bank, s32 x, s32 z, s32 heading) {
    s32 s = fixed_mul(sine[heading & 4095], 100), c = fixed_mul(sine[(heading + 1024) & 4095], 100);
    s32 front_left = road_height(x - s - c, z + c - s); if (front_left == NO_GROUND) return 1;
    s32 front_right = road_height(x - s + c, z + c + s); if (front_right == NO_GROUND) return 1;
    s32 rear_left = road_height(x + s - c, z - c - s); if (rear_left == NO_GROUND) return 1;
    s32 rear_right = road_height(x + s + c, z - c + s); if (rear_right == NO_GROUND) return 1;
    s32 front = fixed_mul((front_left + front_right) / 2, TO_CAR), rear = fixed_mul((rear_left + rear_right) / 2, TO_CAR);
    s32 right = fixed_mul((front_right + rear_right) / 2, TO_CAR), left = fixed_mul((front_left + rear_left) / 2, TO_CAR);
    *height = (front_left + front_right + rear_left + rear_right) / 4;
    *nose = ANGLE(front - rear, 0x2000); *bank = ANGLE(left - right, 0x2000);
    return 0;
}

s32 start_height(void) {
    s32 x, z, angle, kind;
    path_point(track_path, 0, 0, &x, &z, &angle);
    s32 y = ground_query(x, z, 100000, &kind);
    return (kind & 15) == GROUND_BRIDGE || (kind & 15) == GROUND_WALL ? ground_query(x, z, y - 100, &kind) : y;
}

/* After a track is loaded: works out height, slope and distance of all guide points */
void guides_prepare(void) {
    for (s32 i = 0; i < guides->count; i++) {
        GuideList *list = guides->path[i] = (GuideList *)((u8 *)guides + (u32)guides->path[i]);
        s32 part = 0, bad = 0;
        for (s32 k = 0; k < list->count; k++) {
            Guide *g = &list->point[k];
            g->bend = fixed_mul(g->bend, TO_CAR);
            part = path_find(track_path, part, g->x, g->z, &g->across, &g->distance);
            if (part == -1) bad++;
        }
        if (bad) return;
        for (s32 k = 0; k < list->count; k++) {
            Guide *g = &list->point[k];
            s32 y, nose, bank;
            if (ground_slope(&y, &nose, &bank, g->x, g->z, g->heading) == 0) { g->y = y; g->nose = nose; g->bank = bank; }
        }
    }
}

s32 guides_split(void) { return guides->count >= 2; }
s32 guide_other_path(s32 path) { return path + 2 >= guides->count ? path : path + 2; }

/* Finds the next guide point for where the car is */
void guide_find(Car *car) {
    const GuideList *list = guides->path[car->path];
    s32 at = car->distance, length = track_path->part[track_path->count - 1].end, n = 0;
    while (at < 0) at += length;
    while (at >= length) at -= length;
    while (n < list->count && at >= list->point[n].distance) n++;
    car->next_guide = (s16)n;
    if (n == 0) car->can_brake = 0;
    else {
        n += list->count - 1;
        while (n >= list->count) n -= list->count;
        car->can_brake = (s8)list->point[n].pedal;
    }
    guide_choose(car);
}

void times_clear(void) {
    for (int car = 0; car < 8; car++) for (int lap = 0; lap < 5; lap++) race_splits[car][lap][0] = race_splits[car][lap][1] = -PER_SECOND;
    for (int lap = 0; lap < 5; lap++) for (int k = 0; k < 16; k++) race_order[lap][k >> 3][k & 7] = -1;
    for (int car = 0; car < 2; car++) {
        for (int lap = 0; lap < 20; lap++) long_race_splits[car][lap][0] = long_race_splits[car][lap][1] = -PER_SECOND;
        for (int lap = 0; lap < 5; lap++) lap_times[car][lap] = -PER_SECOND;
        match_points[car] = 0;
    }
    race_time = 0; match_lap = -1; lead_laps = lead_distance = 0; race_music = MUSIC_NORMAL;
}

/* A lap of a race: is it the best lap ever? */
s32 lap_is_best(s32 car, s32 lap) {
    s32 end = race_splits[car][lap][1], start = 0;
    if (end == NO_TIME) return 0;
    if (lap) {
        if (race_splits[car][lap - 1][1] == NO_TIME) return 0;
        start = race_splits[car][lap - 1][1] / STEPS_A_SECOND;
    }
    s32 t = end / STEPS_A_SECOND - start;
    if (t < best_lap_today) best_lap_today = t;
    if (t >= best_lap) return 0;
    best_lap = t; return 1;
}

/* The same when laps are driven one by one */
s32 single_lap_is_best(s32 car, s32 lap) {
    s32 t = lap_times[car][lap < 4 ? lap : 4];
    if (t == NO_TIME) return 0;
    t /= STEPS_A_SECOND;
    if (t < best_lap_today || best_lap_today < 0) best_lap_today = t;
    if (t >= best_lap) return 0;
    best_lap = t; return 1;
}

s32 race_is_best(s32 car) {
    s32 best = best_splits[laps_to_run - 1][1];
    if (best >= 0 && race_splits[car][laps_to_run - 1][1] / STEPS_A_SECOND >= best) return 0;
    for (s32 lap = 0; lap < laps_to_run; lap++) for (int k = 0; k < 2; k++) best_splits[lap][k] = race_splits[car][lap][k] / STEPS_A_SECOND;
    return 1;
}

static int moving(s32 speed) { return speed > 5690 || speed < -5690; }

/* Finds where on the track the cars are now, and counts their laps */
void cars_locate(s32 keep_laps) {
    for (s32 i = 0; i < car_count; i++) {
        Car *car = &cars[i];
        s32 across, distance, part = path_find(track_path, car->track_part, car->draw_x, car->draw_z, &across, &distance);
        if (part != -1) { car->track_part = part; car->across = across; car->distance = distance; }
        if (lap_update(car, keep_laps) == 1) {              /* goes the wrong way */
            if (car->trick == 1) car->astray = 2;
            else car->astray = car->astray != 2 && car->astray != 3 && car->landing_force == 0 && (moving(car->speed) || moving(car->slide_speed));
        } else car->astray = part == -1 ? 3 : 0;
    }
    if (!mode_below_3()) { race_time += STEP; if (race_time > NO_TIME) race_time = NO_TIME; }
}

/* Puts the cars in the order in which they passed this line; two that came in the same step are in the wrong order at first */
void order_sort(s32 lap, s32 split) {
    s8 *who = race_order[lap][split];
    for (s32 i = 1; i < car_count; i++) {
        s32 t = order_times[i], k = i; s8 car = who[i];
        for (; k > 0 && t < order_times[k - 1]; k--) { order_times[k] = order_times[k - 1]; who[k] = who[k - 1]; }
        order_times[k] = t; who[k] = car;
    }
}
void order_update(s32 lap, s32 split) {
    for (s32 i = 0; i < car_count; i++) {
        s32 car = race_order[lap][split][i] = car_ranks[i], t = race_splits[car][lap][split];
        order_times[i] = t >= 0 ? t : NO_TIME;
    }
    order_sort(lap, split);
}

void gap_to_record(s32 car, s32 lap, s32 split) {
    s32 t = race_splits[car][lap][split];
    if (cars[car].player == 0 && t != NO_TIME) message_gap(t / STEPS_A_SECOND - best_splits[lap][split]);
}
void gap_to_leader(s32 car, s32 lap, s32 split) {
    s32 t = race_splits[car][lap][split];
    if (cars[car].player != 0) return;
    if (car == race_order[lap][split][0]) message_leader();
    else if (t != NO_TIME) message_gap(t / STEPS_A_SECOND - order_times[0] / STEPS_A_SECOND);
}
void gap_to_rival(s32 car, s32 lap, s32 split) {
    s32 t = long_race_splits[car][lap][split], rival = long_race_splits[1 - car][lap][split];
    if (t == NO_TIME) return;
    if (rival < 0 || t / STEPS_A_SECOND < rival / STEPS_A_SECOND) message_leader();
    else message_gap(t / STEPS_A_SECOND - rival / STEPS_A_SECOND);
}

static void music_at_least(s32 n) { if (race_music < n) race_music = n; }

/* The player passed the line or the half-way line */
static void race_line_passed(void) {
    s32 car = latest_car[0], lap = latest_lap[0], split = latest_split[0], sound = SOUND_LINE;
    if (race_mode == MODE_RECORD) gap_to_record(car, lap, split);
    else { order_update(lap, split); gap_to_leader(car, lap, split); }
    if (split == 0) {
        play_sound(SOUND_LINE);
        if (lap + 1 == laps_to_run) music_at_least(MUSIC_FINISH);
        return;
    }
    if (race_mode != MODE_RIVALS_0 && !is_replay()) {
        if (lap_is_best(car, lap)) sound = SOUND_RECORD;
        if (lap + 1 == laps_to_run) race_is_best(car);
    }
    if (lap + 2 == laps_to_run) {
        if (sound != SOUND_RECORD || race_mode != MODE_RECORD) sound = SOUND_LAST_LAP;
        music_at_least(MUSIC_LAST_LAP);
    }
    play_sound(sound);
}

/* Two players: first over the line after all laps wins */
static void rivals_line_passed(void) {
    if (latest_car[0] != -1) {
        gap_to_rival(latest_car[0], latest_lap[0], latest_split[0]);
        play_sound(SOUND_LINE);
        if (latest_split[0] && latest_lap[0] + 2 == laps_to_run) play_sound(SOUND_LAST_LAP);
    }
    for (int i = 0; i < 2; i++) {
        if (latest_car[i] == -1) continue;
        if (latest_split[i] == 0) { if (latest_lap[i] + 1 == laps_to_run) music_at_least(MUSIC_FINISH); }
        else if (latest_lap[i] + 2 == laps_to_run) music_at_least(MUSIC_LAST_LAP);
    }
}

/* Two players: each lap gives a point to who is first. It is won like a game of tennis, but ends 3 points after `points_to_win` */
static void match_line_passed(void) {
    s32 a = latest_car[0], b = latest_car[1], winner = -1, last = points_to_win + 3;
    if (a != -1 && b != -1 && latest_lap[1] == latest_lap[0]) {
        cars_lead(&cars[a], &cars[b], &lead_laps, &lead_distance);
        if (lead_laps) winner = lead_laps < 0; else if (lead_distance) winner = lead_distance < 0; else winner = cars[0].player;
        match_lap = latest_lap[0];
    } else if (a != -1) { if (match_lap < latest_lap[0]) { winner = 0; match_lap = latest_lap[0]; } }
    else if (b != -1 && match_lap < latest_lap[1]) { winner = 1; match_lap = latest_lap[1]; }
    if (winner == -1) return;
    s32 mine = ++match_points[winner], other = match_points[1 - winner];
    if (mine > other) {
        if (mine != last && (mine < points_to_win || mine < other + 2)) {
            if (mine >= points_to_win) { if (winner == 0) message_advantage(); else message_behind(); race_music = MUSIC_FINISH; }
            else if (mine + 1 == points_to_win) { if (winner == 0) message_your_match(); else message_rival_match(); race_music = MUSIC_FINISH; }
            else if (winner == 0) message_your_point(); else message_rival_point();
        }
    } else if (mine == other) {
        if (mine + 1 == last) { play_sound(SOUND_LAST_LAP); message_sudden_death(); race_music = MUSIC_FINISH; }
        else if (mine >= points_to_win - 1) { message_deuce(); race_music = MUSIC_LAST_LAP; }
    }
    play_sound(SOUND_LINE);
}

void race_step(void) {
    latest_car[0] = latest_car[1] = -1;
    cars_locate(race_mode == MODE_SINGLE_LAPS || (race_mode == MODE_TWO_PLAYERS && match_by_laps == 1));
    if (!mode_from_4()) ranks_update();
    if (race_mode == MODE_TWO_PLAYERS) { if (match_by_laps == 0) rivals_line_passed(); else match_line_passed(); }
    else if (latest_car[0] == -1) return;
    else if (race_mode == MODE_SINGLE_LAPS) play_sound(!is_replay() && single_lap_is_best(latest_car[0], latest_lap[0]) ? SOUND_RECORD : SOUND_LINE);
    else if (race_mode >= 0 && race_mode < MODE_SINGLE_LAPS) race_line_passed();
}

/* Laps driven; while going backwards over the line the count is negative */
static s32 laps_of(const Car *car) { return car->lap < 0 ? -1 - car->lap : car->lap; }

/* How far car a is ahead of car b */
void cars_lead(const Car *a, const Car *b, s32 *laps, s32 *distance) {
    s32 length = track_path->part[track_path->count - 1].end;
    *laps = laps_of(a) - laps_of(b); *distance = a->distance - b->distance;
    if (*laps > 0 && *distance < 0) { --*laps; *distance += length; }
    else if (*laps < 0 && *distance > 0) { ++*laps; *distance -= length; }
}
/* 1: car a is ahead, -1: car b is */
s32 cars_compare(s32 a, s32 b) {
    s32 la = laps_of(&cars[a]), lb = laps_of(&cars[b]), da = cars[a].distance, db = cars[b].distance;
    if (la != lb) return la > lb ? 1 : -1;
    return da > db ? 1 : da < db ? -1 : 0;
}
void ranks_update(void) {
    for (int i = 0; i < 8; i++) car_ranks[i] = -1;
    for (s32 i = 0; i < car_count; i++) car_ranks[cars[i].rank - 1] = (s8)i;
    for (s32 i = 1; i < car_count; i++) {
        s8 car = car_ranks[i]; s32 k = i;
        for (; k > 0 && cars_compare(car_ranks[k - 1], car) < 0; k--) car_ranks[k] = car_ranks[k - 1];
        car_ranks[k] = car;
    }
    for (s32 i = 0; i < car_count; i++) cars[car_ranks[i]].rank = (u8)(i + 1);
}
