/* Grand Prix R: loading. Two cars, one track, and no movies. */
#include "game.h"
enum { FORMULA = 9 };
static u8 *next_part(u8 **at) { s32 size = *(s32 *)*at; u8 *part = *at + 4; *at = part + size; return part; }

void car_models_prepare(u8 *at) { for (int i = 0; i < 2; i++) car_models[FORMULA + i][0] = model_prepare((Model *)next_part(&at)); }
/* both cars have the same sounds */
void vehicle_load(s32 vehicle) {
    (void)vehicle;
    if (vehicle_loaded == FORMULA) return;
    loading_show(); vehicle_sounds_load(FORMULA, big_room); loading_hide();
    vehicle_loaded = FORMULA;
}
void common_load(void) {
    u8 *at = load_room;
    file_load(at, "common/common_R.dat");
    big_letters_set((Model *)next_part(&at));
    car_models_prepare(next_part(&at));
    load_room = at;
    images_load((const u32 *)(at + 4));
}
void car_images_load(void) { file_load(load_room, "common/R_cars.tex"); images_load((const u32 *)load_room); }
/* the first picture, shown while the rest is loaded */
void polys_load(void) {
    file_load_plain(video_room, "title/data.R"); run_unpack(load_room, (const u8 *)video_room);
    screens_make(11); picture_file_show((const u32 *)load_room);
}
/* An empty screen, in both halves */
void screens_clear(void) {
    DrawArea a;
    area_start(&a, 1, 0, screen_box); screen_timing(1, 0);
    for (int half = 0; half < 2; half++) {
        packets_start(packet_room[half]); area_order_start(&a); area_use(&a); area_clear(0);
        drawing_wait(); screen_swap(); area_send(&a);
    }
    screen_finish(); screens_make_normal(); screen_swap();
}
