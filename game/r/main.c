/* Grand Prix R from start to end. */
#include "game.h"
enum { MENU_MUSIC = 5, WAIT_MUSIC = 19 };

static void game_start(void) {
    mem_fill(big_room, 0, (s32)((u8 *)free_room - big_room));
    interrupts_start(); disc_start();
    music_find(); file_list_load("MTGPX2.DAT");
    load_room = free_room;
    picture_start(); screen_start(); pads_start(); loading_set(272, 192);
    polys_load();
    sounds_start(1);
    save_start(); card_start(card_name); save_read();
    pads_custom_start();
    common_load(); sound_balance_set(5); screens_clear(); car_images_load();
}
void game_run(void) {
    game_start();
    for (;;) {
        while (demo_run() >= 0) { }
        menu_files_load();
        for (;;) {
            s32 chosen;
            music_play(MENU_MUSIC);
            chosen = main_menu_run();
            if (chosen < 0) break;                                    /* nobody chose anything: the demonstration again */
            switch (chosen) {
            case 0: championship_run(); break;                        /* 0, 1 and 4 are not in its menu */
            case 1: single_race_run(); break;
            case 2: time_attack_run(); break;
            case 3: free_run_run(); break;
            case 4: music_play(WAIT_MUSIC); battle_run(); break;
            case 5: music_play(WAIT_MUSIC); theater_run(); break;
            case 6: music_play(WAIT_MUSIC); options_run(); break;
            default: program_start("SCUS_943.55"); break;             /* back to the main game */
            }
        }
    }
}
