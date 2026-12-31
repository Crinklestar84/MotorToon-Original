/* The championship, a single race, time attack and free run: their menus and what happens between the races. */
#include <stdio.h>
#include "game.h"

static void level_use(void) { race_level = difficulty; items_on = difficulty != LEVEL_PROFESSIONAL && difficulty != LEVEL_EXPERT; }
static void item_enable(Menu *m, s32 n, s32 on) { m->items[n].enabled = (s8)on; }
/* Asks for the memory card again and again while the menu is open. Returns 1 when there is a new answer: *there tells if one can be used */
static s32 card_look(Menu *m, s32 *there) {
    if (m->card_asked == 0) { if (card_ask(0)) m->card_asked = 1; }
    else if (m->card_asked == 1) {
        s32 answer = card_answer();
        if (answer >= 0) { m->card_asked = 0; *there = answer == 0 || answer == 3; return 1; }
    }
    return 0;
}
/* The second line of these menus tells the vehicle and the track */
static s32 race_menu(Menu *m, MenuStep step, s32 track, s32 vehicle) {
    char words[64]; s32 what;
    m->chosen = 2; m->card_asked = 0;
    sprintf(words, "%s / %s", vehicle_names[vehicle], track_names[track]); m->items[1].text = words;
    what = menu_run(MENU_ONE, m, step, 0);
    if (m->card_asked == 1) { card_wait(); wait_picture(); }
    return what;
}

/* ---- something new under Goodies ---- */
void goodies_message_draw(void *unused) {
    (void)unused;
    area_clear(0); text_style(1); set_shade(0xffffff);
    text_centred(160, 100, "Congratulations!"); text_centred(160, 130, "Check your goodies.");
}
s32 goodies_message_step(s32 *time, u32 first, u32 second) { if (*time == 0) return 0; --*time; return !((first | second) & 0xf0); }
static s32 open_one(u8 *what) { s32 closed = *what == 0; if (closed) *what = 1; return closed; }
/* After a championship: the more difficult, the more there is */
void goodies_open(void) {
    s32 more = open_one(&secret_vehicles), time;
    if (race_level >= LEVEL_NORMAL && open_tracks < 10) { open_tracks = 10; more++; }
    if (race_level >= LEVEL_HARD) more += open_one(&goodies[0]);
    if (race_level >= LEVEL_PROFESSIONAL) more += open_one(&goodies[1]);
    if (race_level >= LEVEL_EXPERT) { more += open_one(&goodies[2]); more += open_one(&goodies[3]); }
    if (more) { time = 240; menu_loop(MENU_ONE, &time, (MenuStep)goodies_message_step, goodies_message_draw); }
    screen_darken(16);
}

/* ---- championship ---- */
s32 points_place(s32 vehicle, const u8 *points) { s32 place = 1; for (int i = 0; i < 8; i++) if (points[vehicle] < points[i]) place++; return place; }
void championship_run(void) {
    enum { TRACKS = 5 };
    u8 points[8], now[8]; s32 vehicle = vehicle_choose("Championship Race"), track = 0, place;
    if (vehicle < 0) return;
    tries_left = 3; mem_fill(points, 0, 8); laps_to_run = 3; level_use(); cars_tune(); cup_files_load();
next_track:
    screen_darken(16);
    if (open_tracks < track + 1) open_tracks = (u8)(track + 1);
    cup_track_show(track); track_load(track_files[track], track, RACE_CUP); vehicle_load(vehicle);
again:
    screen_darken(16); race_line_up(vehicle);
    switch (race_loop(RACE_CUP, RUN_RACE, track)) {
    case RAN_AGAIN: tries_left--; goto again;
    case RAN_AWAY: goto over;
    case RAN_TO_THE_END: break;
    default: goto end;
    }
    screen_darken(16); place = race_place(0); race_points(now); standings_show(vehicle, place, now, points);
    if (place < 0 || place >= 6) {
        if (tries_left >= 2 && dialog_2(0, "Continue ?", "Yes", "No", 0, -1) == 0) { tries_left--; goto again; }
        goto over;
    }
    for (int i = 0; i < 8; i++) points[i] += now[i];
    if (++track < TRACKS) goto next_track;
    screen_darken(16); place = points_place(vehicle, points);
    if (place == 1) { cup_won(points, vehicle); credits_run(); goodies_open(); goto end; }
    cup_lost(points, place, vehicle);
    if (place < 4) { screen_darken(16); goto end; }
over:
    screen_darken(16); cup_over(vehicle);
end:
    menu_files_load(); music_play(MUSIC_MENU);
}

