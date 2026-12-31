/* The Goodies menu: what the player has won, and the way to the bonus games. */
#include <stdio.h>
#include "game.h"
#include "callback.h"
enum { CARS, TRACKS, TANK, SUBMARINE, GRAND_PRIX_R, GOODIES };
static int is_won(s32 what) { return what == CARS ? secret_vehicles != 0 : what == TRACKS ? open_tracks >= 6 : goodies[what - TANK] != 0; }
/* ---- the menu ---- */
static void names_choose(void) {
    static const char *const name[GOODIES] = { "Extra Characters", "Additional Tracks", "Tank Combat", "Submarine X", "Motor Toon GP` R" };
    for (int i = 0; i < GOODIES; i++) goodies_items[1 + i].text = is_won(i) ? name[i] : hidden_text;
}
void goodies_draw(Menu *m) {
    s32 what = m->items[m->chosen].result, shown;
    if (m->card_asked) { char t[24]; text_style(0); set_shade(menu_colours.normal); text_move(240, 208); sprintf(t, "%04x\n", (unsigned)m->card_asked); text_draw(t); }
    shown = what < 0 ? -1 : what < GOODIES && is_won(what) ? what + 1 : 0;
    if (shown >= 0) picture_draw(170, 60, &track_pictures[shown]);
    menu_draw(m);
}
/* With Select held, L1 R1 L2 R2 together make a digit; four digits are a code */
s32 goodies_step(Menu *m, u32 first, u32 second) {
    if (first & 0x100) {
        u32 held = pad_held(menu_port), v = (u32)m->card_asked << 4;
        v |= (held & PAD_R1 ? 1u : 0) | (held & PAD_R2 ? 2u : 0) | (held & PAD_L1 ? 4u : 0) | (held & PAD_L2 ? 8u : 0);
        m->card_asked = (s32)(v & 0xffff);
        if (m->card_asked == 0x6563) secret_vehicles = 1;
        else if (m->card_asked == 0x6174) tracks_open_all();
        else if (m->card_asked == 0x7463) goodies[0] = 1;
        else if (m->card_asked == 0x7378) goodies[1] = 1;
        else if (m->card_asked == 0x3630) goodies[2] = 1;
    }
    names_choose();
    return menu_step(m, first, second);
}
void tracks_open_all(void) { open_tracks = 10; }
static s32 goodies_choose(void) { goodies_menu.card_asked = 0; return menu_run(MENU_ONE, &goodies_menu, (MenuStep)goodies_step, (MenuDraw)goodies_draw); }
static void pictures_load(void) {
    u8 *p = load_room;
    loading_show(); file_load(p, "goodies/data");
    for (int i = 0; i < 7; i++) { u32 size = *(const u32 *)p; picture_load((const u32 *)(p + 4)); picture_place((const u32 *)(p + 4), &track_pictures[i]); p += 4 + size; }
    loading_hide();
}
static void game_start(const char *file, const char *name, const char *word) {
    char text[256]; s32 answer;
    sprintf(text, "Save Records and Settings before\nexecuting %s ?", name);
    answer = dialog_3("CONFIRM", text, "Save", "Discard", "Cancel", 2, -1);
    if (answer == 2 || (answer == 0 && card_save(0, 0) < 0)) return;
    if (word && link_state() == LINK_ON) { link_say(word); for (int i = 0; i < 10; i++) wait_picture(); }
    sprintf(text, "Executing '%s'...", name); dialog_show(0, text, 0);
    program_start(file);
}
void goodies_run(void) {
    s32 what;
    pictures_load(); music_play(22); goodies_menu.chosen = 7;
    while ((what = goodies_choose()) >= 0) {
        if (what >= GOODIES || !is_won(what)) continue;
        if (what == TANK) game_start("TANK\\TANK.EXE", "Tank Combat", "STANK");
        else if (what == SUBMARINE) game_start("SUB\\SUB.EXE", "Submarine-X", "SSUBX");
        else if (what == GRAND_PRIX_R) game_start("R.EXE", "Motor Toon GP` R", 0);
    }
    menu_files_load();
}
