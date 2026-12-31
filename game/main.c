/* The game from start to end. */
#include "game.h"
enum { MENU_MUSIC = 5, WAIT_MUSIC = 19 };

/* a picture alone on the screen, in both halves */
void picture_show(const Picture *p) {
    DrawArea a;
    area_start(&a, 1, 0, screen_box); screen_timing(1, 0);
    for (int half = 0; half < 2; half++) {
        packets_start(packet_room[half]); area_order_start(&a); area_use(&a);
        picture_draw(0, 0, p); drawing_wait(); screen_swap(); area_send(&a);
    }
    screen_finish();
}
void picture_file_show(const u32 *file) { Picture p; picture_load(file); picture_place(file, &p); picture_show(&p); }
#ifndef GP_R                                /* there: game/r/main.c */
/* the first picture is packed into the program, in the room that the pool of small things uses later */
void maker_show(void) { run_unpack((u8 *)video_room, pool->space); screens_make(2); picture_file_show((const u32 *)video_room); screens_make_normal(); }
void polys_load(void) { file_load_plain(load_room, "common/polys.run"); run_unpack((u8 *)video_room, load_room); }
void polys_show(void) { picture_file_show((const u32 *)video_room); }
#endif

void save_start(void) {
    mem_fill(&save_magic, 0, 0xdc8);
    save_magic = 0x3247544d;                                                 /* "MTG2" */
    memory_copy(time_records, first_time_records, sizeof time_records); memory_copy(race_records, first_race_records, sizeof race_records);
    memory_copy(free_run_records, first_free_run_records, 720);
    settings_reset(1);
}
#ifndef GP_R
static void game_start(void) {
    mem_fill(big_room, 0, (s32)((u8 *)free_room - big_room));
    interrupts_start(); disc_start();
    music_find(); file_list_load("MTGPX2.DAT");
    load_room = free_room;
    opening_find(); cup_movies_find(); ending_find();
    picture_start(); screen_start(); pads_start(); loading_set(272, 192);
    maker_show();
    link_start("M2N0"); sounds_start(1);
    save_start(); card_start(card_name); save_read();
    pads_custom_start();
    polys_load(); polys_show(); common_load();
    sound_balance_set(5);
}
/* the opening or a demonstration, one after the other, and the title, until somebody presses start */
static void title_wait(void) {
    do {
        demo_turn = 1 - demo_turn;
        if ((demo_turn == 1 ? opening_run() : demo_run()) < 0) break;
    } while (title_run() >= 0);
    menu_files_load();
}
void game_run(void) {
    game_start();
    title_wait();
    for (;;) {
        s32 chosen;
        music_play(MENU_MUSIC);
        chosen = main_menu_run();
        if (chosen < 0) { title_wait(); continue; }
        if (chosen > 0 && chosen < 7) music_play(WAIT_MUSIC);
        switch (chosen) {
        case 0: championship_run(); break;
        case 1: single_race_run(); break;
        case 2: time_attack_run(); break;
        case 3: free_run_run(); break;
        case 4: battle_run(); break;
        case 5: theater_run(); break;
        case 6: options_run(); break;
        case 7: goodies_run(); break;
        }
    }
}
#endif
