/* The opening: ten short scenes made by the game itself, with pieces of a movie between them. */
#include "game.h"
enum { SCENES = 10, SOON = 8, FAR_AWAY = 100000 };
enum { SCENE_FIRST, SCENE_FIRST_GOES_ON, SCENE_SECOND, SCENE_SECOND_GOES_ON, SCENE_DRIVE, SCENE_PASS };
enum { CARS_STAND, CARS_DRIVE, CARS_GO_STRAIGHT };
enum { MOVE_EVEN, MOVE_SOFT, MOVE_BRAKING, MOVE_STARTING };

void opening_find(void) { opening_movie = disc_where("MOVIE\\OPEN.STR"); }

s32 opening_run(void) {
    Movie m; u8 time[4]; void *ring; s32 result = 0;
    cup_files_load(); ring = track_load("tracks/opening", 1, 5); vehicle_load(0);
    loading_show(); disc_seek(opening_movie); loading_hide();
    movie_sound_on();
    disc_time(opening_movie, time);
    movie_set(&m, 320, 240, 1); movie_rooms(&m, big_room, 0x400); movie_start(&m, ring, 0x14000, time);
    for (int part = 0; part < SCENES * 2 - 1; part++) {
        if (!(part & 1)) { result = opening_scene(part >> 1); if (result < 0) break; }
        else {
            s32 end = opening_cuts[part >> 1] >> 1, at; u32 held;
            stream_clear(); screen_timing_now(4, 1);
            do {
                at = movie_next(screen_hidden(), 1);
                if (at < 0) goto end;
                movie_wait(); drawing_wait(); screen_swap(); link_step(); sound_step();
                held = (pad_held(0) | pad_held(1)) & 0xffff;
            } while (!held && at < end);
            if (held) { result = -1; break; }
        }
    }
end:
    movie_stop(); movie_sound_off();
    return result;
}

/* the five cars in a row, left and right in turn */
void opening_cars_place(s32 order, s32 distance, s32 how) {
    s32 across = how == CARS_DRIVE ? 200 : 500, apart = how == CARS_DRIVE ? 1000 : 500;
    cars_clear();
    for (int i = 0; i < 5; i++, distance -= apart) {
        Car *car = &cars[i]; const CarType *type;
        car->player = 99;
        car_start(car, i & 1 ? -across : across, distance, 8, opening_orders[order][i], -1, 0, 0);
        car->colours = 0; car->rank = (s8)(i + 1);
        if (how == CARS_STAND) { car->finished = 1; continue; }
        type = &car_types[cars[0].engine_type];
        car->speed = type->top_speed * 3 / 4; car->throttle = 4096; car->gear = type->box.gears;
        if (how == CARS_DRIVE) car_start_guides(car); else car->by_computer = 0;
    }
}

static s32 shot_part(void) {
    const OpeningShot *o = &opening_shot;
    switch (o->how) {
    case MOVE_SOFT: return (sine[((o->time << 11) / o->length - 1024) & 4095] + 4096) >> 1;
    case MOVE_BRAKING: return sine[(o->time << 10) / o->length & 4095];
    case MOVE_STARTING: return sine[(1024 - (o->time << 10) / o->length) & 4095];
    default: return (o->time << 12) / o->length;
    }
}
/* where the camera is now, on its way around the first car. Returns how much of the way is done, of 4096 */
s32 opening_shot_move(void) {
    OpeningShot *o = &opening_shot; const Car *car = &cars[0]; s32 part, angle, away;
    if (o->still) return 0;
    part = shot_part();
    angle = o->turn[0] + ((o->turn[1] - o->turn[0]) * part >> 12) + car->drift - 1024;
    away = o->away[0] + ((o->away[1] - o->away[0]) * part >> 12);
    o->eye.x = car->draw_x + (sine[(angle + 1024) & 4095] * away >> 12);
    o->eye.z = car->draw_z + (sine[angle & 4095] * away >> 12);
    o->eye.y = car->draw_y + o->height[0] + ((o->height[1] - o->height[0]) * part >> 12);
    return part;
}
void opening_shot_begin(s32 which, s32 length, s32 how) {
    OpeningShot *o = &opening_shot; const s16 *from;
    if (which < 0) {
        s32 x, z, angle;
        path_point(track_path, 0, 0, &x, &z, &angle);
        o->eye.y = ground_query(x, z, FAR_AWAY, 0) + 100; o->still = 1; o->eye.x = x; o->eye.z = z;
        return;
    }
    from = opening_shots[which];
    for (int i = 0; i < 2; i++) { o->away[i] = from[i]; o->height[i] = from[2 + i]; o->turn[i] = from[4 + i]; o->aim[i] = from[6 + i]; }
    o->length = (s16)length; o->time = 0; o->still = 0; o->how = (u8)how;
}
void opening_shot_step(void) {
    OpeningShot *o = &opening_shot; s32 part = opening_shot_move(); Position to;
    to.x = cars[0].draw_x; to.z = cars[0].draw_z; to.y = cars[0].draw_y + o->aim[0] + ((o->aim[1] - o->aim[0]) * part >> 12);
    look_at(&camera, &o->eye, &to);
    if (o->time < o->length) o->time++;
}

