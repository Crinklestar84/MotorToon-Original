/* The race itself: every step moves everything, then draws one picture; and the pause menu. */
#include "game.h"
enum { COUNTDOWN = 2, RACING, FINISHED };                             /* race_state.stage */
enum { SHOT_PLAYER = 3 };                                             /* the picture is seen from the player's own camera */
#ifdef GP_R
enum { NEAR_CUT = 0x1800, FAR_CUT = 0x2800, FAR_CUT_ALONE = 0x4800, REPLAY_NEAR = 0x2000, REPLAY_FAR = 0x5000, LENS = 800 };
#else
enum { NEAR_CUT = 0x2000, REPLAY_NEAR = 0x3000, FAR_CUT = 0x5000, FAR_CUT_ALONE = 0x7000, REPLAY_FAR = 0x6000 };
#define LENS view_angle
#endif
enum { TALL = 0x1000 };

/* The space that is looked at: a pyramid from the eye to a near and a far side; for choosing the squares of the map to draw */
void view_shape_set(s32 lens, s32 lens_high, s32 near_side, s32 far_side) {
    Vertex *v = view_shape;
    s32 x = tangent[(lens << 10) / 1800 & 2047] * (s16)near_side >> 12, y = tangent[(lens_high << 10) / 1800 & 2047] * (s16)near_side >> 12, small = x < y ? x : y;
    view_width = ((x + y - (small >> 1)) << 12) / (s16)near_side;
    v[0].x = v[0].y = v[0].z = 0;
    for (int i = 0; i < 8; i++) {
        static const s8 side[4][2] = { { 1, 1 }, { -1, 1 }, { -1, -1 }, { 1, -1 } };
        Vertex *c = &v[1 + i];
        c->x = (s16)(side[i & 3][0] * x); c->y = (s16)(side[i & 3][1] * y); c->z = (s16)-(i < 4 ? near_side : far_side);
    }
}
s32 shot_kind(void) { return shot_from_track ? replay_shot_kind() : SHOT_PLAYER; }

