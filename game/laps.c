/* Lap counting and times. Times are in thousandths of a "step"; every step of the race adds 1000. */
#include "game.h"
#define STEP 1000
#define TIME_MAX (PER_SECOND * 6000000 - 1)
#define MODE_LONG_RACE 4

static s32 time_limit(s32 t) { return t > TIME_MAX ? TIME_MAX : t; }

static void note_latest(const Car *car, s32 lap) {
    if (car->player != 0 && car->player != 1) return;
    latest_car[car->player] = car->number; latest_lap[car->player] = lap; latest_split[car->player] = car->past_half;
}

static void store_split(const Car *car, s32 lap, s32 time) {
    if (race_mode == MODE_LONG_RACE) long_race_splits[car->number][lap][car->past_half] = time;
    else race_splits[car->number][lap][car->past_half] = time;
    note_latest(car, lap);
}

/* Moves one racer's lap count and clock on by one step; lap is negative while driving back over the line.
   Returns 1 when moving the wrong way. keep_laps: record whole lap times instead of times since the start. */
s32 lap_update(Car *car, s32 keep_laps) {
    const TrackPath *path = track_path;
    s32 length = path->part[path->count - 1].end, half_way = path->half_way;
    s32 now = car->distance, before = car->distance_before, lap = car->lap, wrong_way = 0;
    int over = lap > laps_to_run || lap < -laps_to_run;
    s32 n = lap == 0 ? 0 : lap > 0 ? lap - 1 : -1 - lap;

    if (now >= before) {
        if (before + length / 2 < now) {                    /* jumped ahead by most of a lap: backwards over the line */
            wrong_way = 1;
            if (lap > 0) car->lap = (s8)-lap;
        } else if (lap > 0 && !car->past_half && before < half_way && now >= half_way) {
            if (!keep_laps && !over) store_split(car, n, time_limit(race_time + (half_way - before) * STEP / (now - before)));
            car->past_half = 1;
        }
        car->lap_time += STEP;
    } else if (now + length / 2 < before) {                 /* over the line */
        if (lap <= 0) { car->lap = (s8)(lap < 0 ? -lap : 1); car->lap_time += STEP; }
        else {
            s32 to_line = length - before, moved = to_line + now, part = moved ? to_line * STEP / moved : to_line < 0 ? 1 : -1;     /* 1, -1: what the PS1 makes of a division by 0 */
            car->lap_time = time_limit(car->lap_time + part);
            if (!keep_laps) { if (!over) store_split(car, n, time_limit(race_time + part)); }
            else {
                s32 *t = lap_times[car->number];
                if (n < 4) t[n] = car->lap_time;
                else { t[4] = car->lap_time; for (int i = 0; i < 4; i++) t[i] = t[i + 1]; }
                note_latest(car, n);
            }
            car->past_half = 0;
            car->lap = (s8)(lap + 1);
            if (car->lap > laps_to_run + 1) car->lap = (s8)(laps_to_run + 1);
            car->lap_time = moved ? now * STEP / moved : now < 0 ? 1 : -1;               /* the rest of this step belongs to the new lap */
        }
    } else { wrong_way = 1; car->lap_time += STEP; }

    car->lap_time = car->finished ? 0 : time_limit(car->lap_time);
    return wrong_way;
}

/* m:ss style text "mm:ss:ttt" */
void time_text(char *to, s32 t) {
    static const s32 unit[7] = { 600000, 60000, 10000, 1000, 100, 10, 1 };
    if (t < 0) { text_copy(to, no_time_text); return; }
    for (int i = 0; i < 7; i++) {
        if (i == 2 || i == 4) *to++ = ':';
        *to++ = (char)('0' + t / unit[i]); t %= unit[i];
    }
    *to = 0;
}

/* Looks for the part of the track (x, z) is on, near part `from` first. Returns its number or -1. */
s32 path_find(const TrackPath *path, s32 from, s32 x, s32 z, s32 *value, s32 *distance) {
    for (s32 tries = 0; tries < path->count; tries++) {
        from += tries & 1 ? tries : -tries;
        s32 i = from < 0 ? from + path->count : from;
        if (i >= path->count) i -= path->count;
        s32 n = i + 1 >= path->count ? i + 1 - path->count : i + 1;
        const TrackPart *p = &path->part[i], *q = &path->part[n];
        s32 xs[4] = { p->left_x, p->right_x, q->right_x, q->left_x }, zs[4] = { p->left_z, p->right_z, q->right_z, q->left_z };
        u32 corner[4]; int near = 1;
        for (int k = 0; k < 4; k++) {
            s32 dx = xs[k] - x, dz = zs[k] - z;
            if (dx != (s16)dx || dz != (s16)dz) near = 0;
            corner[k] = (u32)dz << 16 | (dx & 0xffff);
        }
        if (!near || !point_in_quad(0, corner[3], corner[2], corner[1], corner[0])) continue;
        s32 values[4] = { p->left_value, p->right_value, q->right_value, q->left_value };
        s32 range[2] = { i == 0 ? 0 : path->part[i - 1].end, p->end };
        quad_sample(x, z, value, distance, xs, zs, values, range);
        return i;
    }
    return -1;
}


/* The track's direction at a distance, and how sharply it bends there. Returns the part's number. */
s32 path_direction(const TrackPath *path, s32 unused, s32 at, s32 *angle, s32 *bend) {
    s32 length = path->part[path->count - 1].end, low = 0, high = path->count;
    (void)unused;
    while (at >= length) at -= length;
    while (at < 0) at += length;
    while (high - low != 1) {
        s32 mid = (low + high) / 2;
        if (at < path->part[mid - 1].end) high = mid; else low = mid;
    }
    const TrackPart *p = &path->part[low], *q = &path->part[(low + 1) % path->count];
    s32 from = low ? path->part[low - 1].end : 0, to = p->end;
    s32 x0 = p->along_x, z0 = p->along_z, x1 = q->along_x, z1 = q->along_z, a = ANGLE(z0, x0);
    *bend = angle_difference(ANGLE(z1, x1), a) * 100000 / (to - from);
    if (at == from) { *angle = a; return low; }
    for (;;) {
        s32 mid = (from + to) / 2, x = (x0 + x1) / 2, z = (z0 + z1) / 2;
        if (at == mid) { *angle = ANGLE(z, x); return low; }
        if (at < mid) { to = mid; x1 = x; z1 = z; } else { from = mid; x0 = x; z0 = z; }
    }
}

/* The same with + or - in front. Returns the sign. */
s32 time_text_signed(char *to, s32 t) {
    *to = t == 0 ? 9 : t > 0 ? '+' : '-';                   /* 9: a gap as wide as a sign */
    time_text(to + 1, t < 0 ? -t : t);
    return t == 0 ? 0 : t > 0 ? 1 : -1;
}
