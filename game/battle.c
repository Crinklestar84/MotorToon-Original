/* The battle of two players on two consoles joined by a link cable. */
#include <stdio.h>
#include "game.h"
#define COLOURS (&menu_colours)
static u32 wave(void) { return colour_wave(COLOURS->wave_a, COLOURS->wave_b); }

/* ---- the rules ---- */
enum { BATTLE_ITEMS = 10, BATTLE_BOOST, BATTLE_STYLE, BATTLE_LENGTH };          /* the options, by their `result` */
static const char *const off_on[2] = { "OFF", "ON" }, *const boosts[3] = { "None", "Low", "High" }, *const styles[2] = { "Normal Game", "Scratch Game" };
/* The value an option changes, and its limits */
static u8 *option_value(s32 option, s32 *least, s32 *most) {
    BattleSettings *b = &battle_settings;
    *least = 0;
    switch (option) {
    case BATTLE_ITEMS: *most = 1; return &b->items;
    case BATTLE_BOOST: *most = 2; return &b->boost;
    case BATTLE_STYLE: *most = 1; return &b->by_points;
    case BATTLE_LENGTH: *least = 2; if (b->by_points == 0) { *most = 20; return &b->laps; } if (b->by_points == 1) { *most = 30; return &b->points; }
    }
    return 0;
}
static u8 *chosen_value(const Menu *m, s32 *least, s32 *most) { return option_value(m->items[m->chosen].result, least, most); }
void battle_option_get(Menu *m) { s32 least, most; u8 *v = chosen_value(m, &least, &most); if (v) m->card_asked = *v; }      /* the value from before, for Cancel */
void battle_option_set(Menu *m) { s32 least, most; u8 *v = chosen_value(m, &least, &most); if (v) *v = (u8)m->card_asked; }
void battle_option_less(Menu *m) { s32 least, most; u8 *v = chosen_value(m, &least, &most); if (v && *v > least) --*v; }
void battle_option_more(Menu *m) { s32 least, most; u8 *v = chosen_value(m, &least, &most); if (v && *v < most) ++*v; }
void battle_options_draw(Menu *m) {
    const BattleSettings *b = &battle_settings;
    if (b->by_points == 0) m->items[m->count - 3].text = laps_word; else if (b->by_points == 1) m->items[m->count - 3].text = points_word;
    menu_draw(m);
    matrix_use(0); text_style(0);
    for (s32 i = 0; i < m->count; i++) {
        const MenuItem *item = &m->items[i]; s32 least, most, left = 11, right = 11; const char *word = ""; char number[12], words[32]; u32 colour = m->colours->normal; const u8 *v;
        if (item->result < BATTLE_ITEMS) continue;
        if (m->state == MENU_CHOSEN) {                                 /* being changed: with arrows where it can go */
            colour = m->colours->off;
            if (i == m->chosen) {
                colour = colour_wave(m->colours->wave_a, m->colours->wave_b); v = option_value(item->result, &least, &most);
                if (v && *v > least) left = 23;
                if (v && *v < most) right = 22;
            }
        }
        set_shade(colour);
        switch (item->result) {
        case BATTLE_ITEMS: word = off_on[b->items]; break;
        case BATTLE_BOOST: word = boosts[b->boost]; break;
        case BATTLE_STYLE: word = styles[b->by_points]; break;
        case BATTLE_LENGTH: sprintf(number, "%d", b->by_points ? b->points : b->laps); word = number; break;
        }
        sprintf(words, "%c %s %c", left, word, right); text_centred(240, item->y, words);
    }
}
s32 battle_options_step(Menu *m, u32 first, u32 second) {
    u32 pressed = first | second;
    if (m->state == MENU_OPEN) {
        menu_step(m, first, second);
        if (m->state == MENU_CANCELLED) return -1;
        if (m->state == MENU_CHOSEN) { if (m->items[m->chosen].result < BATTLE_ITEMS) return 0; battle_option_get(m); }
        return 1;
    }
    if (pressed & PAD_LEFT) battle_option_less(m);
    else if (pressed & PAD_RIGHT) battle_option_more(m);
    else if (pressed & PAD_OK) m->state = MENU_OPEN;
    else if (pressed & PAD_CANCEL) { battle_option_set(m); m->state = MENU_OPEN; }
    return 1;
}
void battle_options_run(void) { battle_options_menu.chosen = 5; menu_run(MENU_LINKED, &battle_options_menu, (MenuStep)battle_options_step, (MenuDraw)battle_options_draw); }