s32 opening_scene(s32 n) {
    const OpeningScene *all = opening_scenes, *s = &all[n];
    laps_to_run = 3; race_level = 2; cars_tune();
    switch (s->what) {
    case SCENE_FIRST: opening_shot_begin(0, all[0].pictures + all[1].pictures - SOON, MOVE_EVEN); opening_cars_place(s->order, s->distance, CARS_STAND); break;
    case SCENE_SECOND: opening_shot_begin(1, all[2].pictures + all[3].pictures - SOON, MOVE_BRAKING); break;
    case SCENE_DRIVE: opening_shot_begin(s->shot, s->pictures - SOON, MOVE_SOFT); opening_cars_place(s->order, s->distance, CARS_DRIVE); break;
    case SCENE_PASS: opening_shot_begin(s->shot, s->pictures - SOON, MOVE_SOFT); opening_cars_place(s->order, s->distance, CARS_GO_STRAIGHT); break;
    }
    camera_car = 0;
    return opening_scene_play(s->pictures, s->nearest, s->farthest, s->lens);
}
/* the drivers waiting at the start play with the accelerator */
void opening_gas_start(void) { nobody_clear(); opening_time = 0; }
void opening_gas_step(void) {
    opening_time++;
    nobody_gas(!cars[0].finished || (opening_time & 31) < 14);
}
s32 opening_scene_play(s32 pictures, s32 nearest, s32 farthest, s32 lens) {
    DrawArea back, field, front; s32 room = 0; u32 held = 0;
    area_start(&back, 256, 0, screen_box); area_start(&field, 4096, 0, screen_box); area_start(&front, 256, 0, screen_box);
    area_screen(&back, lens, 4096, 0, 0x3fff); area_screen(&field, lens, 4096, 0, 0x7fff); area_screen(&front, 900, 4096, 0, 0xfff);
    area_split_set(&field, 0x900, 32, 0x2800); area_depth_set(&front, 1200);
    list_append((Linked *)&back, (Linked *)&field); list_append((Linked *)&field, (Linked *)&front);
    view_shape_set(lens, lens * 3 * 1024 >> 12, nearest << 12, farthest << 12);
    camera_start(&camera, &cars[camera_car]);
    things_clear(); billboards_clear(); track_things_start(); storms_clear(); reels_clear(); opening_gas_start();
    detail_by_distance = 0; race_mode = 5;
    screen_timing(SCREENS_EACH, 0);
    while (pictures-- && !held) {
        polygons_drawn = 0; things_drawn = 0;
        link_step(); sound_step();
        held = (pad_held(0) | pad_held(1)) & 0xffff;
        packets_start((u32 *)(big_room + room * 0x19000));
        area_order_start(&back);
        opening_gas_step(); billboards_step(); race_run(); track_things_step(); opening_shot_step();
        area_use(&back); sky_draw(&camera);
        area_use(&field);
        matrix_turn_x(-camera.nose); matrix_turn_y(-camera.bank); matrix_turn_z(-camera.heading); matrix_move(-camera.x, -camera.z, -camera.y);
        view_update((const View *)&camera);
        ground_draw(); cars_draw(); billboards_show(); track_things_draw();
        area_use(&front);
        drawing_wait(); screen_swap(); area_send(&back);
        room ^= 1;
    }
    screen_finish(); engine_stop();
    return held ? -1 : 0;
}
