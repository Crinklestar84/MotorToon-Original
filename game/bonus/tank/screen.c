/* Tank Combat: the start and end of every picture, where it is seen from, the sky, the small map and the things on the field. */
#include "tank.h"
/* loads two views for one side: one without height for the map, and that of the field */
void camera_set(s32 which) {
    const s32 *place = view_places[which]; const Vertex *turn = &view_turns[which]; Vertex v = { (s16)place[0], 0, (s16)place[2], 0 };
    view_reset(); view_turn_x(0xc00); view_turn_y(turn->y);
    view_get(&floor_view); for (int i = 0; i < 3; i++) floor_view.at[i] = 0;
    view_place(floor_view.at);
    point_seen(&v, floor_view.at); floor_view.at[2] += map_far;
    view_place(floor_view.at);
    view_reset(); view_turn_z(turn->z); view_turn_x(turn->x); view_turn_y(turn->y);
    view_get(&scene_view); for (int i = 0; i < 3; i++) scene_view.at[i] = view_offsets[which][i];
    view_place(scene_view.at);
    v.y = (s16)place[1];
    point_seen(&v, scene_view.at);
    view_place(scene_view.at);
}
/* only up and down: for the horizon */
void camera_set_level(s32 which) {
    const s32 *place = view_places[which]; const Vertex *turn = &view_turns[which]; Vertex v = { (s16)place[0], (s16)place[1], (s16)place[2], 0 };
    view_reset(); view_turn_z(turn->z); view_turn_x(turn->x);
    view_place(view_offsets[which]);
    point_seen(&v, behind_at); view_place(behind_at);
}
void sounds_none(void) { sound_a = -1; sound_b = -1; sound_c = -1; sound_d = -1; }
void picture_ready(void) {
    pads_read();
    side = screen_drawn(); side_again = side;
    packets_begin(packet_rooms[side]);
    sounds_none();
    game_flags &= ~(u32)F_NEW_WORDS;
}
void picture_lists(void) {
    packet_room_set(work_rooms[side]);
    order_clear_from(0, 0, &orders[side]);
    order_slots = orders[side].slots; screen_now = &screens[side];
    limits_field(order_slots + 2046);
}
void picture_begin(void) { picture_ready(); picture_lists(); }
void black_picture(void) { picture_begin(); background_set(0, 0, 0); }
/* only the field's window, or everything */
void limits_field(u32 *slot) { u32 *p = packet_room(3); p[0] = 0x02000000; p[1] = 0xe300c020; p[2] = 0xe404fe60; packet_add(slot, p); }
void limits_none(u32 *slot) { u32 *p = packet_room(3); p[0] = 0x02000000; p[1] = 0xe3000000; p[2] = 0xe4077e7f; packet_add(slot, p); }
void background_set(u8 r, u8 g, u8 b) { for (int i = 0; i < 2; i++) { screens[i].drawn.r = r; screens[i].drawn.g = g; screens[i].drawn.b = b; } }
static void sound_play(s16 voice, s16 which) {
    if (which < 0) return;
    const SoundTone *t = &sound_tones[which];
    voice_stop(voice); voice_play(voice, sound_bank, t->program, t->tone, t->note, 64, 100, 100);
}
static void frame_draw(void) {
    static const s16 at[6][2] = {{0x36, 0x46}, {0x24b, 0x46}, {0x36, 0x12a}, {0x24b, 0x12a}, {0x141, 0x136}, {0x21c, 0x18d}};
    for (int i = 0; i < 3; i++) sprite_plain(at[i], &pictures[43 + i], order_slots);
    sprite_flat(at[3], &pictures[46], 0, order_slots);
    sprite_lying(at[4], &pictures[42], order_slots);
    sprite_flat(at[5], &pictures[tank_one->shots_most == tank_one->shots ? 47 : 48], 0, order_slots + 2047);
    limits_none(order_slots + 2047);
}
void picture_end(void) {
    static const Box field = { 32, 48, 577, 272 };
    if (!(game_flags & F_NO_FRAME)) frame_draw();
    sound_play(0, sound_a); sound_play(1, sound_b); sound_play(2, sound_c); sound_play(3, sound_d);
    pictures_shown++;
    chip_wait(0);
    limits_field(order_slots);
    if (lines_passed() >= 254) { frame_wait(2); frames_long = 2; } else frame_wait(0);
    screen_swap();
    if (!(game_flags & F_NO_CLEAR)) area_clear(&field, screens[side].drawn.r, screens[side].drawn.g, screens[side].drawn.b);
    order_draw(&orders[side]);
}
void chance_step(void) { if (!linked) chance_next(); }
void map_line_draw(s16 x0, s32 y0, s16 x1, s32 y1) { line_draw(x0, y0, x1, y1); }
/* the edge of the field on the small map, seen from above */
void map_draw(void) {
    static const Vertex corners[4] = {{0x2000, 0, -0x2000, 0}, {-0x2000, 0, -0x2000, 0}, {0x2000, 0, 0x2000, 0}, {-0x2000, 0, 0x2000, 0}};
    static const u8 lines[4][2] = {{0, 1}, {1, 3}, {3, 2}, {2, 0}}; u32 at[4], *p;
    view_set(&floor_view);
    view_centre(320, 430);
    project_triangle(&corners[0], &corners[1], &corners[2]); for (int i = 0; i < 3; i++) at[i] = projected_xy(i);
    project_corner(&corners[3]); at[3] = projected_xy(2);
    view_centre(320, 160);
    for (int i = 0; i < 4; i++) { u32 a = at[lines[i][0]], b = at[lines[i][1]]; map_line_draw((s16)a, (s16)(a >> 16), (s16)b, (s16)(b >> 16)); }
    p = packet_room(6); p[0] = 0x05000000; p[1] = 0x28505050; p[2] = 0x015400dc; p[3] = 0x015401a4; p[4] = 0x01c000dc; p[5] = 0x01c001a4; packet_add(order_slots + 1, p);
    p = packet_room(3); p[0] = 0x02000000; p[1] = 0xe30550dc; p[2] = 0xe406fda3; packet_add(order_slots + 1, p);
    view_set(&scene_view);
}
/* a square on the map, around the current place */
void map_square_draw(u32 colour, s16 size) {
    u32 *p = packet_room(6); s16 less = (s16)-size; Vertex a = { less, 0, less, 0 }, b = { size, 0, less, 0 }, c = { less, 0, size, 0 }, d = { size, 0, size, 0 };
    view_centre(320, 430);
    p[0] = 0x05000000; p[1] = colour | 0x28000000;
    project_corner(&d); p[5] = projected_xy(2);
    project_triangle(&a, &b, &c); for (int i = 0; i < 3; i++) p[2 + i] = projected_xy(i);
    packet_add(order_slots + 1, p);
    view_centre(320, 160);
}
static void sky_line(s32 y, u32 colour) { u32 *p = packet_room(4); p[0] = 0x03000000; p[1] = colour; p[2] = (u32)y << 16; p[3] = ((u32)y << 16) + 640; packet_add(order_slots + 2045, p); }
static void sky_shade(s32 top, s32 bottom, u32 above, u32 below) {
    u32 *p = packet_room(9);
    p[0] = 0x08000000; p[1] = above + 0x38000000; p[2] = (u32)top << 16; p[3] = above; p[4] = ((u32)top << 16) + 639;
    p[5] = below; p[6] = (u32)bottom << 16; p[7] = below; p[8] = ((u32)bottom << 16) + 639;
    packet_add(order_slots + 2045, p);
}
/* the sky and the ground; also the flash when this side's tank has been hit */
void sky_draw(s32 which) {
    static const u32 mask[10] = { 0x09000000, 0x2c808080, 0, 0x7ad00000, 0x10000, 0x1a0001, 0x10000, 0x100, 0x10001, 0x101 };
    if (sky == 2) { for (s32 i = 0; i < 120; i++) sky_line(i, (u32)(i << 8) + 0x40ff6000); for (s32 i = 0; i < 120; i++) sky_line(i + 120, 0x40ffff00 - (u32)(i << 8)); }
    if (sky == 1) { sky_shade(0, 160 / (split + 1), 0xff6000, 0xffffff); sky_shade(160 / (split + 1), 320 / (split + 1), 0xffffff, 0xff0000); }
    if (sky == 0) {
        static const Vertex ahead = { 0, 0, 30000, 0 }; s32 y; s16 x;
        matrix_push(); camera_set_level(0); project_corner(&ahead); matrix_pop();
        y = (s16)((s16)(projected_xy(2) >> 16) - 160); x = (u8)view_turns[0].y;
        if (y > 240) y = 240;
        if (y < -240) y = -240;
        for (s32 i = 0; i < 4; i++) for (s32 j = 0; j < 2; j++) for (s32 k = 0; k < 4; k++) {
            u32 *p = packet_room(5);
            p[0] = 0x04000000; p[1] = 0x64808080; p[2] = (u32)(u16)(x + k * 255 + i * 64 - 256) | (u32)(y + j * 64 + 33) << 16;
            p[3] = 0x7ad00000 | (u32)(i * 64) | (u32)(j * 64) << 8; p[4] = 0x00400040;
            packet_add(order_slots + 2045, p);
        }
        u32 *p = packet_room(10); for (int i = 0; i < 10; i++) p[i] = mask[i];
        packet_add(order_slots + 2046, p);
        sky_shade(y + 160, 320 / (split + 1), ground_colours[stage % 5][0], ground_colours[stage % 5][1]);
    }
    const Actor *mine = is_second ? tank_two : tank_one, *other = is_second ? tank_one : tank_two;
    if ((which == 0 && mine->out) || (which == 1 && other->out)) {
        u32 *p = packet_room(6);
        p[0] = 0x05000000; p[1] = (u32)(which ? tank_two : tank_one)->out + 0x2a000000; p[2] = 0x300020; p[3] = 0x300260; p[4] = 0x1400020; p[5] = 0x1400260;
        packet_add(order_slots + 2, p);
    }
}
/* the tanks each side has left, along the top; one that is damaged is drawn small */
static void lives_row(const Actor *a, s32 lives, s32 from, s32 step, s16 at[2]) {
    s32 whole = a->flags & A_DAMAGED ? lives - 1 : lives & 0xffff, i;
    for (i = 0; i < whole; i++) { at[0] = (s16)(from + i * step); sprite_plain(at, &pictures[38], order_slots + 1); }
    if (a->flags & A_DAMAGED) { at[0] = (s16)(from + i * step); sprite_flat(at, &pictures[38], 8, order_slots + 1); }
}
void lives_draw(void) {
    s16 at[2] = { 0, 0x122 };
    lives_row(is_second ? tank_two : tank_one, is_second ? lives_second : lives_first, 0x40, 32, at);
    lives_row(is_second ? tank_one : tank_two, is_second ? lives_first : lives_second, 0x240, -32, at);
    sprite_flat(at, &pictures[38], 1, order_slots + 1);
}
static void near_model(s16 which, s32 depth) {
    Thing *t = &models[which];
    if (depth < 0x380) t->how |= 0x200; else t->how &= ~0x200u;      /* 0x200: cut into smaller pieces, so that it keeps its shape */
    model_add(t);
}
enum { MODEL = 1, FLAT = 2, MODEL_TURNED = 3, MODEL_NOTHING = 7, MODEL_LEANING = 8 };
/* everything in a list, and its square on the map. A flat thing right before the eye ends it all, as in the original */
void actors_draw(Actor *list) {
    static const Vertex middle = { 0, 0, 0, 0 };
    for (Actor *a = list->next, *next; a; a = next) {
        s32 at[3], depth;
        next = a->next;
        if (a->shape) {
            view_set(&floor_view); point_seen(&a->at, at); view_turn_y(a->turn.y); view_place(at);
            map_square_draw((u32)a->colour, 500);
        }
        view_set(&scene_view); point_seen(&a->at, at);
        if (a->turn.y) view_turn_y(a->turn.y);
        view_place(at); depth = at[2];
        switch (a->shape) {
        case MODEL: if (depth < 16) break; if (a->turn.x) view_turn_x(a->turn.x); near_model(a->picture, depth); break;
        case FLAT: {
            if (depth < 160) break;
            project_corner(&middle);
            u32 xy = projected_xy(2); s16 place[2] = { (s16)xy, (s16)(xy >> 16) }, far_ = (s16)((projected_depth(2) >> 2) - 8);
            if ((projected_depth(2) >> 2) - 8 < 16) return;
            (a->flags & A_STANDING ? sprite_standing : sprite_near)(place, &pictures[a->picture + a->film_at], far_, a->size, a->colours);
            break; }
        case MODEL_TURNED: case MODEL_TURNED + 1: case MODEL_TURNED + 2:
            if (depth < 16) break;
            view_turn_y((s16)((a->shape - MODEL_TURNED + 1) * 0x400)); near_model(a->picture, depth); break;
        case MODEL_LEANING: if (depth < 16) break; view_turn_x(a->turn.x); model_add(&models[a->picture]); break;
        }
    }
    view_set(&scene_view);
}