/* ---- finding the other console ---- */
/* They send each other words of up to 5 letters. The bonus games ask in the same way, and are started then */
enum { NO_CABLE = -2, CABLE_FOUND, WAITING, OTHER_FOUND, CONNECTED };
s32 words_equal(const u8 *a, const u8 *b) { for (int i = 0; i < 6; i++) if (a[i] != b[i]) return 0; return 1; }
static int is_word(const u8 *a, const char *b) { return words_equal(a, (const u8 *)b); }
s32 connect_step(Connecting *c, u32 first, u32 second) {
    u8 word[8]; (void)second;
    if (c->step == NO_CABLE) {
        s32 link = link_state();
        if (link == LINK_ON) c->step = CABLE_FOUND;
        if (link == LINK_LOST || link == LINK_FAILED) return -2;
    } else {
        if (link_state() != LINK_ON) return -2;
        if (c->step == CABLE_FOUND) { link_say("VS_01"); c->step = WAITING; }
        else if (link_hear(word)) {
            do {
                if (is_word(word, "STANK")) program_start("TANK\\TANK.EXE");
                if (is_word(word, "SSUBX")) program_start("SUB\\SUB.EXE");
                if (is_word(word, "VS_01")) c->step = OTHER_FOUND;
                if (is_word(word, "VS_02")) c->step = WAITING;                         /* gave up */
                if (is_word(word, "VS_03")) { if (c->step == OTHER_FOUND || c->step == WAITING) link_say("VS_03"); c->step = CONNECTED; return 0; }
            } while (link_hear(word));
        } else {
            if (c->step == WAITING) c->first = 1;
            if (c->step == OTHER_FOUND) { c->step = CONNECTED; link_say("VS_03"); }
        }
    }
    return c->step <= WAITING && first & PAD_CANCEL ? -1 : 1;
}
void connect_draw(Connecting *c) {
    u32 colour = 0; const char *words = "";
    switch (c->step) {
    case NO_CABLE: colour = wave(); words = "Waiting for connection..."; break;
    case CABLE_FOUND: case WAITING: case OTHER_FOUND: colour = wave(); words = "Waiting for second player..."; break;
    case CONNECTED: colour = COLOURS->normal; words = "Connected."; break;
    }
    text_style(16); set_shade(colour); text_centred(160, 120, words);
    text_style(1); text_centred(160, 198, cancel_keys);
    menu_back_draw();
}
/* 1: this console leads, 0: the other one does, -1: cancelled, -2: no connection */
s32 battle_connect(void) {
    Connecting c = { NO_CABLE, 0 }; s32 what = menu_loop(MENU_ONE, &c, (MenuStep)connect_step, (MenuDraw)connect_draw);
    if (what < 0) { if (link_state() == LINK_ON) { wait_picture(); link_say("VS_02"); } return what; }
    if (link_state() != LINK_ON) return 0;
    wait_picture(); link_meet("VS_04");
    what = c.first; wait_picture();
    if ((s32)link_swap((u32)what) == what) { wait_picture(); what = link_draw_lots(); }          /* both think the same */
    return what;
}

