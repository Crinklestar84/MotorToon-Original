/* A race from start to end: the camera comes down, 3-2-1-go, racing, the finish */
#include "game.h"
#include "callback.h"
#define SIN(a) sine[(a) & 4095]
#define COS(a) sine[((a) + 1024) & 4095]
enum { ARRIVE, SETTLE, COUNTDOWN, RACING, FINISHED };
enum { SIGN_NUMBER, SIGN_WORD };
enum { WORD_FINISH, WORD_WINNER, WORD_YOU_WON, WORD_YOU_LOST, WORD_TIME_UP, WORD_RETIRE };
#define LONGEST (PER_SECOND * 3600000)                   /* an hour */
#define SIGN_COUNT_TIME TIME(15)
#define COUNT_STILL (TIME(8) - 1)            /* the number stands still for a quarter of a second, then turns away */
#define SIGN_END_TIME (TIME(240) & 255)      /* 224 in Grand Prix R: the time is kept in a byte */

/* ---- the camera at the start and at the finish: between two places near the car ---- */
static void sweep_set(int end, s32 distance, s32 height, s32 angle, s32 look) {
    sweep.distance[end] = (s16)distance; sweep.height[end] = (s16)height; sweep.angle[end] = (s16)angle; sweep.look_height[end] = (s16)look;
}
/* Where the camera is now becomes one of the two places */
void sweep_from_camera(s32 end) {
    const Car *car = &cars[camera_car]; s32 dx = camera.x - car->draw_x, dz = camera.z - car->draw_z, dy = camera.y - car->draw_y;
    s32 distance = square_root_whole(dx * dx + dz * dz), angle = 0, look = 0;
    if (end == 0) { angle = (ANGLE(dz, dx) - car->drift + 1024) & 4095; if (angle > 2048) angle -= 4096; }
    s32 slope = tangent[camera.nose & 2047] * dy >> 12;
    if (slope) look = (slope - distance) * dy / slope;
    sweep_set(end, distance, dy, angle, look);
}
static s32 between(const s16 v[2], s32 part) { return v[0] + ((v[1] - v[0]) * part >> 12); }
void sweep_look(Position *out, const Sweep *s, const Car *car, s32 part) {
    s32 a = between(s->angle, part) + car->drift - 1024, distance = between(s->distance, part); Position from, to;
    from.x = car->draw_x + (COS(a) * distance >> 12); from.z = car->draw_z + (SIN(a) * distance >> 12); from.y = car->draw_y + between(s->height, part);
    to.x = car->draw_x; to.z = car->draw_z; to.y = car->draw_y + between(s->look_height, part);
    look_at(out, &from, &to);
}
void sweep_camera(s32 step, s32 steps) { sweep_look(&camera, &sweep, &cars[camera_car], step > steps ? 4096 : (SIN((step << 11) / steps - 1024) + 4096) >> 1); }

/* ---- big letters in 3D ---- */
void big_letter_draw(s32 letter) { s32 part = big_letter_parts[letter & 255]; if (part >= 0) model_draw(big_letters, part, 0); }
void big_word_draw(s32 x, s32 y, s32 z, s32 word) {
    for (const BigLetter *l = big_words[word]; l->letter; l++) { matrix_push(); matrix_move(l->x + x, l->y + y, z); big_letter_draw(l->letter); matrix_pop(); }
}
static void turned_letter(s32 x, s32 z, s32 turn, s32 letter) { matrix_push(); matrix_move(x, 0, z); matrix_turn_y(turn); big_letter_draw(letter); matrix_pop(); }
/* 3, 2, 1 and GO: they stand still, then turn away */
void count_draw(s32 number) {
    s32 turn = race_state.sign_step < COUNT_STILL ? 0 : (race_state.sign_step * 1024 - COUNT_STILL * 1024) / (COUNT_STILL + 1);
    if (turn > 1024) turn = 1024;
    if (number) turned_letter(0, -640 - turn / 4, turn, number + '0');
    else { turned_letter(-180, -640 - turn / 2, turn, 'G'); turned_letter(180, -640 - turn / 2, turn, 'O'); }
}
void signs_draw(s32 track) {
    (void)track;
    if (race_state.text_time) { race_state.text_time--; text_style(18); set_shade(0xffffff); text_centred(160, 120, race_state.text); }
    if (is_demo() || !race_state.sign_time) return;
    race_state.sign_time--;
    if (race_state.sign == SIGN_NUMBER) { race_state.sign_step++; count_draw(race_state.number); }
    else if (race_state.sign == SIGN_WORD) {
        big_word_draw(0, race_state.sign_step * 300 / TIME(15), race_state.sign_step * -2000 / TIME(15), race_state.number);
        if (race_state.sign_step < TIME(15)) race_state.sign_step++;
    }
}
static void sign_show(int kind, int number, int time) { race_state.sign = (u8)kind; race_state.number = (u8)number; race_state.sign_time = (u8)time; race_state.sign_step = 0; }

