/* After a race: the records it broke, the page of times, the places and points, and the platform at the end of the championship. */
#include <stdio.h>
#include "game.h"
#include "callback.h"
#define TOTAL_NOW (race_splits[0][laps_to_run - 1][1])             /* the player's time for the whole race, 30 to a second; below 0: did not finish */

/* ---- records ---- */
/* Puts a time into a list of five, if it is good enough. scale: what the times in the list are counted in. Returns its place, or -1 */
static s32 record_insert(Record *list, s32 t, s32 scale, const char *name, s32 vehicle, s32 level) {
    for (s32 n = 0; n < 5; n++) if (t < list[n].time * scale) {
        for (s32 i = 4; i > n; i--) memory_copy(&list[i], &list[i - 1], sizeof(Record));
        list[n].time = t / scale; memory_copy(list[n].name, name, 4); list[n].vehicle = (u8)vehicle; list[n].level = (u8)level;
        return n;
    }
    return -1;
}
/* again: the player will drive once more, so only a new record is worth a word. what_new: 1 record, 2 fastest lap, 3 both */
void race_results(s32 track, s32 vehicle, s32 kind, s32 *what_new, s32 again) {
    char name[16]; s32 what = 0, place = -1; TrackRecords *r;
    if (kind == KIND_FREE) {
        *what_new = 0;
        if (best_lap_today < 0 || best_lap_today >= free_run_records[track][4].time) return;
        stars_start(1); if (again) screen_darken(16);
        music_play(8); name_enter(name, 2);
        record_insert(free_run_records[track], best_lap_today, 1, name, vehicle, kind);
        *what_new = 2; return;
    }
    r = kind == KIND_TIME ? &time_records[track] : &race_records[track];
    if (TOTAL_NOW >= 0 && TOTAL_NOW < r->total[4].time * PER_SECOND) what = 1;
    if (best_lap < r->lap.time) what |= 2;
    stars_start(what);
    if (what || !again) music_play(8);
    if (what) { if (again) screen_darken(16); name_enter(name, what); }
    if (what & 1) { place = record_insert(r->total, TOTAL_NOW, PER_SECOND, name, vehicle, kind); if (place == 0) memory_copy(r->splits, best_splits, 40); }
    if (what & 2) { r->lap.time = best_lap; memory_copy(r->lap.name, name, 4); r->lap.vehicle = (u8)vehicle; r->lap.level = (u8)kind; }
    *what_new = what;
    if (!again) times_show(track, vehicle, kind, place);
}
/* Which place a player came in, from 0; -1 when not at the end */
s32 race_place(s32 player) {
    const s8 *order = race_order[laps_to_run - 1][1];
    for (s32 i = 0; i < car_count; i++) if (cars[order[i]].player == player) return race_splits[order[i]][laps_to_run - 1][1] < 0 ? -1 : i;
    return -1;
}
void race_points(u8 *points) {
    static const u8 worth[6] = { 10, 6, 4, 3, 2, 1 };
    mem_fill(points, 0, 8);
    for (s32 i = 0; i < car_count && i < 6; i++) { s32 type = cars[race_order[laps_to_run - 1][1][i]].type; if (type < 8) points[type] = worth[i]; }
}
/* The vehicles with the most points first; among equals the player's comes first */
void points_sort(u8 *order, const u8 *points, s32 mine) {
    for (s32 v = 0; v < 8; v++) {
        s32 at = 0;
        while (at < v && !(v == mine && points[v] == points[order[at]]) && points[order[at]] >= points[v]) at++;
        for (s32 i = v; i > at; i--) order[i] = order[i - 1];
        order[at] = (u8)v;
    }
}

