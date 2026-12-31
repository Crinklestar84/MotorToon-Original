/* Tank Combat: the battle, and the tools its makers left in: a view of a tank, tests, the field editor and the memory card. */
#include "tank.h"
/* everything off the field, and two new tanks */
void field_clear(void) {
    game_flags = 0; unused_ab0 = 0;
    actors_begin();
    texts = list_new(); firsts = list_new(); seconds = list_new(); flying = list_new(); mines_first = list_new(); mines_second = list_new(); walls = list_new(); extras = list_new(); letters = list_new();
    lights_colours(&lights_kept);
    game_state = S_PLAY;
    matrix_turn(&light_turn, &lights);
    fog_colour(255, 255, 255); light_back(96, 96, 96); fog_near(1250, 1250); fog_far(16000, 16000);
    map_far = 26000; unused_a74 = 0; unused_a7c = 0;
    view_offsets[0][0] = -400; view_offsets[0][1] = 0; view_offsets[0][2] = 2000;
    view_places[0][0] = 0; view_places[0][1] = 0; view_places[0][2] = 0;
    view_turns[0].x = 0; view_turns[0].y = 0; view_turns[0].z = 0;
    sounds_none();
    tank_one = actor_new(&tank_kinds[0], firsts); tank_two = actor_new(&tank_kinds[1], seconds);
    s32 swap = !alone && is_second;
    tank_one->which = (s16)(swap ? tank_second : tank_first); tank_two->which = (s16)(swap ? tank_first : tank_second);
    tank_one->turn.y = 0; tank_two->turn.y = 0x800;
    tank_one->flags &= ~(u32)A_SECOND; tank_two->flags |= A_SECOND;
    tank_one->power = 100; tank_two->power = 100;
    tank_one->shots_most = (s16)shots_start; tank_two->shots_most = (s16)shots_start;
    tank_one->strength = tank_two->strength = (s16)((speed_level + 2) << 7);
}
/* the buildings of a stage; five sets of pictures take turns */
void field_build(void) {
    u32 *art = (u32 *)(void *)field_art, size = *art++;
    for (s16 i = 0; i < stage % 5; i++) { art = (u32 *)(void *)((u8 *)art + size); size = *art++; }
    ImageFile *f = (ImageFile *)(void *)art; ImagePart *dots = (ImagePart *)(void *)((u32 *)(void *)&f->first + f->first.size / 4);
    f->first.at.x = 0x100; f->first.at.y = 0x1eb; dots->at.x = 0x280; dots->at.y = 0x100;
    chip_wait(0); image_file_send(f); chip_wait(0);
    for (s32 z = 0; z < 16; z++) for (s32 x = 0; x < 16; x++) {
        s32 what = fields[stage][z][x] & 0x7f;
        if (!what) continue;
        const Kind *k = square_things[what]; Vertex at = { (s16)(x * 1024 - 0x1e00), k->y, (s16)(z * 1024 - 0x1e00), 0 };
        actor_new_at(&at, k, k->flags & A_EXTRA ? extras : walls);
    }
}
void play_begin(void) {
    lives_second = stage_first + 1;
    if (!alone) lives_first = lives_second;
    field_clear();
    tank_one->stock = tank_two->stock = stock_start ? stock_start : 10000;
    field_build();
    aim_heights[0] = 20; aim_heights[1] = 20;
    state_time = 180;
    music_play(&musics[0]);
    started = 0;
    game_flags |= F_NO_CLEAR;
}
void play_step(void) {
    picture_ready(); picture_lists();
    u32 now = linked ? (u16)pads_new | pads_new >> 16 : (u16)pads_new;
    if (!started) {
        static const Vertex at = { 0, 128, 0x400, 1 }, upright = { 0x400, 0, 0, 0 };
        started = 1; sound_a = 0; letters_fly("READY GO", &at, &upright, 60);
    }
    if (now & P_START) game_state = S_QUIT_BEGIN;
    light_turn.y = 128;
    actors_step(texts); actors_step(firsts);
    if (alone) computer_plan(1, tank_two);
    actors_step(seconds);
    tank_after(tank_one); tank_after(tank_two);
    actors_step(walls); actors_step(extras); actors_step(letters); actors_step(flying); actors_step(mines_first); actors_step(mines_second);
    camera_set(0);
    actors_draw(walls); actors_draw(flying); actors_draw(extras); actors_draw(firsts); actors_draw(seconds);
    actors_draw(is_second ? mines_second : mines_first);                /* one's own only */
    map_draw(); sky_draw(0);
    if (lives_first <= 0 || lives_second <= 0) { if ((s16)--state_time < 0) game_state = S_RESULT_BEGIN; }
    lives_draw();
    line_draw(0xe0, 160, 0x120, 160); line_draw(0x160, 160, 0x1a0, 160); line_draw(320, 0x70, 320, 0x90); line_draw(320, 0xb0, 320, 0xd0);
    chance_step();
    lists_meet(walls, flying); lists_meet(walls, firsts); lists_meet(walls, seconds);
    lists_meet(mines_first, flying); lists_meet(mines_second, flying); lists_meet(flying, flying);
    if (!tank_one->out) { lists_meet(firsts, flying); lists_meet(firsts, mines_first); lists_meet(firsts, mines_second); lists_meet(firsts, extras); }
    if (!tank_two->out) { lists_meet(seconds, flying); lists_meet(seconds, mines_first); lists_meet(seconds, mines_second); lists_meet(seconds, extras); }
    picture_end();
}

