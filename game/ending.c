/* The end of a championship: the movies of the winner and of the loser, then the credits. */
#include <stdio.h>
#include "game.h"
enum { DRIVERS = 8, ROUND_BUTTONS = 0xf0, ENDING_LAST = 2380, CREDITS_LENGTH = 1910, WIDE_FROM = 1920, MOST_PAGES = 128, LINE = 12, STOP = PAD_START | 0x10 };

void cup_movies_find(void) {
    for (int i = 0; i < DRIVERS; i++) {
        sprintf(movie_name, "MOVIE\\%s_WON.STR", movie_drivers[i]); won_movies[i] = disc_where(movie_name);
        sprintf(movie_name, "MOVIE\\%s_LST.STR", movie_drivers[i]); lost_movies[i] = disc_where(movie_name);
    }
}
void ending_find(void) { ending_movie = disc_where("MOVIE\\ENDING.STR"); }

static void cup_movie_start(Movie *m, s32 where, u8 *room, void *ring) {
    u8 time[4];
    disc_time(where, time);
    movie_set(m, 320, 240, 1); movie_rooms(m, room, 0x400); movie_start(m, ring, 0x14000, time);
}
/* returns the buttons that ended it, 0 if it ran to the end */
static u32 cup_movie_play(s32 last) {
    for (;;) {
        s32 at; u32 held;
        screen_timing_now(4, 1);
        at = movie_next(screen_hidden(), 1);
        if (at < 0) return ROUND_BUTTONS;
        held = pad_held(menu_port) & ROUND_BUTTONS;
        movie_wait(); drawing_wait(); screen_swap();
        if (held || at >= last) return held;
    }
}

/* the podium, while the disc gets to the movie of the winner */
void cup_won(const u8 *points, s32 vehicle) {
    Podium p; Movie m; u8 *ring = load_room, *room = load_room + 0x14000; s32 where;
    podium_load(&p);
    p.time = 0; p.left = 696; p.had_music = 0; p.goes_round = 0; p.path = p.paths[0]; p.path_size = p.path_sizes[0];
    points_sort(p.order, points, vehicle);
    menu_lens_set(700);
    where = won_movies[p.order[0]];
    disc_seek(where); movie_sound_on();
    cup_movie_start(&m, where, room, ring);
    menu_farthest_set(0x3fff);
    if (menu_loop(0, &p, (MenuStep)podium_step, (MenuDraw)podium_draw) >= 0) { stream_clear(); cup_movie_play(390); }
    movie_stop(); movie_sound_off();
}
void cup_over(s32 vehicle) {
    Movie m; u32 held; s32 where = lost_movies[vehicle];
    disc_seek(where); movie_sound_on();
    cup_movie_start(&m, where, big_room, (u8 *)video_room + 0x5000);
    held = cup_movie_play(133);
    movie_stop(); movie_sound_off();
    if (!held) for (int i = 0; i < 240 && !pad_held(menu_port); i++) wait_picture();
}

/* light for each moment of a page: an eighth to come, an eighth to go */
void credits_fade_make(u8 *light, s32 n) {
    s32 slope = n >> 3;
    mem_fill(light, 255, n);
    for (int i = 0; i < slope; i++) light[i] = light[n - 1 - i] = (u8)(((i << 12) * 255 / slope + 2048) >> 12);
}
void credits_cover(s32 x, s32 y, s32 w, s32 h) {
    u32 *p = packet_alloc(6);
    p[0] = 0x05000000; p[1] = 0x28000000;
    p[2] = (u32)y << 16 | (x & 0xffff); p[3] = (u32)(y + h) << 16 | (x & 0xffff);
    p[4] = (u32)y << 16 | ((x + w) & 0xffff); p[5] = (u32)(y + h) << 16 | ((x + w) & 0xffff);
    packet_put_last(p);
}
static void page_begin(DrawArea *a) {
    packets_start(*packet_room); area_order_start(a); area_use(a); area_clear_rgb(0, 0, 0);
    text_style(1); set_shade(0xffffff);
}
/* returns whether a button to stop was just pressed */
static s32 page_end(DrawArea *a, u32 *held) {
    u32 before = *held;
    area_send(a); drawing_wait(); screen_swap(); link_step(); sound_step();
    *held = pad_held(0) | pad_held(1);
    return (~before & *held & STOP) != 0;
}
s32 credits_rights(DrawArea *a) {
    u32 held = pad_held(0) | pad_held(1); s32 from = frames_shown();
    do {
        page_begin(a);
        text_centred(160, 104, rights_text);
        if (page_end(a, &held)) return -1;
    } while (frames_shown() - from <= 480);
    return 0;
}
s32 credits_staff(DrawArea *a) {
    u32 held = pad_held(0) | pad_held(1); s32 from = frames_shown();
    do {
        page_begin(a);
        text_centred(160, 62, "North American Staff");
        for (int i = 0; i < 9; i++) {
            if (staff[i][0]) text_right(152, 86 + i * LINE, staff[i][0]);
            if (staff[i][1]) text_at(168, 86 + i * LINE, staff[i][1]);
        }
        if (page_end(a, &held)) return -1;
    } while (frames_shown() - from <= 300);
    return 0;
}

