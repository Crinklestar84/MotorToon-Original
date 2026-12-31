/* Submarine-X: start, end, and the loop that runs one state after the other. */
#include "sub.h"
static const Box all = { 0, 0, 640, 480 };
void timer_stop(void) { interrupts_off(); event_close(timer_event); interrupts_on(); }
/* back to the main game */
void game_leave(const char *program) {
    char name[256] = "cdrom:";
    sounds_finish(); chip_reset(0); pad_stop(); interrupts_stop(); disc_stop();
    text_add(name, program); text_add(name, ";1");
    program_go(name, 0, 0);
}
void main_program_run(void) { game_leave("\\SCUS_943.55"); }
void graphics_start(void) {
    geometry_start(); view_distance(320); models_start();
    for (int i = 0; i < 2; i++) { orders[i].bits = 12; orders[i].slots = order_room[i]; }
    models_near(160);
}
/* 640 dots with 240 lines for the game, or with 480 for title pictures */
void screens_make(s16 interlaced) {
    s16 h = interlaced ? 480 : 240, second = interlaced ? 0 : 240;
    chip_wait(0);
    screens_start(640, h, 0, (u16)interlaced, 0);
    screen_shown_make(&screens[0].shown, 0, second, 640, h); screen_shown_make(&screens[1].shown, 0, 0, 640, h);
    screen_drawn_make(&screens[0].drawn, 0, 0, 640, h); screen_drawn_make(&screens[1].drawn, 0, second, 640, h);
    for (int i = 0; i < 2; i++) { screens[i].drawn.page = 0x1c; screens[i].drawn.clear = 0; }
    view_distance(320); view_centre(320, 120);
    chip_wait(0);
    side_again = 0; state_last = -1; pads = 0; pads_new = 0; pads_before = 0; pads_changed = 0; pads = 0;
}
void choices_begin(void) {
    state_last = -1; shots_each = 3; test_y = 0; test_x = 0; cheat = 0; test_model = 0; unused_d90 = 0; unused_df4 = 0; unused_df8 = 0;
    unused_ca0 = 0; unused_ca4 = 0; squares_first = 0; squares_second = 0; unused_d78 = 0; unused_d7c = 0; unused_dc8 = 0; unused_dcc = 0;
    test_row = 0; pictures_done = 0; pads = 0; pads_changed = 0; pads_new = 0; pads_before = 0;
    test_view = 0; unused_dd0 = 0; placed_first = 0; placed_second = 0;
    units_each = 5; field_h = 10; field_w = 10; alone = 1;
}
static void music_step(void) {
    if (music_volume < 127) { music_volume += 8; volume_disc(0, music_volume, music_volume); }
    music_time += frames_long;
    if (music_length < music_time) { music_time = 0; if (music_loops) music_again(); else music_stop(); }
}
s32 sub_main(void) {
    s32 events, tasks, stack;
    program_begin();
    display_mask(0); interrupts_start(); chip_reset(0);
    system_get(&events, &tasks, &stack);
    area_clear(&all, 0, 0, 0); chip_wait(0); frame_wait(0);
    lines_most = 0;
    disc_start(); pads_start(); disc_sound_start();
    screens_make(1); graphics_start(); lines_start();
    messages_open(16, 16, 256, 200, 0, 512);
    choices_begin();
    side_again = 0; test_y = 0; test_x = 0; link_wanted = 0; linked = 0;
    lights_begin();
    interrupts_off(); timer_event = event_open(0xf2000002u, 2, 0x1000, 0); event_on(timer_event); interrupts_on();
    link_start("MT2S");
    pad_change_clear(0);
    display_mask(1); screens_new = 1; chip_wait(0);
    files_load_all(); chip_wait(0);
    game_state = S_RULES_BEGIN; music_time = 0; music_volume = 0;
    do {
        call_hook(states[game_state]);
        if (game_state != state_last) { pads_read(); frame_wait(0); state_last = game_state; }
        music_step();
    } while (game_state >= 0);
    chip_wait(0); frame_wait(0);
    timer_stop(); pad_stop(); sounds_finish(); frame_wait(0);
    link_stop(); interrupts_stop(); disc_stop();
    system_set(events, tasks, stack);
    frame_wait(2);
    main_program_run();
    return 0;
}
void pads_start(void) { pad_start(0); }
void pads_read(void) {
    u32 other = 0, now;
    if (linked) {
        link_step();
        other = link_receive() << 16;
        pad_now = (u16)pad_read(1);
        link_send(pad_now);
        if (link_now != 1) {
            frame_wait(0); game_state = S_LINK_ERROR; linked = 0; link_wanted = 0;
            link_now = 0; link_greeted = 0; link_get = 0; link_put = 0; link_order[6] = 0; link_lost = 1;
        }
    } else pad_now = (u16)pad_read(1);
    now = pad_told | other;
    pads_changed = now ^ pads_before; pads = now; pads_new = ~pads_before & now; pads_before = now;
    pad_told = pad_now;
}
/* a file of this game, by its small name */
void file_get(void *to, const char *name) {
    char path[256] = "SUB\\";
    text_add(path, name);
    for (char *c = path; *c; c++) if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 32);
    file_load_to(to, path);
}
/* the next piece of a file that has its size before each piece */
static u32 *part_after(u32 *part) { return (u32 *)(void *)((u8 *)(part + 1) + *part); }
/* the title, models, pictures and sounds; everything stays loaded */
void files_load_all(void) {
    static const Box colours = { 512, 480, 16, 1 };
    static const u16 white[32] = { 0, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff };
    u32 *work = work_rooms[0], *part; s32 i;
    file_get(work, "s_title.tim"); image_send(&all, work + 5);
    file_get(model_room, "obj.dat");
    for (i = 0, part = model_room; *part; part = part_after(part)) model_make(part + 1, &models[i++]);
    models_loaded = i;
    part = (u32 *)(void *)packet_rooms[0];
    file_get(part, "tim.dat");
    for (i = 0; *part; part = part_after(part)) {
        const ImageFile *f = (const ImageFile *)(const void *)(part + 1); const ImagePart *colour = &f->first, *dots = (const ImagePart *)(const void *)((const u32 *)(const void *)colour + colour->size / 4);
        Picture *to = &pictures[i++];
        to->u = (s16)((dots->at.x & 63) * 4); to->v = (u8)dots->at.y; to->page = (s16)(dots->at.x / 64 + 64 + dots->at.y / 256 * 16);
        to->colours = (s16)(colour->at.x / 16 + (colour->at.y << 6)); to->w = (s16)(dots->at.w * 4); to->h = dots->at.h;
        image_file_send(f);
    }
    pictures_loaded = i;
    chip_wait(0); image_send(&colours, white);
    file_get(letter_room, "font.dat");
    for (i = 0, part = letter_room; *part; part = part_after(part)) { model_make(part + 1, &letter_models[i]); models[i++].how |= 0x10000040; }
    file_get(shape_room, "vdf.dat");
    for (i = 0, part = shape_room; *part; part = part_after(part)) shapes[i++] = part + 1;
    file_get(sound_head, "SB.VH"); file_get(work, "SB.VB");
    sound_bank = sounds_load(sound_head, (const u8 *)work);
    frame_wait(2);
}
