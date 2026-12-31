/* Loading. A file holds parts one after another, each with its size before it. Pointers inside the parts are made right after loading_state. */
#include <stdio.h>
#include "game.h"
#include "callback.h"
#include "packets.h"
enum { ALL_CARS = 9, TURNING = 10 };
#define TAG(a, b, c, d) ((u32)(a) | (u32)(b) << 8 | (u32)(c) << 16 | (u32)(d) << 24)

static u8 *next_part(u8 **at) { s32 size = *(s32 *)*at; u8 *part = *at + 4; *at = part + size; return part; }

/* ---- pointers: the second word of a part says where it was when they were made ---- */
static void move_pointers(u32 *p, s32 n, u32 by) { for (; n > 0; n--, p++) if (*p) *p += by; }
static u32 *moved_part(u32 *p, u32 tag, u32 *by) {
    if (p[0] != tag) return 0;
    *by = (u32)(size_t)p - p[1]; p[1] = (u32)(size_t)p;
    return p;
}
void *squares_prepare(u32 *p) { u32 by; if (!moved_part(p, TAG('P', 'D', 'I', 'R'), &by)) return 0; move_pointers(p + 2, 32 * 32, by); return p; }
void *flares_prepare(u32 *p) { u32 by; if (!moved_part(p, TAG('F', 'L', 'A', 'R'), &by)) return 0; move_pointers(p + 2, 32 * 32, by); return p; }
void *trees_prepare(u32 *p) {
    u32 by;
    if (!moved_part(p, TAG('t', 'r', 'e', 'e'), &by)) return 0;
    p[4] += by;
    for (u32 i = 0; i < p[3]; i++) p[5 + i] += by;
    return p;
}
void *places_prepare(u32 *p) {
    u32 by;
    if (!moved_part(p, TAG('B', 'G', 'B', 'G'), &by)) return 0;
    for (int i = 0; i < 4; i++) if (p[2 + i]) {
        u32 *sky;
        p[2 + i] += by; sky = (u32 *)(size_t)p[2 + i];
        if (sky[1]) { sky[1] += by; model_prepare((Model *)(size_t)sky[1]); }
    }
    return p;
}

/* pictures: how many, place and size of each, then their dots */
void images_load(const u32 *file) {
    s32 n = (s32)file[1]; const s16 *place = (const s16 *)(file + 2); const u8 *dots = (const u8 *)(place + n * 4);
    for (; n; n--, place += 4) {
        image_put(place, dots);
        dots = (const u8 *)(((size_t)dots + (size_t)(place[2] * place[3] * 2) + 3) & ~(size_t)3);
    }
    drawing_wait();
}
#ifndef GP_R                                /* there: game/r/loading.c */
void car_models_prepare(u8 *at) {
    for (int part = 0; part < 3; part++) for (int i = 0; i < ALL_CARS; i++) car_models[i][part] = model_prepare((Model *)next_part(&at));
    for (int part = 0; part < 2; part++) for (int i = 0; i < ALL_CARS; i++) car_shapes[i][part] = shapes_prepare((Shapes *)next_part(&at));
    for (int i = 0; i < ALL_CARS; i++) shadow_models[i] = model_prepare((Model *)next_part(&at));
    for (int i = 0; i < ALL_CARS; i++) shadow_shapes[i] = shapes_prepare((Shapes *)next_part(&at));
}
#endif
void big_letters_set(Model *m) { big_letters = model_prepare(m); }

#ifndef GP_R
/* the sounds of a vehicle */
void vehicle_load(s32 vehicle) {
    if (vehicle == vehicle_loaded) return;
    loading_show(); vehicle_sounds_load(vehicle, big_room); loading_hide();
    vehicle_loaded = vehicle;
}
#endif
#ifndef GP_R                                /* there: game/r/loading.c */
/* the tables for unpacking movies share their room with the recordings of the ghosts */
void cup_files_load(void) { if (!movie_tables_in) { file_load(shared_room, "vlctable/data"); movie_tables_in = 1; } }
/* what stays in memory all the time. The room to load things into begins after it, over the pictures, which are sent off at once */
void common_load(void) {
    u8 *at = load_room;
    file_load(at, "common/common.dat");
    models = model_prepare((Model *)next_part(&at));
    big_letters_set((Model *)next_part(&at));
    dial_set((Model *)next_part(&at));
    car_models_prepare(next_part(&at));
    load_room = at;
    images_load((const u32 *)(at + 4));
}
#endif
void *track_load(const char *file, s32 track, s32 kind) {
    char name[40]; u8 *at;
    loading_show();
    sprintf(name, "%s/IMAGES", file); file_load(load_room, name); images_load((const u32 *)load_room);
    at = load_room;
    sprintf(name, "%s/MODELS", file); file_load(at, name);
    ground_map = (const GroundMap *)model_prepare((Model *)next_part(&at));
    ground_squares = squares_prepare((u32 *)next_part(&at));
    track_path = (const TrackPath *)next_part(&at);
    ground_trees = trees_prepare((u32 *)next_part(&at));
    ground_places = places_prepare((u32 *)next_part(&at));
    guides = (Guides *)next_part(&at);
    replay_cameras_load((ReplayCameras *)next_part(&at), track_path);
    ground_flares = flares_prepare((u32 *)next_part(&at));
    track_extra = at;
    while (*(const s32 *)at) next_part(&at);
#ifdef GP_R
    recordings_place(at, (s32)(room_end() - at), (u32)kind);              /* what is left after the track */
#else
    if (recordings_place(shared_room, 0x10000, (u32)kind)) movie_tables_in = 0;
#endif
    body_time_step = STEP_TIME; storm_length = TIME(30); scroll_x = 0; scroll_z = 0;
    sprintf(name, "%s/ENGINE", file); track_engine_load(name);
    guides_prepare(); levels_from_track();
    switch (kind) {
    case 1: memory_copy(best_splits, race_records[track].splits, 40); best_lap = race_records[track].lap.time; break;
    case 2: memory_copy(best_splits, time_records[track].splits, 40); best_lap = time_records[track].lap.time; break;
    case 3: best_lap = free_run_records[track][0].time; break;
    }
    loading_hide();
    return at;
}
/* How well the opponents drive comes with the track: four numbers (gap, power, cornering, wait for an item) for each of the five levels, after the guides */
void levels_from_track(void) {
    const u8 *from = (const u8 *)guides + 20; u8 *to = level_settings.gap;
    for (int number = 0; number < 4; number++) for (int level = 0; level < 5; level++) to[number * 5 + level] = from[number * 8 + level];
}

/* ---- the little wheel that turns while the game loads, drawn at every picture of the screen ---- */
void loading_set(s32 x, s32 y) {
    loading_state.packet[0] = 0x05ffffff; loading_state.packet[1] = 0xe100021e; loading_state.packet[2] = 0x64808080;
    loading_state.packet[3] = (u32)y << 16 | (x & 0xffff); loading_state.packet[5] = 32 << 16 | 32;
}
void loading_step(void) {
    loading_state.packet[4] = (((u32)loading_state.step + 500) << 6 | 50) << 16 | 0x60e0;
    packets_send(loading_state.packet);
    if (++loading_state.step >= TURNING) loading_state.step = 0;
}
void loading_show(void) {
    if (is_screen_fine() || loading_state.shown) return;
    screen_both_draw();
    loading_state.step = 0; loading_state.shown = 1;
    loading_state.before = picture_call(KEEP(loading_step, 0x800430c0));
}
void loading_hide(void) { if (loading_state.shown) { loading_state.shown = 0; picture_call(loading_state.before); } }