/* ---- the page of times ---- */
void times_draw_page(TimesPage *p) {
    static const char *const places[5] = { "1st", "2nd", "3rd", "4th", "5th" };
    char t[16]; s32 y = 120, before = 0;
    matrix_push(); matrix_move(160, -100, -512); matrix_turn_x(-800); matrix_turn_z(p->turn);
#ifdef GP_R
    whole_car_draw(p->vehicle, player_colours);
#else
    model_draw(car_models[p->vehicle][0], player_colours, 0);
#endif
    matrix_pop();
    text_style(18); set_shade(menu_colours.title); text_centred(160, 40, p->kind < 0 ? "Result of Time Attack" : "Result of Single Race");
    {
        char words[64];
        text_style(1); set_shade(menu_colours.title); sprintf(words, "%s / %s", vehicle_names[p->vehicle], track_names[p->track]); text_centred(160, 60, words);
    }
    text_style(1); set_shade(menu_colours.title); text_centred(90, 80, "Total Time");
    time_text(t, TOTAL_NOW / PER_SECOND);
    set_shade(menu_colours.normal); text_style(16);
    if (p->place >= 0) { set_shade(menu_colours.second); text_move(20, 96); text_draw(places[p->place]); }
    text_move(70, 96); text_draw(t);
    text_style(1); set_shade(menu_colours.title); text_centred(90, 120, "Lap Time");
    for (s32 lap = 0; lap < 3; lap++) {
        s32 now = race_splits[0][lap][1], took = -1;
        y += 16;
        if (now >= 0) { took = now / PER_SECOND - before; before = now / PER_SECOND; }
        text_style(16); set_shade(took == best_lap ? menu_colours.second : menu_colours.normal);
        text_move(20, y); text_draw("Lap"); number_1(lap + 1); time_text(t, took); text_move(70, y); text_draw(t);
    }
    text_style(18); set_shade(colour_wave(menu_colours.wave_a, menu_colours.wave_b)); text_centred(160, 200, "EXIT");
    text_style(1); text_centred(160, 220, "\x1b\xff\0\0\x80\x1b\xff\xff\xff/\x1b\0\xff\xff\x81\x1b\xff\xff\xff=Ok");
    stars_draw();
}
s32 times_step(TimesPage *p, u32 first, u32 second) {
    u32 pressed = first | second;
    p->turn = (p->turn + 32) & 4095; stars_step();
    if (pressed & 0x60) { play_sound(SOUND_OK); return 0; }
    if (pressed & 0x90) { play_sound(SOUND_CANCEL); return 0; }
    return 1;
}
void times_show(s32 track, s32 vehicle, s32 kind, s32 place) {
    TimesPage p;
    cars_unbend();
    p.turn = 0; p.track = (s8)track; p.vehicle = (s8)vehicle; p.kind = (s8)kind; p.place = (s8)place;
    menu_loop(MENU_ONE, &p, (MenuStep)times_step, (MenuDraw)times_draw_page);
}