/* The credits: a movie on the right half and pages of text on the left, then the movie alone in the middle. The file holds the number
   of pages, then for each its size in bytes (low half) and lines (high half), and its text */
void credits_run(void) {
    Movie m; DrawArea a; u8 time[4], *light; u32 light_room[CREDITS_LENGTH / 4 + 1]; s32 end[MOST_PAGES], pages, each, page = 0, lines, at, wide = 0, result = 0;
    const u8 *text, *next; u8 *room = load_room, *ring; u32 held = pad_held(0) | pad_held(1);
    ring = room + ((file_load_plain(room, "ending/data") + 3) & ~3);
    pages = *(const s32 *)room; each = CREDITS_LENGTH / pages;
    for (int i = 0; i < pages; i++) end[i] = (i + 1) * CREDITS_LENGTH / pages;
    light = (u8 *)light_room; credits_fade_make(light, each);                          /* mem_fill of the original wants a multiple of 4 */
    area_start(&a, 512, 0, screen_box); area_screen(&a, 900, 4096, 0, 512); area_depth_set(&a, 0);
    disc_seek(ending_movie); movie_sound_on();
    disc_time(ending_movie, time);
    movie_set(&m, 160, 240, 0); movie_rooms(&m, ring + 0x14000, 0x400); movie_start(&m, ring, 0x14000, time);
    screen_timing_now(4, 0);
    text = room + 8; lines = *(const s32 *)(room + 4) >> 16 & 0xffff; next = text + (*(const u32 *)(room + 4) & 0xffff);
    do {
        const s16 *hidden = screen_hidden(); s16 place[4];
        packets_start(*packet_room); area_order_start(&a); area_use(&a);
        place[0] = (s16)(hidden[0] + (wide ? hidden[2] / 4 : hidden[2] / 2)); place[1] = hidden[1]; place[2] = (s16)(hidden[2] / 2); place[3] = hidden[3];
        at = movie_next(place, 1);
        if (at < 0) { result = -1; break; }
        if (at >= WIDE_FROM) wide = 1;
        if (wide) { credits_cover(0, 0, 80, 240); credits_cover(240, 0, 80, 240); }
        else {
            credits_cover(0, 0, 160, 240);
            if (page < pages) {
                s32 left = end[page] - at; u32 l;
                if (left < 0) left = 0; else if (left >= each) left = each - 1;
                l = light[left];
                text_style(1); set_shade(l << 16 | l << 8 | l);
                text_centred(80, (240 - lines * LINE) / 2 + 8, (const char *)text);
            }
        }
        while (page < pages && end[page] < at) if (++page < pages) {
            u32 head = *(const u32 *)next;
            text = next + 4; lines = (s32)(head >> 16); next = text + (head & 0xffff);
        }
        area_send(&a); movie_wait(); drawing_wait(); screen_swap(); link_step(); sound_step();
        { u32 before = held; held = pad_held(0) | pad_held(1); if (~before & held & STOP) { result = -1; break; } }
    } while (at < ENDING_LAST);
    movie_stop(); movie_sound_off();
    if (result < 0) return;
    screen_darken(32);
    for (s32 from = frames_shown(); frames_shown() - from < 120;) ;
    if (credits_staff(&a) >= 0) { screen_darken(32); credits_rights(&a); }
}