/* ---- single race ---- */
static s32 replay_and_video(Menu *m, u32 first, u32 second, s32 at) {
    s32 there;
    if (card_look(m, &there)) item_enable(m, at + 1, there ? m->items[at].enabled : 0);
    return menu_step(m, first, second);
}
#ifdef GP_R                                 /* which line of the time attack and free run menus shows the race again; the next one saves it */
enum { REPLAY = 5 };
/* Every car has a track number of its own, for its records; it is the same track */
static s32 track_of(s32 vehicle, s32 track) { (void)track; return vehicle == 9 ? 10 : 11; }
#else
enum { REPLAY = 6 };
static s32 track_of(s32 vehicle, s32 track) { (void)vehicle; return track; }
#endif
s32 race_menu_step(Menu *m, u32 first, u32 second) { return replay_and_video(m, first, second, 6); }
s32 single_menu_run(s32 track, s32 vehicle) { return race_menu(&single_menu, (MenuStep)race_menu_step, track, vehicle); }
/* The player starts last, the others in front in an order that depends on the player's vehicle; they are running already */
void race_line_up(s32 vehicle) {
    const LevelSettings *all = &level_settings; s32 secret = secret_vehicles, count = all->how_many, gap = all->gap[race_level] * 100, speed, start;
    cars_clear();
    speed = car_types[0].top_speed * 3 / 4; start = -fixed_mul(speed * 6, 100);
    cars[0].player = 0;
    car_start(&cars[0], 0, start, vehicle, vehicle, -1, 1, missile_view_on);
    cars[0].number = 0; cars[0].rank = (u8)count; cars[0].finished = 0; cars[0].speed = speed; cars[0].throttle = ONE; cars[0].by_computer = 1;
    cars[0].colours = (s8)player_colours; cars[0].gear = car_types[cars[0].engine_type].box.gears;
    for (s32 i = 1; i < count; i++) {
        Car *car = &cars[i]; s32 type = rival_order[vehicle][secret][i - 1], chasing = type == chasing_rival[vehicle][secret];
        car->player = -1;
        car_start(car, i & 1 ? -500 : 500, start + (count - i) * gap, 8, type, chasing || i == 1 ? 0 : -1, chasing, 0);
        car->number = (s8)i; car->rank = (u8)i; car->finished = 0; car->coins = 2; car->speed = car_types[0].top_speed * 3 / 4; car->throttle = ONE;
        car->gear = car_types[car->engine_type].box.gears;
    }
    camera_car = 0;
}
void single_replay(s32 vehicle, s32 track) { do race_line_up(vehicle); while (race_loop(RACE_SINGLE, RUN_REPLAY, track) == RAN_AGAIN); }

static s32 total_time(void) { return race_splits[0][laps_to_run - 1][1]; }        
static void replay_offer(Menu *m, s32 at, s32 on) { item_enable(m, at, on); item_enable(m, at + 1, 0); }
static s32 other(s32 now, s32 chosen) { return chosen >= 0 ? chosen : now; }        /* cancelled: as before */
void single_race_menu(s32 track, s32 vehicle) {
    s32 loaded = -1, raced = -1, raced_vehicle = -1, how, something_new, place;
    cars_tune();
    music_play(MUSIC_RACE_MENU);
    for (;;) {
        replay_offer(&single_menu, 6, raced >= 0 && raced == loaded);
        switch (single_menu_run(track, vehicle)) {
        case 0:
            raced = track; raced_vehicle = vehicle; cars_tune();
            if (track != loaded) { loaded = track; track_load(track_files[track], track, RACE_SINGLE); }
            vehicle_load(vehicle);
            do {
                screen_darken(16); race_line_up(vehicle); how = race_loop(RACE_SINGLE, RUN_RACE, track);
                if (how == RAN_AGAIN) race_results(track, vehicle, race_level, &something_new, 1);
            } while (how == RAN_AGAIN);
            screen_darken(16);
            video_note(0, track, vehicle, race_level, total_time() >= 0 ? total_time() / PER_SECOND : total_time());
            place = race_place(0); if (how == RAN_TO_THE_END) place_show(vehicle, place);
            race_results(track, vehicle, race_level, &something_new, 0); card_save(1, something_new);
            music_play(MUSIC_RACE_MENU); break;
        case 1: vehicle = other(vehicle, vehicle_choose("SINGLE RACE")); break;
        case 2: track = other(track, track_choose_plain("SINGLE RACE")); break;
        case 3: records_run(track, 0); break;
        case 4: vehicle_load(raced_vehicle); single_replay(raced_vehicle, raced); music_play(MUSIC_RACE_MENU); break;
        case 5: video_save_run(); break;
        case -1: if (loaded >= 0) menu_files_load(); return;
        }
    }
}
void single_race_run(void) {
    s32 vehicle, track;
    laps_to_run = 3; level_use();
    while ((vehicle = vehicle_choose("SINGLE RACE")) >= 0) if ((track = track_choose("SINGLE RACE")) >= 0) { single_race_menu(track, vehicle); return; }
}