/* ---- left in by the makers ---- */
void view_begin(void) { field_clear(); game_state = S_VIEW; tank_one = actor_new(&tank_kinds[0], firsts); aim_heights[0] = 20; aim_heights[1] = 20; }
void view_step(void) {
    picture_begin(); background_set(80, 60, 80);
    actors_step(firsts); camera_set(0); map_draw();
    view_turns[0].z = (s16)showing_turn; map_draw();
    chance_step(); picture_end();
}
void test_begin(void) { field_clear(); game_state = S_TEST; }
void mark_draw(s16 x, s16 y) { bar_draw(0x808080, x, y, 4, 2); }
static s32 around(s32 v, s32 count) { return v < 0 ? count - 1 : v >= count ? 0 : v; }
static void test_model(s32 x, s32 which) {
    view_offsets[0][0] = x; view_offsets[0][1] = 0; view_offsets[0][2] = 2000;
    camera_set(0); view_turn_y(0); view_turn_x(0); view_turn_z(0); model_add(&models[which]);
}
void test_step(void) {
    static const s16 at[2] = { 320, 200 };
    picture_begin(); background_set(96, 96, 128);
    small_text_draw(state_names[test_state], 200, 84, 8, 8);
    split &= 1; tank_kinds[0].picture = tank_first; tank_kinds[1].picture = tank_second;
    mark_draw(20, (s16)(test_row * 8 + 60));
    if (pads_new & P_LEFT) --*test_rows[test_row][0];
    if (pads_new & P_RIGHT) ++*test_rows[test_row][0];
    if (pads_new & P_UP) test_row--;
    if (pads_new & P_DOWN) test_row++;
    if (pads_new & 0x80) sound_a = test_sound;
    if (pads_new & 0x20) music_play(&musics[test_music]);
    if (pads_new & 0x10) music_stop();
    test_row = (s16)around(test_row, 14);
    if (pads_new & P_START) { if (test_state == S_EDIT_BEGIN) view_turns[0].x = 0x400; game_state = test_state; }
    if (tank_first < 0) tank_first = 4;
    if (tank_second < 0) tank_second = 4;
    if (tank_first > 60) tank_first = 0;
    if (tank_second > 4) tank_second = 0;
    sky &= 1; alone &= 1; test_menu = around(test_menu, 15);
    if (pads & 8) test_turn = (u16)(test_turn + 16);
    if (pads & 4) test_turn = (u16)(test_turn - 16);
    view_places[0][0] = 0; view_places[0][1] = 0; view_places[0][2] = 0;
    view_turns[0].x = 0; view_turns[0].z = 0; view_turns[0].y = (s16)(test_turn & 0xfff);
    test_model(-400, tank_first); test_model(400, tank_second);
    if (alone) tank_second = stage % 5;
    sprite_standing(at, &pictures[test_picture], 200, 64, 0);
    map_draw(); chance_step(); picture_end();
}
void edit_begin(void) {
    stage = 0;
    Vertex turn = view_turns[0]; s32 place[3], offset[3];
    for (int i = 0; i < 3; i++) { place[i] = view_places[0][i]; offset[i] = (s16)view_offsets[0][i]; }
    field_clear();
    state_time = 1200; game_state = S_EDIT;
    view_turns[0].x = turn.x; view_turns[0].y = turn.y; view_turns[0].z = turn.z;
    for (int i = 0; i < 3; i++) { view_places[0][i] = place[i]; view_offsets[0][i] = offset[i]; }
    Actor *mark = actor_new(&edit_mark_kind, texts);
    mark->picture = (s16)square_things[1]->picture; mark->shape = (s16)square_things[1]->shape;
    field_build();
    game_flags = 0;
}
void edit_step(void) {
    black_picture();
    actors_step(texts); camera_set(0);
    actors_draw(texts); actors_draw(walls); actors_draw(extras);
    sky_draw(0); map_draw(); chance_step(); picture_end();
}
/* the mark in the editor: moves over the field and puts things down */
void edit_mark_step(Actor *a) {
    s32 *place = view_places[0]; u16 held = (u16)(pads >> 16), now = (u16)pads_new; u16 (*field)[16] = fields[stage];
    view_offsets[0][0] = -512; view_offsets[0][1] = 512;
    if (held & 8) view_offsets[0][2] += 64;
    if (held & 2) view_offsets[0][2] -= 64;
    if (held & 4) view_turns[0].x = (s16)(view_turns[0].x + 16);
    if (held & 1) view_turns[0].x = (s16)(view_turns[0].x - 16);
    if (now & P_LEFT) place[0] -= 1024;
    if (now & P_RIGHT) place[0] += 1024;
    if (now & P_UP) place[2] += 1024;
    if (now & P_DOWN) place[2] -= 1024;
    for (int i = 0; i < 3; i += 2) { if (place[i] > 0x1c00) place[i] = 0x1c00; if (place[i] < -0x2000) place[i] = -0x2000; }
    a->at.x = (s16)(-place[0] - 512); a->at.z = (s16)(-place[2] - 512);
    s32 x = (a->at.x + 0x2000) / 1024, z = (a->at.z + 0x2000) / 1024;
    if (now & 0x10) edit_kind++;
    if (now & 0x40) edit_kind--;
    edit_kind = (s16)around(edit_kind, 19);
    s16 kind = square_kinds[stage % 5][edit_kind];
    if (now & 0x80) { u16 was = field[z][x]; field[z][x] = (u16)((was & 0x80) + (was & 0x7f ? 0 : kind + 1)); game_state = S_EDIT_BEGIN; }
    if (now & 0x20) { game_state = S_EDIT_BEGIN; field[z][x] ^= 0x80; }
    if (now & 8) { if (++stage > 14) stage = 0; game_state = S_EDIT_BEGIN; }
    if (now & P_START) { s32 f = file_open("sim:MAP.DAT", 0x203); file_write(f, tank_data, 256); file_write(f, fields, 0x1e00); file_close(f); }
    if (pictures_shown & 3) { const Kind *k = square_things[kind + 1]; a->picture = (s16)k->picture; a->shape = (s16)k->shape; a->colour = k->colour; } else a->picture = -1;
}