/* ---- the place in one race: the vehicle drops onto a stage, with a word and perhaps fireworks ---- */
static const u8 *next_file(const u8 *p) { return p + 4 + *(const s32 *)p; }
/* The file has the stage of a winner, that of the others, and pictures up to a size of 0 */
void stage_load(s32 which) {
    const u8 *p = (const u8 *)video_room, *pictures;
    file_load((void *)p, "result/data");
    if (which == 0) { result_stage.model = model_prepare((Model *)(p + 4)); result_stage.parts = 6; }
    p = next_file(p);
    if (which == 1) { result_stage.model = model_prepare((Model *)(p + 4)); result_stage.parts = 3; }
    p = pictures = next_file(p);
    for (; *(const s32 *)p; p = next_file(p)) picture_load((const u32 *)(p + 4));
    drawing_wait();
    fireworks_start(&fireworks, (s8 *)pictures, 0x4000);
}
/* The height from which it falls so that it lands with speed 0 */
void stage_drop(void) { s32 height = 0, speed = 0; while (speed < 60) height -= ++speed; result_stage.height = (s16)height; result_stage.speed = (s16)speed; }
void swing_start(s32 n, s32 angle, s32 wait) { Swing *s = &stage_swings[n]; s->angle = angle; s->speed = 0; s->wait = wait; s->pull = 22; s->most = angle; }
void swings_step(void) {
    for (int i = 0; i < 3; i++) {
        Swing *s = &stage_swings[i];
        if (s->wait > 0) { s->wait--; continue; }
        s->speed -= s->pull * sine[s->angle & 4095] >> 12;
        s->angle += s->speed * 68 >> 12;
        if (s->angle > s->most) s->angle = s->most; else if (s->angle < -s->most) s->angle = -s->most;
    }
}
enum { SHOW_PLACE, WAIT, POINTS, POINTS_COME, POINTS_STAY, TOTALS, TOTALS_COME, TOTALS_STAY };
static void list_start(const char *title) {
    result_stage.title = title; result_stage.wait = 30; result_stage.shown = 0; points_sort(stage_order, stage_points, result_stage.vehicle); result_stage.what++;
}
s32 stage_step(void *unused, u32 first, u32 second) {
    (void)unused;
    if (result_stage.wait > 0) result_stage.wait--;
    if (result_stage.cheer < 0) result_stage.cheer = 180; else if (result_stage.cheer) result_stage.cheer--;
    result_stage.turn = (result_stage.turn + 32) & 4095;
    swings_step();
    if (result_stage.with_fireworks) fireworks_step(&fireworks);
    if (result_stage.speed) { result_stage.height += result_stage.speed; result_stage.speed--; }
    if (result_stage.word_far < 1200) { result_stage.word_far += 40; result_stage.word_low += 12; }
    switch (result_stage.what) {
    case SHOW_PLACE: if (result_stage.wait == 0) return 0; break;
    case WAIT: case POINTS_STAY: if (result_stage.wait == 0) result_stage.what++; break;
    case POINTS: memory_copy(stage_points, result_stage.now, 8); list_start(points_title); break;
    case TOTALS: for (int i = 0; i < 8; i++) stage_points[i] = result_stage.now[i] + result_stage.before[i]; list_start(total_points_title); break;
    case POINTS_COME: case TOTALS_COME:                            /* one more line every half second */
        if (result_stage.wait == 0) { result_stage.wait = 30; result_stage.shown++; }
        if (result_stage.shown >= 8) { result_stage.what++; result_stage.wait = 240; }
        break;
    }
    if ((first | second) & 0xf0) switch (result_stage.what) {             /* a button skips to what comes next */
    case SHOW_PLACE: case TOTALS_STAY: return -1;
    case WAIT: case POINTS_STAY: result_stage.what++; break;
    case POINTS_COME: case TOTALS_COME: result_stage.what++; result_stage.shown = 8; result_stage.wait = 240; break;
    }
    return !((result_stage.what == SHOW_PLACE || result_stage.what == TOTALS_STAY) && result_stage.had_music && !is_music_playing());
}
/* How the parts of the stage move */
void stage_part_turn(s32 part) {
    if (part == 0) { matrix_move(0, 0, result_stage.height); matrix_turn_z(result_stage.turn); }
    else if (part == 1) matrix_turn_y(stage_swings[0].angle);
    else if (part == 2) matrix_turn_y(stage_swings[1].angle);
    else if (part == 3) matrix_turn_y(-stage_swings[2].angle);
}
void stage_draw(void *unused) {
    s32 vehicles = secret_vehicles ? 8 : 5, y = 100; (void)unused;
    if (result_stage.what == POINTS_COME || result_stage.what == POINTS_STAY || result_stage.what == TOTALS_COME || result_stage.what == TOTALS_STAY) {
        text_style(18); set_shade(menu_colours.title); text_centred(160, 74, result_stage.title);
        for (s32 i = 0; i < result_stage.shown && i < vehicles; i++, y += 16) {
            s32 v = stage_order[i];
            text_style(16); set_shade(v == result_stage.vehicle ? menu_colours.second : menu_colours.normal);
            text_move(60, y);
            if (i == 0 || stage_points[v] != stage_points[stage_order[i - 1]]) { number_1(i + 1); letter_draw('.'); }
            text_move(90, y); text_draw(vehicle_names[v]);
            text_move(230, y); number_2(stage_points[v]);
        }
    }
    matrix_push(); matrix_turn_x(-1024); matrix_move(0, 1411, -370);
    if (result_stage.with_fireworks) fireworks_draw(&fireworks);
    for (s32 i = 0; i < result_stage.parts; i++) model_draw_cut(result_stage.model, i, stage_part_turn);
    matrix_move(0, 0, result_stage.height); matrix_turn_z(result_stage.turn); matrix_scale(10240, 10240, 10240);
    model_draw(car_models[result_stage.vehicle][0], 0, 0); model_draw(shadow_models[result_stage.vehicle], 0, 0); matrix_pop();
    matrix_scale(2048, 2048, 2048); big_word_draw(0, result_stage.word_low, -result_stage.word_far, result_stage.word);
    area_clear(0);
}
static void stage_start(s32 which, s32 vehicle, s32 word) {
    cars_unbend(); stage_load(which);
    result_stage.turn = 0; result_stage.vehicle = (s8)vehicle; stage_drop();
    result_stage.with_fireworks = which == 0; result_stage.cheer = which == 0 ? -1 : 0; result_stage.word = (s8)word; result_stage.word_low = 0; result_stage.word_far = 0;
}
void stage_winner(s32 vehicle, s32 place) {
    stage_start(0, vehicle, place == 0 ? 1 : place + 6);
    swing_start(0, 341, 0); swing_start(1, 341, 10); swing_start(2, 341, 20); menu_farthest_set(0x1fff);
}
void stage_loser(s32 vehicle, s32 place) { stage_start(1, vehicle, place < 0 ? 3 : place + 6); menu_farthest_set(0x1fff); }
static void stage_choose(s32 vehicle, s32 place) { if (place >= 0 && place < 3) stage_winner(vehicle, place); else stage_loser(vehicle, place); }
void place_show(s32 vehicle, s32 place) {
    stage_choose(vehicle, place);
    result_stage.wait = -1; result_stage.what = SHOW_PLACE; result_stage.had_music = (s8)music_on;
    music_play(28); menu_loop(MENU_ONE, 0, stage_step, stage_draw); sounds_stop();
}
void standings_show(s32 vehicle, s32 place, const u8 *now, const u8 *before) {
    stage_choose(vehicle, place);
    result_stage.wait = 240; result_stage.what = WAIT; result_stage.had_music = (s8)music_on; result_stage.now = now; result_stage.before = before;
    music_play(10); menu_loop(MENU_ONE, 0, stage_step, stage_draw); sounds_stop();
}