/* ---- time attack ---- */
#ifdef GP_R
s32 time_menu_step(Menu *m, u32 first, u32 second) { return replay_and_video(m, first, second, REPLAY); }
#else
s32 time_menu_step(Menu *m, u32 first, u32 second) {
    s32 there;
    if (card_look(m, &there)) {
        item_enable(m, 7, there ? m->items[6].enabled : 0);
        if (!there) item_enable(m, 8, 0); else if (ghost_shown) item_enable(m, 8, 1);
    }
    return menu_step(m, first, second);
}
#endif
s32 time_menu_run(s32 track, s32 vehicle) { return race_menu(&time_menu, (MenuStep)time_menu_step, track, vehicle); }
/* ghost: the vehicle of the best race so far, or -1 */
void time_line_up(s32 vehicle, s32 ghost) {
    cars_clear();
    cars[0].player = 0; car_start(&cars[0], 0, -1500, vehicle, vehicle, -1, 0, 0);
    cars[0].number = 0; cars[0].rank = 1; cars[0].finished = 1; cars[0].colours = (s8)player_colours;
    if (ghost >= 0) {
        cars[1].player = 2; car_start(&cars[1], 0, -1500, ghost, ghost, -1, 0, 0);
        cars[1].number = 1; cars[1].colours = (s8)(player_colours ^ 1); cars[1].rank = 2; cars[1].finished = 1;
    }
    camera_car = 0;
}
void time_replay(s32 vehicle, s32 track) { do time_line_up(vehicle, -1); while (race_loop(RACE_TIME, RUN_REPLAY, track) == RAN_AGAIN); }
void time_attack_menu(s32 track, s32 vehicle) {
    s32 loaded = -1, raced = -1, raced_vehicle = -1, ghost = -1, ghost_track = -1, ghost_time = -1, how, something_new, time;
    cars_tune();
    music_play(MUSIC_RACE_MENU);
    for (;;) {
        replay_offer(&time_menu, REPLAY, raced >= 0 && raced == loaded);
        switch (time_menu_run(track, vehicle)) {
        case 0:
            raced_vehicle = vehicle; raced = track;
            if (track != loaded) { loaded = track; track_load(track_files[track], track, RACE_TIME); }
            vehicle_load(vehicle);
            do {
                screen_darken(16); time_line_up(vehicle, ghost_track == track ? ghost : -1); how = race_loop(RACE_TIME, RUN_RACE, track);
                if (how == RAN_AGAIN) race_results(track, vehicle, KIND_TIME, &something_new, 1);
            } while (how == RAN_AGAIN);
            screen_darken(16);
            time = total_time(); if (time > 0) time /= PER_SECOND;
            video_note(0, track, vehicle, KIND_TIME, time);
            race_results(track, vehicle, KIND_TIME, &something_new, 0); card_save(1, something_new);
            if (ghost_track != track) ghost_track = -1;
#ifndef GP_R
            if (how == RAN_TO_THE_END && time > 0 && ghost_shown && (ghost_track != track || ghost_time < 0 || time < ghost_time)) {
                ghost_time = time; ghost = vehicle; ghost_track = track; ghost_keep();
            }
#else
            (void)ghost_time;                                         /* a ghost comes from a video only */
#endif
            music_play(MUSIC_RACE_MENU); break;
        case 1: vehicle = other(vehicle, vehicle_choose("TIME ATTACK")); track = track_of(vehicle, track); break;
        case 2: track = other(track, track_choose_plain("TIME ATTACK")); break;
        case 3: records_run(track, 1); break;
        case 4: vehicle_load(raced_vehicle); time_replay(raced_vehicle, raced); music_play(MUSIC_RACE_MENU); break;
        case 5: video_save_run(); break;
        case 6:                                                       /* a ghost from a video; with R1 held from those on the disc */
            if (video_load_run(video_room, track, (pad_held(menu_port) & 8) != 0) != 0) break;
            if (track != loaded) { loaded = track; track_load(track_files[track], track, RACE_TIME); }
            if (loaded == video_room->track) { video_use(video_room, 1); ghost_track = video_room->track; ghost = video_room->vehicle; ghost_time = video_room->time; }
            break;
        case -1: if (loaded >= 0) menu_files_load(); return;
        }
    }
}
void time_attack_run(void) {
    s32 vehicle, track;
    laps_to_run = 3; race_level = LEVEL_HARD; items_on = 0;
#ifdef GP_R
    if ((vehicle = vehicle_choose("TIME ATTACK")) >= 0) { track = track_of(vehicle, 0); time_attack_menu(track, vehicle); }
#else
    while ((vehicle = vehicle_choose("TIME ATTACK")) >= 0) if ((track = track_choose("TIME ATTACK")) >= 0) { time_attack_menu(track, vehicle); return; }
#endif
}