/* ---- the memory card, for fields made with the editor ---- */
enum { DONE, FAILED, LATE, NEW };                                        /* what a card answers */
static s32 answer_wait(const s32 e[4]) { for (;;) for (s32 i = 0; i < 4; i++) if (event_test(e[i]) == 1) return i; }
s32 card_answer(void) { const s32 e[4] = { card_event_0, card_event_1, card_event_2, card_event_3 }; return answer_wait(e); }
void card_answers_drop(void) { event_test(card_event_0); event_test(card_event_1); event_test(card_event_2); event_test(card_event_3); }
void card_ends_drop(void) { for (int i = 0; i < 4; i++) event_test(card_ends[i]); }
s32 card_end(void) { return answer_wait(card_ends); }
/* the names on a card that begin with `name`; returns how many */
s32 card_list(const char *name, CardFile *to) {
    char path[256]; s32 count = 0;
    text_add(text_copy(path, name), "*");
    if (file_first(path, to) != to) return 0;
    do { count++; to++; } while (file_next(to) == to);
    return count;
}
/* whether there is a card that can be used; a new one is prepared */
static s32 card_ready(void) {
    card_info(0);
    s32 v = card_answer();
    if (v == FAILED || v == LATE) return 0;
    if (v == NEW) { card_ends_drop(); card_clear(0); card_end(); }
    card_answers_drop(); card_load(0);
    return card_answer() != NEW || card_format("bu00:") == 1;
}
void card_begin(void) {
    game_state = S_CARD;
    card_info(0);
    s32 v = card_answer();
    if (v != FAILED && v != LATE) {
        if (v == NEW) { card_ends_drop(); card_clear(0); card_end(); }
        card_answers_drop(); card_load(0);
        if (card_answer() == NEW && card_format("bu00:") != 1) return;
    }
    card_files = (s16)card_list("bu00:", card_names); game_flags = 0;
}
void card_step(void) {
    black_picture();
    if (pads_new & P_UP) card_row--;
    if (pads_new & P_DOWN) card_row++;
    if (pads_new & P_LEFT) card_which--;
    if (pads_new & P_RIGHT) card_which++;
    card_row &= 1; card_which &= 7;
    bar_draw(0x808080, 20, (s16)(card_row * 8 | 0x34), 4, 2);
    if (pads_new & P_START) { if (card_row == 0) { fields_save(card_which); game_state = S_CARD_BEGIN; } if (card_row == 1) fields_load(card_which); }
    map_draw(); chance_step(); picture_end();
}
static void card_name(char *to, s32 which) { text_copy(to, "bu00:MAP"); to[8] = which + 1 >= 10 ? '1' : '0'; to[9] = (char)((which + 1) % 10 + '0'); to[10] = 0; }
void fields_save(s32 which) {
    char name[16]; s32 f;
    if (!card_ready()) return;
    card_name(name, which);
    file_close(file_open(name, 0x10200));                                /* makes a file of one block */
    if ((f = file_open(name, 2)) != -1) { file_write(f, fields, 0x1e00); file_write(f, tank_data, 256); file_close(f); }
}
/* as in the original, only five fields come back, and what follows them is taken for the tanks' numbers */
void fields_load(s32 which) {
    char name[16]; u8 data[0xb00]; s32 f;
    card_name(name, which);
    if ((f = file_open(name, 1)) == -1) return;
    file_read(f, data, 0xb00);
    for (int i = 0; i < 5; i++) bytes_copy(fields[i], data + i * 512, 512);
    bytes_copy(tank_data, data + 5 * 512, 256);
    file_close(f);
}
void bytes_copy(void *to, const void *from, s32 count) { u8 *t = to; const u8 *f = from; while (count-- > 0) *t++ = *f++; }