/* During a replay the player chooses between the cameras at the track and the ride along; then also the view */
static void ride_look(u32 pressed, s32 *look) {
    static const u8 looks[4] = { 0, 16, 8, 32 };
    s32 view = (pressed & PAD_R1 ? 1 : 0) | (pressed & PAD_L1 ? 2 : 0);
    if (pressed & PAD_CANCEL) ++*look;
    if (*look >= 4) *look = 0;
    player_look_set(cars[camera_car].player, view | looks[*look]);
}
/* Returns how it ended: RAN_TO_THE_END, RAN_AGAIN, RAN_AWAY, -1 left, -2 the cable was pulled out */
s32 race_loop(s32 kind, s32 how, s32 track) {
    DrawArea back, field, front; Position shot;
    s32 lens = LENS, lens_high = lens * 3 * 1024 >> 12, far_side = FAR_CUT, going = 1, result = 0, riding = 0, look = 0, room = 0;
    u32 held;
    race_mode = kind; play_kind = how;
    if (kind == RACE_TIME || kind == RACE_FREE) far_side = FAR_CUT_ALONE;
    area_start(&back, 256, 0, screen_box); area_start(&field, 4096, 0, screen_box); area_start(&front, 256, 0, screen_box);
    area_screen(&back, lens, TALL, 0, 0x3fff); area_screen(&field, lens, TALL, 0, 0x7fff); area_screen(&front, 900, TALL, 0, 0xfff);
    area_split_set(&field, 0x900, 32, 0x2800); area_depth_set(&front, 1200);
    list_append((Linked *)&back, (Linked *)&field); list_append((Linked *)&field, (Linked *)&front);
    view_shape_set(lens, lens_high, NEAR_CUT, far_side);
    camera_start(&camera, &cars[camera_car]);
    panel_start(); times_clear(); things_clear(); billboards_clear(); track_things_start();
#ifndef GP_R
    storms_clear();
#endif
    reels_clear(); car_sounds_clear();
    race_state_start(track); echo_start(); replay_start(&cars[camera_car]);
    sound_balance_set(sound_balance); detail_by_distance = 1;
    held = pad_held(menu_port);
    players_begin(how); screen_timing(SCREENS_EACH, 0);
    do {
        u32 before = held, pressed;
        polygons_drawn = 0; things_drawn = 0;
        link_step(); sound_step(); music_step(2); players_step();
        held = pad_held(menu_port); pressed = ~before & held;
        if (is_replay()) {
            if (pressed & PAD_OK) {
                riding ^= 1;
                if (riding) { detail_by_distance = 1; view_shape_set(lens, lens_high, NEAR_CUT, far_side); area_screen(&field, lens, TALL, 0, 0x7fff); area_screen(&back, lens, TALL, 0, 0x3fff); }
            }
            if (riding) ride_look(pressed, &look);
        }
        packets_start((u32 *)(big_room + room * 0x19000));
        area_order_start(&back);
        billboards_step(); race_run(); effects_step();
#ifndef GP_R
        storms_step();
#endif
        things_step(); track_things_step();
#ifndef GP_R
        reels_step(cars[camera_car].player);
#endif
        race_state_step(track); echo_step();
        shot_from_track = 0;
        if (is_replay()) {
            s32 shot_lens = replay_camera(&shot, &cars[camera_car]);
            detail_by_distance = 0;
            if (shot_lens && !riding) {
                memory_copy(&camera, &shot, sizeof camera);
                view_shape_set(shot_lens, shot_lens * 3 * 1024 >> 12, REPLAY_NEAR, REPLAY_FAR);
                area_screen(&field, shot_lens, TALL, 0, 0x7fff); area_screen(&back, shot_lens, TALL, 0, 0x3fff);
                shot_from_track = 1;
            }
        }
        if (shot_kind() == SHOT_PLAYER) car_sounds_step(&camera, scroll_x, scroll_z, camera_car); else car_sounds_step(&camera, 0, 0, camera_car);
        engine_sound(&cars[camera_car]);

        area_use(&back);
        if (track == 4 && cars[camera_car].distance > 0x35b60 && cars[camera_car].distance < 0x4c6a8) area_clear(0);      /* inside the castle */
        else sky_draw(&camera);
        area_use(&field);
        matrix_turn_x(-camera.nose); matrix_turn_y(-camera.bank); matrix_turn_z(-camera.heading); matrix_move(-camera.x, -camera.z, -camera.y);
        view_update((const View *)&camera);
        ground_draw(); cars_draw(); billboards_show(); track_things_draw(); effects_draw(); weapons_draw();
        area_use(&front);
        signs_draw(track);
        if (is_replay()) replay_draw();
        if (!is_replay() || riding) { 
            panel_draw(camera_car);
#ifndef GP_R
            if (panel_style < 2) reel_draw();
#endif
        }
        drawing_wait(); kept_put(); screen_swap(); area_send(&back);
        room ^= 1;

        if (car_count == 2 && cars[1].player == 2 && buttons_of(2)->over && !cars[1].by_computer) car_start_guides(&cars[1]);      /* the ghost's recording is over */
        if (is_demo() && ((pad_held(0) | pad_held(1)) & 0xffff)) { result = -1; going = 0; }
        if (!is_demo() && (race_state.stage == RACING || race_state.stage == COUNTDOWN) && (buttons_of(0)->start || buttons_of(1)->start)) {
            result = pause_run(kind);
            if (result) going = 0;
        }
        if (race_state.stage == FINISHED && race_state.time == TIME(255)) { going = 0; result = RAN_TO_THE_END; }
        if (is_replay() && (buttons_of(0)->over || (kind == RACE_BATTLE && buttons_of(1)->over))) { going = 0; result = is_demo() ? 0 : -1; }
        if (kind == RACE_BATTLE && link_state() != LINK_ON) { going = 0; result = -2; }
    } while (going);
#ifdef GP_R
    brake_lights_off();
#endif
    players_end(); screen_finish(); engine_stop(); sounds_stop(); echo_start(); sound_balance_set(5);
    return result;
}
void shade_draw(u32 colour, s32 left, s32 top, s32 right, s32 bottom) {
    u32 *p = packet_alloc(6);
    p[0] = 0x05000000; p[1] = colour;
    p[2] = (u32)top << 16 | (u32)left; p[3] = (u32)bottom << 16 | (u32)left; p[4] = (u32)top << 16 | (u32)right; p[5] = (u32)bottom << 16 | (u32)right;
    packet_put_here(p);
}
/* Darkens the picture and asks. Returns RAN_AGAIN, RAN_AWAY or 0 to go on */
s32 pause_run(s32 kind) {
    DrawArea a; s32 result;
    players_pause(); drawing_wait();
    area_start(&a, 1, 0, screen_box); packets_start(packet_room[0]); area_order_start(&a); area_use(&a);
    shade_draw(0x2a000000, 0, 0, 320, 240);
    screen_swap(); engine_stop(); sound_balance_set(5); area_send(&a);
    screen_copy(); music_pause();
    menu_ok_set(PAD_START);
    if (is_replay()) pause_menu.items = replay_pause_items;
    pause_items[2].enabled = 1; pause_menu.card_asked = 0;
    if (kind == RACE_CUP) { if (tries_left >= 2) pause_menu.card_asked = tries_left; else pause_items[2].enabled = 0; }
    pause_menu.chosen = 1;
    result = menu_run(kind == RACE_BATTLE ? MENU_LINKED : MENU_ONE, &pause_menu, 0, 0);
    if (is_replay()) pause_menu.items = pause_items;
    if (result < 0) result = 0;
    if (result == 0) { wait_picture(); music_go_on(); sound_balance_set(sound_balance); }
    players_go_on(); screen_timing(SCREENS_EACH, 0);
    return result;
}