/* ---- the battle ---- */
s32 battle_menu_run(s32 track, s32 mine, s32 theirs) {
    char who[48], rules[128]; const BattleSettings *b = &battle_settings; Menu *m = &battle_race_menu;
    sprintf(who, "%s vs %s", vehicle_names[mine], vehicle_names[theirs]);
    sprintf(rules, "Item %s / 2nd Car Boost %s / %s / %d %s", off_on[b->items], boosts[b->boost], styles[b->by_points], b->by_points ? b->points : b->laps, b->by_points ? "Points" : "Laps");
    m->chosen = 4; m->items[1].text = track_names[track]; m->items[2].text = who; m->items[3].text = rules;
    return menu_run(MENU_LINKED, m, 0, 0);
}
static void battle_car(Car *car, s32 number, s32 mine, s32 leads, s32 vehicle, s32 view) {
    car->player = (s8)(mine ? 0 : 1);
    car_start(car, number ? -500 : 500, -1500, vehicle, vehicle, number ? 0 : 1, 0, view);
    car->number = (s8)number; car->rank = (u8)(number ? leads ? 2 : 1 : leads ? 1 : 2); car->finished = 1;
}
/* Car 0 belongs to the console that leads, on both */
void battle_line_up(s32 leads, s32 mine, s32 theirs, const BattleSettings *b, s32 their_view) {
    cars_clear();
    battle_car(&cars[0], 0, leads != 0, leads, leads ? mine : theirs, leads ? missile_view_on : their_view);
    battle_car(&cars[1], 1, leads == 0, leads, leads ? theirs : mine, leads ? their_view : missile_view_on);
    cars[0].colours = 0; cars[1].colours = mine == theirs;
    camera_car = leads ? 0 : 1;
    items_on = b->items; handicap = b->boost; match_by_laps = b->by_points;
    if (b->by_points == 1) { laps_to_run = 100; points_to_win = b->points; } else laps_to_run = b->laps;
}
void battle_replay(s32 leads, s32 track, s32 mine, s32 theirs, const BattleSettings *b, s32 their_view) {
    do battle_line_up(leads, mine, theirs, b, their_view); while (race_loop(RACE_BATTLE, RUN_REPLAY_LINKED, track) == RAN_AGAIN);
}
void battle_menu(s32 leads, s32 track, s32 mine, s32 their_view) {
    s32 loaded = -1, raced = -1, raced_mine = -1, raced_theirs = -1, theirs, chosen; BattleSettings raced_by = { 0, 0, 0, 0, 0 };
    race_level = LEVEL_HARD; cars_tune();
    battle_settings.items = 1; battle_settings.boost = 2; battle_settings.by_points = 0; battle_settings.laps = 3; battle_settings.points = 3;
    music_play(MUSIC_RACE_MENU);
    for (;;) {
        battle_race_menu.items[8].enabled = raced >= 0 && raced == loaded;
        wait_picture(); theirs = (s32)link_swap((u32)mine); wait_picture();
        switch (battle_menu_run(track, mine, theirs)) {
        case 0:
            raced = track; raced_mine = mine;
            if (track != loaded) { loaded = track; track_load(track_files[track], track, RACE_BATTLE); }
            vehicle_load(mine);
            do battle_line_up(leads, mine, theirs, &battle_settings, their_view); while (race_loop(RACE_BATTLE, RUN_LINKED, track) == RAN_AGAIN);
            music_play(MUSIC_RACE_MENU); video_note(0, 0, 0, 0, 0);
            raced_theirs = theirs; raced_by = battle_settings; music_play(MUSIC_RACE_MENU); break;
        case 1: chosen = vehicle_choose_linked("TWO PLAYER BATTLE"); if (chosen >= 0) mine = chosen; break;
        case 2: chosen = track_choose_both_plain(leads, "TWO PLAYER BATTLE"); if (chosen >= 0) track = chosen; break;
        case 3: battle_options_run(); break;
        case 4: vehicle_load(raced_mine); battle_replay(leads, raced, raced_mine, raced_theirs, &raced_by, their_view); music_play(MUSIC_RACE_MENU); break;
        case -1: if (loaded >= 0) menu_files_load(); music_play(MUSIC_MENU); return;
        }
    }
}
/* Returns -1 when cancelled while waiting for the other player */
s32 battle_run(void) {
    s32 leads = battle_connect(), their_view, vehicle, track, more;
    if (leads == -1) return -1;
    if (leads != -2) {
        wait_picture(); secret_vehicles |= (u8)link_swap(secret_vehicles);                 /* what one player has, both can use */
        wait_picture(); more = (s32)link_swap(open_tracks); if (more > open_tracks) open_tracks = (u8)more;
        wait_picture(); their_view = (s32)link_swap(missile_view_on);
        while ((vehicle = vehicle_choose_linked("TWO PLAYER BATTLE")) >= 0)
            if ((track = track_choose_both(leads, "TWO PLAYER BATTLE")) >= 0) { battle_menu(leads, track, vehicle, their_view); break; }
        if (link_state() == LINK_ON) return 0;
    }
    dialog_1("ERROR", "Link Error.", "Ok", -1); link_restart(); return 0;
}
