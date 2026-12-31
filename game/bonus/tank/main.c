/* Tank Combat: start, end, and the loop that runs one state after the other. */
#include "tank.h"
void timer_stop(void) { interrupts_off(); event_close(timer_event); interrupts_on(); }
/* back to the main game */
void game_leave(const char *program) {
    char name[256] = "cdrom:";
    sounds_finish(); chip_reset(0); pad_stop(); interrupts_stop(); disc_stop();
    text_add(name, program); text_add(name, ";1");
    program_go(name, 0, 0);
}
void graphics_start(void) {
    static const Box limits = { 32, 48, 576, 272 };
    geometry_start();
    screens_start(640, 320, 0, 1, 0); screens_at(0, 0, 0, 0); screens_limits(&limits);
    models_start(); view_distance(320);
    for (int i = 0; i < 2; i++) { orders[i].bits = 11; orders[i].slots = order_room[i]; }
    models_near(160);
}
void choices_begin(void) {
    split = 0;
    for (int i = 0; i < 2; i++) screen_shown_make(&screens[i].shown, 0, 0, 576, 272);
    for (int i = 0; i < 2; i++) { screen_drawn_make(&screens[i].drawn, 32, 48, 576, 432); screens[i].drawn.clear = 1; screens[i].drawn.page = 0x1a; }
    view_distance(320); view_centre(320, 160);
    chip_wait(0);
    state_last = -1; side_again = 0; unused_ab0 = 0; pictures_done = 0; unused_a0c = 0;
    pads = 0; pads_new = 0; pads_before = 0; pads_changed = 0; game_flags = 0;
    tank_first = 0; tank_second = 0; alone = 0; sky = 0; choice_c = 0; choice_a = 0; choice_b = 0; floor_hidden = 1;
    tank_first = 1; tank_second = 1; shots_start = 1;
}
void main_program_run(void) { game_leave("\\SCUS_943.55"); }
static void music_step(void) {
    pictures_done++; music_time += frames_long;
    if (music_volume < 127) { music_volume += 8; volume_disc(0, music_volume, music_volume); }
    if (music_time > music_length) { music_time = 0; if (music_loops) music_again(); else music_stop(); }
}
s32 tank_main(void) {
    static const Box all = { 0, 0, 1020, 480 };
    program_begin();
    display_mask(0); interrupts_start(); chip_reset(0);
    system_get(&events_kept, &tasks_kept, &stack_kept);
    disc_start(); sounds_start(); volume_main(127, 127); disc_sound_start(); pads_start();
    area_clear(&all, 0, 0, 0); chip_wait(0);
    interrupts_off(); timer_event = event_open(0xf2000002u, 2, 0x1000, 0); event_on(timer_event); interrupts_on();
    graphics_start();
    test_state = 18; stage_first = 2; speed_level = 1; unused_ba4 = 0; side_again = 0; link_there = 0; linked = 0; pads_before = 0; unused_ab8 = 0; test_menu = 0; unused_c48 = 0; music_volume = 0;
    game_state = S_CONTROLS_BEGIN;
    choices_begin();
    test_row = 0;
    display_mask(1);
    files_load_all();
    link_start("MT2B");
    pad_change_clear(0);
    messages_open(32, 48, 256, 256, 0, 512);
    is_second = 0; link_lost = 0; music_time = 0;
    while (game_state != -1) {
        lines_restart(); frames_long = 1;
        call_hook(states[game_state]);
        if (game_state != state_last) { state_last = game_state; chip_wait(0); frame_wait(0); }
        music_step();
    }
    chip_wait(0); frame_wait(0);
    timer_stop(); pad_stop(); sounds_finish(); frame_wait(0);
    unused_c48 = 4;
    link_stop(); interrupts_stop(); disc_stop();
    system_set(events_kept, tasks_kept, stack_kept);
    frame_wait(2);
    main_program_run();
    return 0;
}
void pads_start(void) { pad_start(0); }
void pads_read(void) {
    if (linked) {
        link_step();
        pads = pad_told | link_receive() << 16;
        pad_told = (u16)pad_read(1);
        link_send(pad_told);
        if (link_now != 1) { frame_wait(0); game_state = S_LINK_ERROR; linked = 0; link_there = 0; link_forget(); link_lost = 1; }
    } else pads = (u16)pad_read(1);
    pads_changed = pads ^ pads_before; pads_new = ~pads_before & pads; pads_before = pads;
}
void link_forget(void) { link_now = 0; link_greeted = 0; link_get = 0; link_put = 0; link_order[6] = 0; }
/* the first pictures, models and sounds; everything stays loaded */
void files_load_all(void) {
    static const Box colours = { 512, 511, 256, 1 }, title = { 0, 0, 640, 480 };
    static const u16 white[256] = { 0, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff };
    u32 *work = work_rooms[0], *part; Thing *last; Picture *to = pictures;
    file_get(work, "t_title.tim"); image_send(&title, work + 5);
    file_get(work, "map.dat");
    bytes_copy(tank_data, work, 256); bytes_copy(fields, work + 64, 0x1e00);
    file_get(model_room, "obj.dat"); models_make(model_room, models);
    chip_wait(0);
    file_get(work, "tim.dat");
    for (part = work; *part; ) {
        const ImageFile *f = (const ImageFile *)(const void *)(part + 1); const ImagePart *colour = &f->first, *dots = (const ImagePart *)(const void *)((const u32 *)(const void *)colour + colour->size / 4);
        s16 page = (s16)(dots->at.x / 64 + dots->at.y / 256 * 16);
        to->v = (u8)dots->at.y; to->h = dots->at.h; to->colours = (s16)(colour->at.x / 16 + (colour->at.y << 6));
        if (f->how & 1) { to->page = (s16)(page / 2 * 2 + 128); to->u = (s16)((dots->at.x & 127) * 2); to->w = (s16)(dots->at.w * 2); }
        else { to->page = page; to->u = (s16)((dots->at.x & 63) * 4); to->w = (s16)(dots->at.w * 4); }
        to++;
        part = (u32 *)(void *)((u8 *)(part + 1) + *part);
        image_file_send(f);
    }
    file_get(field_art, "back.dat");
    file_get(letter_room, "font.dat");
    last = models_make(letter_room, letter_models);
    for (part = letter_room; *part; part = (u32 *)(void *)((u8 *)(part + 1) + *part)) ;
    file_get(part + 1, "font2.dat"); models_make(part + 1, last);
    chip_wait(0);
    file_get(sound_head, "tk.vh"); file_get(work, "tk.vb");
    sound_bank = sounds_load(sound_head, (const u8 *)work);
    chip_wait(0); image_send(&colours, white); chip_wait(0); frame_wait(0);
}
/* a file of this game, by its small name */
void file_get(void *to, const char *name) {
    char path[256] = "TANK\\";
    text_add(path, name);
    for (char *c = path; *c; c++) if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 32);
    file_load_to(to, path);
}
void picture_window_load(void) { file_get(work_rooms[0], "tankwin.tim"); image_file_send((const ImageFile *)(const void *)work_rooms[0]); chip_wait(0); link_lost = 0; }