/* ---- the stages ---- */
void race_state_start(s32 track) {
    (void)track;
    race_state.stage = ARRIVE; race_state.text_time = 0; race_state.sign_time = 0;
    sweep.distance[0] = 6200; sweep.height[0] = 9300; sweep.angle[0] = -2048; sweep.look_height[0] = 770;
    if (race_mode < 0 || race_mode > 4) return;
    sounds_stop();
    if (race_mode == 3) race_state.stage = RACING;
}
/* The car that has won, or -1 */
s32 race_winner(void) {
    if (race_mode == 4 && match_by_laps) {
        s32 a = match_points[cars[0].player], b = match_points[cars[1].player];
        if (a == points_to_win + 3) return 0;
        if (b == points_to_win + 3) return 1;
        return a >= points_to_win && a >= b + 2 ? 0 : b >= points_to_win && b >= a + 2 ? 1 : -1;
    }
    if (laps_to_run == 100) return -1;
    if (car_count >= 2 && cars[car_ranks[car_count - 1]].player == 0) {      /* the player is last and all others are in */
        const Car *before = &cars[car_ranks[car_count - 2]];
        if (before->player == -1 && before->lap > laps_to_run) return car_ranks[0];
    }
    for (int i = 0; i < car_count; i++) {
        const Car *car = &cars[car_ranks[i]];
        if (car->player != -1 && car->player != 2) return car->lap > laps_to_run ? car_ranks[i] : -1;
    }
    return -1;
}
static void finish(void) { if (!is_demo()) music_fade(27, 0); race_state.stage = FINISHED; race_state.time = 0; }
static void finish_camera(void) { sweep_from_camera(0); sweep_set(1, 460, 50, 2389, 260); }
static void race_music_step(s32 track) {
    if (is_demo()) return;
    if (!is_music_playing()) music_play(is_replay() ? replay_music[cars[camera_car].engine_type] : track_music[track]);
    else if (cars[camera_car].star_time == TIME(300) - 1) music_fade(30, 1);
}
static void racing_step(s32 track) {
    race_music_step(track);
    if (race_mode < 0 || race_mode > 4 || race_mode == 3) return;
    if (!(race_mode == 4 && match_by_laps) && race_time > LONGEST) { finish(); sign_show(SIGN_WORD, WORD_TIME_UP, SIGN_END_TIME); finish_camera(); return; }
    s32 winner = race_winner(); int word;
    if (winner < 0) return;
    finish();
    if (race_mode == 0 || race_mode == 1) order_update(laps_to_run - 1, 1);
    for (int i = 0; i < car_count; i++) if (cars[i].player != -1) car_start_guides(&cars[i]);
    if (race_mode == 4) word = cars[winner].player == 0 ? WORD_YOU_WON : WORD_YOU_LOST;
    else word = race_splits[0][laps_to_run - 1][1] > 0 ? WORD_FINISH : WORD_RETIRE;
    sign_show(SIGN_WORD, word, SIGN_END_TIME); finish_camera();
}
static void countdown_step(void) {
    static const s32 sounds[4] = { 74, 79, 80, 81 };
    race_state.time++;
#ifndef GP_R
    if (race_state.time <= 135) sweep_camera(race_state.time, 135);
#endif
    if (race_state.time % TIME(45) || race_state.time < TIME(45) || race_state.time > TIME(180)) return;
    int number = 4 - race_state.time / TIME(45);
    if (number == 0) for (int i = 0; i < car_count; i++) { cars[i].finished = 0; cars[i].by_computer = 0; }
    sign_show(SIGN_NUMBER, number, SIGN_COUNT_TIME);
    if (number == 0) race_state.stage = RACING;
    play_sound(sounds[number]);
}
void race_state_step(s32 track) {
    switch (race_state.stage) {
#ifdef GP_R                                 /* the camera is behind the car at once */
    case ARRIVE: race_state.stage = SETTLE; break;
    case SETTLE: race_state.stage = COUNTDOWN; race_state.time = 0; break;
#else
    case ARRIVE: sweep_from_camera(1); race_state.stage = SETTLE; break;
    case SETTLE: race_state.stage = COUNTDOWN; race_state.time = 0; sweep_camera(0, 100); break;
#endif
    case COUNTDOWN: countdown_step(); break;
    case RACING: racing_step(track); break;
    case FINISHED: sweep_camera(race_state.time, TIME(30)); race_state.time++; break;
    }
}