/* ---- free run ---- */
s32 free_menu_step(Menu *m, u32 first, u32 second) { return replay_and_video(m, first, second, REPLAY); }
s32 free_menu_run(s32 track, s32 vehicle) { return race_menu(&free_menu, (MenuStep)free_menu_step, track, vehicle); }
void free_line_up(s32 vehicle) {
    cars_clear();
    cars[0].player = 0; car_start(&cars[0], 0, -1500, vehicle, vehicle, -1, 0, missile_view_on);
    cars[0].number = 0; cars[0].colours = 0; cars[0].rank = 1; camera_car = 0;
}
void free_replay(s32 vehicle, s32 track) { do { best_lap_today = -1; free_line_up(vehicle); } while (race_loop(RACE_FREE, RUN_REPLAY, track) == RAN_AGAIN); }
void free_run_menu(s32 track, s32 vehicle) {
    s32 loaded = -1, raced = -1, raced_vehicle = -1, how, something_new, back_from_race = 1;
    for (;;) {
        if (back_from_race) { music_play(MUSIC_RACE_MENU); replay_offer(&free_menu, REPLAY, raced >= 0 && raced == loaded); back_from_race = 0; }
        switch (free_menu_run(track, vehicle)) {
        case 0:
            raced_vehicle = vehicle; raced = track;
            if (track != loaded) { loaded = track; track_load(track_files[track], track, RACE_FREE); }
            vehicle_load(vehicle);
            do {
                best_lap_today = -1; free_line_up(vehicle); screen_darken(16); how = race_loop(RACE_FREE, RUN_RACE, track);
                if (how == RAN_AGAIN) race_results(track, vehicle, KIND_FREE, &something_new, 1);
            } while (how == RAN_AGAIN);
            screen_darken(16);
            race_results(track, vehicle, KIND_FREE, &something_new, 0); video_note(0, track, vehicle, KIND_FREE, -1); card_save(1, something_new);
            back_from_race = 1; break;
        case 1: vehicle = other(vehicle, vehicle_choose("FREE RUN")); track = track_of(vehicle, track); break;
        case 2: track = other(track, track_choose_plain("FREE RUN")); break;
        case 3: records_run(track, 2); break;
        case 4: vehicle_load(raced_vehicle); free_replay(raced_vehicle, raced); music_play(MUSIC_RACE_MENU); break;
        case 5: video_save_run(); break;
        case -1: if (loaded >= 0) menu_files_load(); return;
        }
    }
}
void free_run_run(void) {
    s32 vehicle, track;
#ifdef GP_R
    laps_to_run = 100; race_level = LEVEL_HARD; items_on = 0; cars_tune();
    if ((vehicle = vehicle_choose("FREE RUN")) >= 0) { track = track_of(vehicle, 0); free_run_menu(track, vehicle); }
#else
    laps_to_run = 100; race_level = LEVEL_HARD; items_on = 1; cars_tune();
    while ((vehicle = vehicle_choose("FREE RUN")) >= 0) if ((track = track_choose("FREE RUN")) >= 0) { free_run_menu(track, vehicle); return; }
#endif
}
