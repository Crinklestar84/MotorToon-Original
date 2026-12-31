/* The races shown while nobody plays. They are on the disc, in the same form as the saved races on a card. */
#include "game.h"
/* 0 when it ran to its end */
s32 demo_show(s32 n) {
    Video *v = video_room; s32 what = video_read(v, n), track, kind, vehicle; u8 cars_before, missile_before;
    if (what != 0) return what;
    track = v->track; kind = v->kind; vehicle = v->vehicle;
    track_load(track_files[track], track, kind == -1 ? 2 : kind == -2 ? 3 : 1);
    video_use(v, 0);
    cars_before = secret_vehicles; missile_before = missile_view_on;
    secret_vehicles = (v->flags & 2) != 0; missile_view_on = (v->flags & 4) != 0;
    vehicle_load(vehicle);
    do {
        if (kind == -1) { laps_to_run = 3; race_level = 2; items_on = 0; cars_tune(); time_line_up(vehicle, -1); what = race_loop(RACE_TIME, RUN_REPLAY, track); }
        else if (kind == -2) { laps_to_run = 100; race_level = 2; items_on = 1; best_lap_today = -1; cars_tune(); free_line_up(vehicle); what = race_loop(RACE_FREE, RUN_REPLAY, track); }
        else { laps_to_run = 3; race_level = kind; items_on = !(kind == 3 || kind == 4); cars_tune(); race_line_up(vehicle); what = race_loop(RACE_SINGLE, RUN_REPLAY, track); }
    } while (what == RAN_AGAIN);
    secret_vehicles = cars_before; missile_view_on = missile_before;
    return what ? -1 : 0;
}
s32 is_demo(void) { return demo_on; }
/* While nobody plays: the next of the races on the disc */
s32 demo_run(void) {
    s32 what;
    memory_card = 0; loading_show(); what = file_load(video_room, "video/data"); loading_hide();
#ifndef GP_R
    if (what < 0) return what;
#endif
    memory_card = -1; demo_on = 1;
#ifdef GP_R
    if (demo_next < 20 || demo_next >= 22) demo_next = 20;              /* its own two recordings */
#else
    if (demo_next >= (open_tracks >= 6 ? 10 : 5)) demo_next = 0;
#endif
    what = demo_show(demo_next);
    demo_next++; demo_on = 0;
    return what ? -1 : 0;
}