/* ---- what each track adds ---- */
void track_things_start(void) { if (track_start) call_hook(track_start); }
void track_things_step(void) { if (!storm_time && track_step) call_hook(track_step); }
void track_things_draw(void) { if (track_draw) call_hook(track_draw); }
s32 track_echo_at(s32 distance) { return track_echo ? call_back_value(track_echo, distance) : 0; }       /* in a tunnel or not */
void echo_start(void) { echo_now = 0; echo_set(0); }
void echo_step(void) { s32 echo = track_echo_at(cars[camera_car].distance); if (echo != echo_now) { echo_set(echo); echo_now = echo; } }

/* ---- flat pictures that always face the camera ---- */
void billboards_clear(void) {
    pool_used = pool_free = 0;
    for (int i = 0; i < 128; i++) { Node *n = &pool[i].node; n->prev = 0; n->next = pool_free; if (pool_free) pool_free->prev = n; pool_free = n; }
}
void billboards_step(void) {
    for (Node *n = pool_used, *next; n; n = next) { const Billboard *b = (const Billboard *)n; next = n->next; if (b->step) call_back((PartOther)(size_t)b->step, (s32)(size_t)n); }
}
static u32 *picture_packet(const Look *look) {
    u32 *p = packet_alloc(10); int clear = look->page >> 31;
    p[0] = 0x09000000; p[1] = clear ? 0x2f000000 : 0x2d000000; p[3] = look->palette; p[5] = look->page & 0x7fffffff; p[7] = look->uv_2; p[9] = look->uv_3;
    return p;
}
static u32 xy(s32 x, s32 y) { return (u32)y << 16 | (x & 0xffff); }
void billboards_draw(const Billboard *b, s32 x, s32 z, s32 y) {
    for (; b; b = b->next) {
        s32 dx = b->x - x, dz = b->z - z, dy = b->y - y; const BillboardImage *image = (const BillboardImage *)(size_t)b->image; u32 *p;
        if (dx != (s16)dx || dz != (s16)dz || dy != (s16)dy) continue;
        Vertex v = { (s16)dx, (s16)dz, (s16)dy, 0 };
        if (image->kind == 0) {                             /* a square one */
            s32 h = project_sized(&v, b->size) >> 3, depth = projected_depth(2) >> 2 << 2; u32 at = projected_xy(2);
            if (project_flags() >> 31 || depth >= 0x8000 || h >= 256) continue;
            s32 w = image->width * h >> 12, left = (s16)at - (w >> 1), top = ((s32)at >> 16) - (h >> 1);
            p = picture_packet(&image->look[image->small >= h]);
            p[2] = xy(left, top); p[4] = xy(left, top + h); p[6] = xy(left + w, top); p[8] = xy(left + w, top + h);
            packet_put(depth, p);
        } else if (image->kind == 1) {                      /* a line with some width */
            Vertex end = { (s16)(b->size + dx), v.y, v.z, 0 };
            project_triangle(&end, &v, &v);
            s32 depth = projected_depth(2) >> 2 << 2; u32 e = projected_xy(0), s = projected_xy(1);
            if (project_flags() >> 31 || depth >= 0x7fff) continue;
            s32 ex = (s16)e, ey = (s32)e >> 16, sx = (s16)s, sy = (s32)s >> 16, across_x = (s32)(image->width * (u32)(ey - sy)) >> 12, across_y = (s32)(image->width * (u32)(sx - ex)) >> 12;
            p = picture_packet(&image->look[image->small >= (ey > sy ? ey - sy : sy - ey) >> 1]);
            p[2] = xy(ex + across_x, ey + across_y); p[4] = xy(ex - across_x, ey - across_y); p[6] = xy(sx + across_x, sy + across_y); p[8] = xy(sx - across_x, sy - across_y);
            packet_put(depth, p);
        }
    }
}
void billboards_show(void) {
    if (!pool_used) return;
    s32 x = camera.x, z = camera.z, y = camera.y;
    matrix_push(); matrix_move(x, z, y); billboards_draw((const Billboard *)pool_used, x, z, y); matrix_pop();
}
