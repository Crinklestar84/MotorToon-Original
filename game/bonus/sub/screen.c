/* Submarine-X: the start and end of every picture, where it is seen from, and drawing the things on the sea. */
#include "sub.h"
#include <stddef.h>
enum { M_WAVE = 18, M_SEA = 19, M_SHOT = 10 };                                                     /* models */
enum { CLOSE = 0x400, NEARER = 0x200, LIGHT_BITS = 0xe00, SEE_THROUGH = 0x60000000 };              /* Thing.how */
void bar_draw(u32 colour, s16 x, s16 y, s16 w, s16 h) {
    u32 *p = packet_room(6); s32 left = (x - w / 2) & 0xffff, right = (x + w / 2) & 0xffff, top = y - h / 2, bottom = y + h / 2;
    p[0] = 0x05000000; p[1] = colour | 0x28000000;
    p[2] = XY(left, top); p[3] = XY(right, top); p[4] = XY(left, bottom); p[5] = XY(right, bottom);
    packet_add(order_slots + 1, p);
}
void mark_draw(s16 x, s16 y) { bar_draw(0x808080, x, y, 4, 2); }
/* a picture on the sea, always seen from the front */
void sprite_near(const s16 at[2], const Picture *of, s16 depth) {
    s32 one = 0x140000 / depth, x = one * 192 / 4096, y = one * 96 / 4096;
    quad_draw(&order_slots[depth >> 2], of, at[0] - x, at[1] - y, at[0] + x, at[1] + y, 0, 0x2e808080);
}
/* half: half its size on the screen */
void sprite_flat(const s16 at[2], const Picture *of, s16 half, u32 *slot) {
    s32 y = half / 2;
    quad_draw(slot, of, at[0] - half, at[1] - y, at[0] + half, at[1] + y, 0, 0x2e808080);
}
/* the quickest way: no stretching */
void sprite_plain(const s16 at[2], const Picture *of, u32 *slot) {
    u32 *p = packet_room(5);
    p[0] = 0x04000000; p[1] = 0x64808080;
    p[2] = (u32)(u16)at[0] | (u32)at[1] << 16;
    p[3] = (u32)(u8)of->u | (u32)(u8)of->v << 8 | (u32)(u16)of->colours << 16;
    p[4] = (u32)(u16)of->w | (u32)of->h << 16;
    packet_add(slot, p);
}
/* behind everything else */
void model_add_far(Thing *t) {
    u32 *kept = orders[side].slots;
    orders[side].slots = kept + 4094; model_draw(t, &orders[side], 14, fast_memory); orders[side].slots = kept;
}
/* seen from the front again; the original has this function twice */
void view_reset_again(void) {
    static const Matrix front = {{{0x1000, 0, 0}, {0, VIEW_HEIGHT, 0}, {0, 0, 0x1000}}, 0, {0, 0, 0}};
    view_set(&front);
}
void lights_begin(void) { fog_colour(160, 160, 160); light_back(96, 96, 96); fog_near(10000, 10000); fog_far(2000, 2000); view_begin(); }
/* high above both fields */
void view_begin(void) {
    view_turns[0].x = -0x380; view_places[0][1] = -0x39c; view_turns[0].y = 0; view_turns[0].z = 0; view_places[0][0] = 0; view_places[0][2] = 0x3cd8;
    view_middles[0][1] = 0; view_middles[0][0] = 0; view_middles[0][2] = 0;
}
void camera_set(s32 which) {
    const Vertex *turn = &view_turns[which]; const s32 *middle = view_middles[which]; Vertex v; s32 to[3];
    view_reset();
    view_turn_x(turn->x & 0xfff); view_turn_y(turn->y & 0xfff); view_turn_z(turn->z & 0xfff);
    view_place(view_places[which]);
    for (int i = 0; i < 3; i++) field_view.at[i] = 0;
    v.x = (s16)middle[0]; v.y = (s16)middle[1]; v.z = (s16)middle[2]; v.pad = 0;
    point_seen(&v, to); view_place(to);
}
void background_set(u8 r, u8 g, u8 b) { for (int i = 0; i < 2; i++) { screens[i].drawn.r = r; screens[i].drawn.g = g; screens[i].drawn.b = b; } }
/* one colour above, another below */
void background_draw(s16 which) {
    u32 *p = packet_room(9), above = backgrounds[which / 2][0], below = backgrounds[which / 2][1];
    p[0] = 0x08000000; p[1] = above + 0x38000000; p[2] = 0; p[3] = above; p[4] = 640; p[5] = below; p[6] = 240 << 16; p[7] = below; p[8] = 240 << 16 | 640;
    packet_add(order_slots + 4095, p);
}
void picture_begin(void) {
    lines_restart();
    side = screen_drawn(); side_again = side;
    packets_begin(packet_rooms[side]);
    pictures_done++;
    pads_read();
    if (cheat) { if (pads_new >> 16 & P_START) halted++; halted &= 1; if (halted) return; }          /* the second pad's start button stops the picture */
    packet_room_set(work_rooms[side]);
    order_clear_from(0, 0, &orders[side]);
    screen_now = &screens[side]; order_slots = orders[side].slots;
    if (game_state != S_RULES) background_draw((s16)(game_state / 2 * 2));
    if (!linked) test_pad();
    camera_set(0);
    sound_a = -1; sound_b = -1; sound_c = -1; sound_d = -1;
}
/* the second pad, without a linked console, moves the screen (with L2) or the eye: left in by the makers */
void test_pad(void) {
    u32 b = pads >> 16;
    if (b & P_L2) {
        if (b & P_UP) for (int i = 0; i < 2; i++) screens[i].shown.shown.y -= 4;
        if (b & P_DOWN) for (int i = 0; i < 2; i++) screens[i].shown.shown.y += 4;
        if (b & P_LEFT) for (int i = 0; i < 2; i++) screens[i].shown.shown.x -= 4;
        if (b & P_RIGHT) for (int i = 0; i < 2; i++) screens[i].shown.shown.x += 4;
        return;
    }
    if (b & P_LEFT) view_places[0][0] += 0x40;
    if (b & P_RIGHT) view_places[0][0] -= 0x40;
    if (b & P_DOWN) view_places[0][1] += 0x40;
    if (b & P_UP) view_places[0][1] -= 0x40;
    if (b & P_R1) view_places[0][2] += 0x10;
    if (b & P_R2) view_places[0][2] -= 0x10;
    if (pads_new >> 16 & P_L1) test_view++;
    if (test_view >= 5) test_view = 0;
    if (b & 0x80) view_turns[0].y += 0x20;
    if (b & 0x20) view_turns[0].y -= 0x20;
    if (b & 0x10) view_turns[0].x += 0x20;
    if (b & 0x40) view_turns[0].x -= 0x20;
}
static void sound_play(s16 voice, s16 which) {
    if (which < 0) return;
    voice_stop(voice); voice_play(voice, sound_bank, 0, sound_tones[which].tone, sound_tones[which].note, 64, 100, 100);
}
void picture_end(void) {
    static const Box glowing = { 272, 490, 16, 1 }; s16 lines, up;
    sound_play(0, sound_a); sound_play(1, sound_b); sound_play(2, sound_c); sound_play(3, sound_d);
    glow += 2;
    up = (s16)(glow & 0x20 ? ~glow & 0x1f : glow & 0x1f);
    glow_colours[1] = (u16)(up | 0x8000);
    image_send(&glowing, glow_colours);
    chip_wait(0);
    lines = (s16)lines_passed();
    if (game_state == S_TITLE || game_state == S_DICE) { frames_long = (s16)(lines / 256 + 1); frame_wait(0); }
    else { frames_long = lines >= 511 ? (s16)((lines - 510) / 256 + 2) : 2; frame_wait(2); }
    if (lines_most < lines) lines_most = lines;
    screen_swap();
    screen_draw_on(&screens[side].drawn); screen_show(&screens[side].shown);
    packets_go(orders[side].first);
    if (!linked) chance_next();
}
/* the moving pattern behind the title and the dice */
void waves_draw(u16 which) {
    s16 at[2], by; s32 row, i;
    waves_at += 2; by = waves_at & 63;
    for (row = 0; row < 10; row++) for (i = 0; i < 10; i++) {
        at[1] = (s16)(row * 32 + by / 2 - 64);
        at[0] = (s16)(by + i * 128 + (row & 1) * 64 - 64);
        sprite_plain(at, &pictures[(s16)which + (((i & 1) + ((row & 2) != 0)) & 1)], order_slots + 1000);
    }
    sprite_flat(at, &pictures[(s16)which], 16, order_slots + 1000);
}
/* the sea all around, with waves near by when the eye looks far enough down */
void sea_draw(void) {
    if (view_turns[0].x >= -0x18f) { models[M_WAVE].how |= CLOSE | NEARER; models[M_SEA].how |= NEARER; }
    else { models[M_WAVE].how &= ~(u32)LIGHT_BITS; models[M_SEA].how &= ~(u32)LIGHT_BITS; }
    model_add_far(&models[M_SEA]);
}
/* the shots a player has left, as a row of bombs */
void shots_draw(s16 count) {
    static const Matrix small = {{{0x400, 0, 0}, {0, -0x200, 0}, {0, 0, 0x400}}, 0, {0, 0, 0}};
    matrix_push(); view_set(&small);
    view_turn_x(-0x400);
    for (s32 i = 0; i < count; i++) {
        s32 at[3] = { 1800 - i * 200, -600, 2000 };
        view_place(at);
        models[M_SHOT].how &= ~(u32)LIGHT_BITS; model_add(&models[M_SHOT]);
    }
    matrix_pop();
}
/* the middle of a unit on the sea */
static void unit_placed(s32 turned, s16 w, s16 h, s32 x, s32 y) {
    s16 across = turned & 1 ? h : w, along = turned & 1 ? w : h; s32 to[3];
    Vertex v = { (s16)(x * 2048 - field_w * 1024 + across * 1024), 0, (s16)(y * 2048 - field_h * 1024 + along * 1024), 0 };
    point_seen(&v, to); view_place(to);
    if (turned == 0) view_turn_y(0x400);
}
/* those that still have squares left; each has two models */
void units_draw(s32 count, const Unit *u) {
    for (; count > 0; count--, u++) {
        Matrix v; Thing *t = &models[u->which * 2];
        if (!u->left) continue;
        matrix_push();
        unit_placed(u->turned, u->w, u->h, u->x, u->y);
        view_get(&v);
        for (int i = 0; i < 2; i++) if (v.at[2] < 6000) t[i].how |= NEARER; else t[i].how &= ~(u32)LIGHT_BITS;
        model_add(&t[0]); model_add(&t[1]);
        matrix_pop();
    }
}
void unit_shadow_draw(const UnitKind *k, s32 which, s32 x, s32 y) { matrix_push(); unit_placed(k->turned, k->w, k->h, x, y); model_add(&models[which * 2]); matrix_pop(); }
/* a thing drawn as a picture at the current view's place */
void actor_picture_draw(Actor *a) {
    static const Vertex none = { 0, 0, 0, 0 }; s16 at[2]; u32 xy; s32 depth;
    project_corner(&none); xy = projected_xy(2); at[0] = (s16)xy; at[1] = (s16)(xy >> 16);
    depth = projected_depth(2) / 4 - 4;
    if (depth >= 16) sprite_near(at, &pictures[a->picture + a->film_at], (s16)depth);
}
/* the splash of a bomb: the model's corners move towards two other shapes */
static void splash_draw(const Actor *a) {
    Thing *t = &models[a->model]; Vertex **corners = (Vertex **)(void *)(size_t)t->model; const s32 count = (s32)t->model[1]; Vertex *kept = *corners; const u32 *to;
    for (s32 i = 0; i < count; i++) splash_corners[i] = kept[i];
    *corners = splash_corners;
    to = shapes[0]; points_mix(splash_corners + to[2], (const Vertex *)(const void *)(to + 4), (s32)to[3], a->grow_out);
    to = shapes[1]; points_mix(splash_corners + to[2], (const Vertex *)(const void *)(to + 4), (s32)to[3], a->grow_up);
    t->how |= SEE_THROUGH; model_add(t);
    *corners = kept;
}
void actors_draw(Actor *list) {
    static const Vertex none = { 0, 0, 0, 0 };
    for (Actor *a = list->next; a; a = a->next) {
        s32 to[3], z[3]; Thing *t = &models[a->model];
        if (a->model < 0 || a->out) continue;
        matrix_push();
        point_seen(&a->at, to); view_turn_y(a->size.y); view_place(to);
        point_seen(&none, z);
        switch (a->drawn) {
        case K_MODEL: case K_CLEAR:
            if (z[2] < 16) break;
            view_turn_x(a->size.x);
            if (z[2] >= 1000) t->how &= ~(u32)(a->drawn == K_MODEL ? 0xa00 : LIGHT_BITS); else t->how |= CLOSE;
            if (a->drawn == K_CLEAR) t->how |= SEE_THROUGH;
            model_add(t);
            break;
        case K_PICTURE: if (z[2] >= 16) actor_picture_draw(a); break;
        case K_SPLASH: splash_draw(a); break;
        }
        matrix_pop();
    }
}