/* ---- the end of the championship: the first three on a platform, and a camera that goes along a path ---- */
void podium_load(Podium *p) {
    const u8 *f = (const u8 *)video_room;
    file_load((void *)f, "platform/data");
    p->platform = model_prepare((Model *)(f + 4)); f = next_file(f);
    p->around = model_prepare((Model *)(f + 4)); f = next_file(f);
    for (int i = 0; i < 3; i++, f = next_file(f)) { p->paths[i] = (const Corner *)(f + 4); p->path_sizes[i] = *(const s32 *)f / 12; }
    for (; *(const s32 *)f; f = next_file(f)) picture_load((const u32 *)(f + 4));
    drawing_wait();
}
static void between_points(Position *to, const Corner *a, const Corner *b, s32 part) {
    to->x = ((b->x - a->x) * part >> 12) + a->x; to->z = ((b->y - a->y) * part >> 12) + a->y; to->y = ((b->z - a->z) * part >> 12) + a->z;
}
void podium_camera(Podium *p) {
    static const Position middle = { 0, 0, 200, 0, 0, 0 };
    Position from; s32 t = p->time * 700, part = t % 4096; u32 at = (u32)(t / 4096), count = (u32)p->path_size;
    if (p->goes_round) { at %= count; between_points(&from, &p->path[at], &p->path[at + 1 == count ? 0 : at + 1], part); }
    else if (at >= count - 1) { const Corner *last = &p->path[count - 1]; from.x = last->x; from.z = last->y; from.y = last->z; }
    else between_points(&from, &p->path[at], &p->path[at + 1], part);
    look_at(&p->eye, &from, &middle);
}
s32 podium_step(Podium *p, u32 first, u32 second) {
    podium_camera(p); p->time++;
    if (p->left > 0) p->left--;
    if (p->left == 0 || (p->had_music && !is_music_playing())) return 0;
    return (first | second) & 0xf0 ? -1 : 1;
}
static void podium_car(s32 vehicle, s32 x, s32 y, s32 z) {
    matrix_move(x, y, z); matrix_turn_z(2048); matrix_scale(8192, 8192, 8192); model_draw(car_models[vehicle][0], 0, 0); matrix_pop();
}
void podium_draw(Podium *p) {
    matrix_push(); matrix_turn_x(-p->eye.nose); matrix_turn_y(-p->eye.bank); matrix_turn_z(-p->eye.heading); matrix_move(-p->eye.x, -p->eye.z, -p->eye.y);
    for (int i = 0; i < 3; i++) model_draw_cut(p->platform, i, 0);
    matrix_push(); matrix_move(0, 0, -400); model_draw_cut(p->around, -1, 0); matrix_pop();
    matrix_push(); podium_car(p->order[0], 0, -100, 0);
    matrix_push(); podium_car(p->order[1], -1000, -100, -248);
    podium_car(p->order[2], 1000, -100, -497);
}
void podium_start(Podium *p, const u8 *points, s32 vehicle, s32 path, s32 time, s32 had_music) {
    podium_load(p);
    p->time = 0; p->left = time; p->had_music = had_music; p->goes_round = path; p->path = p->paths[path]; p->path_size = p->path_sizes[path];
    points_sort(p->order, points, vehicle); menu_lens_set(700);
}
void cup_lost(const u8 *points, s32 place, s32 vehicle) {
    Podium p; s32 path = place - 1 < 0 ? 0 : place - 1 >= 3 ? 2 : place - 1;
    podium_start(&p, points, vehicle, path, -1, music_on);
    music_play(9); menu_farthest_set(0x3fff); menu_loop(MENU_ONE, &p, (MenuStep)podium_step, (MenuDraw)podium_draw);
}
