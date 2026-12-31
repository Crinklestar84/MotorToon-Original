/* What is shown over the picture during a race: speed, laps, places, times, map */
#include "game.h"
enum { WHITE = 0xffffff, RED = 0x2020ff, YELLOW = 0xffff, GREEN = 0xff00, ORANGE = 0x80ff };
enum { STYLE_LOW, STYLE_HIGH, STYLE_OFF };
#define NO_TIME 179999999
#define NO_LAP 5999999
#define SECOND 30
#define LOW (panel_style == STYLE_LOW)
#define TIMES_Y (LOW ? 28 : 92)
#define TIMES_LINE 9
#define TIMES_X 8
#define RIGHT 312

/* ---- lines and boxes ---- */
/* What stays the same during a race is made once and kept */
#define LAST 0xffffff
void kept_clear(void) { keeping = 0; kept_size = 0; kept_first = LAST; kept_last = kept_words; kept_words[kept_size] = LAST; }
void kept_start(void) { keeping = 1; }
void kept_stop(void) { keeping = 0; }
void kept_show(void) { if (kept_first != LAST) kept_slot = slot_now(); }
void kept_put(void) { if (kept_slot) chain_put(kept_slot, (const u32 *)kept_first, kept_last); kept_slot = 0; }
u32 *kept_alloc(s32 words) {
    if (kept_size + 6 >= 64) return (u32 *)kept_first;           /* cannot happen: the original writes a message */
    kept_size += words;
    return &kept_words[kept_size - words];
}
void kept_link(u32 *packet) { *packet = (*packet & 0xff000000) | (kept_first & 0xffffff); kept_first = (u32)(size_t)packet; }
static u32 *shape_new(s32 words) { return keeping ? kept_alloc(words) : packet_alloc(words); }
static void shape_put(u32 *packet) { if (keeping) kept_link(packet); else packet_put_here(packet); }

void box_draw(s32 x, s32 y, s32 w, s32 h, u32 colour, s32 is_clear) {
    u32 *p = shape_new(6), left = x & 0xffff, right = (x + w) & 0xffff, top = (u32)y << 16, bottom = (u32)(y + h) << 16;
    p[0] = 0x05000000; p[1] = colour | (is_clear ? 0x2a000000 : 0x28000000);
    p[2] = top | left; p[3] = bottom | left; p[4] = top | right; p[5] = bottom | right;
    shape_put(p);
}
void line_draw(s32 x0, s32 y0, s32 x1, s32 y1, u32 colour) {
    u32 *p = shape_new(4);
    p[0] = 0x03000000; p[1] = colour | 0x40000000; p[2] = (u32)y0 << 16 | (x0 & 0xffff); p[3] = (u32)y1 << 16 | (x1 & 0xffff);
    shape_put(p);
}
void picture_draw(s32 x, s32 y, const Picture *p) { draw_picture(x, y, p, 0x65000000); }

#ifndef GP_R                                 /* there: game/r/panel.c */
/* ---- speed ---- */
#define DIAL_X (LOW ? 275 : 45)
#define DIAL_Y (LOW ? 195 : 45)
void slipstream_frame(const Car *car) {
    enum { DARK = 0x404040, GREY = 0x808080, LIGHT = 0xc0c0c0 };
    s32 x = DIAL_X, y = DIAL_Y; (void)car;
    line_draw(x - 3, y - 1, x + 5, y - 1, DARK);  line_draw(x - 3, y - 1, x - 3, y + 3, DARK);
    line_draw(x + 6, y - 1, x + 6, y + 4, LIGHT); line_draw(x - 3, y + 4, x + 6, y + 4, LIGHT);
    line_draw(x - 4, y - 2, x + 7, y - 2, GREY);  line_draw(x - 4, y - 2, x - 4, y + 5, GREY);
    line_draw(x + 7, y - 2, x + 7, y + 5, GREY);  line_draw(x - 4, y + 5, x + 7, y + 5, GREY);
    line_draw(x - 5, y - 3, x + 8, y - 3, LIGHT); line_draw(x - 5, y - 3, x - 5, y + 6, LIGHT);
    line_draw(x + 8, y - 2, x + 8, y + 6, DARK);  line_draw(x - 4, y + 6, x + 8, y + 6, DARK);
}
/* Blue, then red, then yellow: how much less wind there is */
void slipstream_draw(const Car *car) {
    s32 n = car->less_drag * 255; u32 colour;
    if (car->less_drag <= 1024) { n /= 1024; colour = (u32)(n | (255 - n) << 16); } else colour = (u32)((n - 255 * 1024) / 3072 << 8 | 255);
    box_draw(DIAL_X - 2, DIAL_Y, 8, 4, colour, 0);
}
#endif
void dial_set(Model *m) { dial_model = model_prepare(m); }
#ifndef GP_R
void dial_draw(const Car *car) {
    s32 turn = car->dial_power * 3072 / 4096, speed = car->dial_speed < 0 ? -car->dial_speed : car->dial_speed;
    matrix_push();
    matrix_move((DIAL_X * 1200 - 160 * 1200) / 160, (120 - DIAL_Y) * 1200 / 160, -1200); matrix_scale(942, 942, 942);
    matrix_turn_y((LOW ? -42 : 45) * 4096 / 360); matrix_turn_x((LOW ? -52 : -10) * 4096 / 360);
    model_draw(dial_model, 0, 0);
    matrix_turn_z(-turn);
    model_draw(dial_model, 1, 0);
    matrix_pop();
    set_shade(ORANGE); text_move(DIAL_X + 21, DIAL_Y + 17); text_style(16);
    letter_draw(!car->holding ? 'N' : car->gear ? car->gear + '0' : 'R');
    set_shade(GREEN); text_move(DIAL_X + 3, DIAL_Y + 30); number_3(speed); text_style(17);
    if (speed_shown_big) { text_style(1); set_shade(GREEN); text_move(136, 40); number_3(speed); text_draw("mph"); }
}

/* ---- laps and places ---- */
static void music_shade(int coloured) {
    static const u32 shades[3] = { GREEN, YELLOW, RED };
    if (!coloured) set_shade(WHITE); else if (race_music >= 0 && race_music < 3) set_shade(shades[race_music]);
}
#define LAPS_Y (LOW ? 146 : 126)
void laps_draw(const Car *car, s32 coloured) {
    s32 lap = car->lap < 0 ? -car->lap : car->lap, laps = laps_to_run;
    if (lap == 0) lap = 1;
    if (lap > laps) lap = laps;
    text_move(laps < 10 ? 254 : 240, LAPS_Y);
    music_shade(coloured);
    text_style(1); text_draw("Lap: "); text_style(0);
    if (laps >= 10) number_2(lap); else number_1(lap);
    text_draw("/"); text_style(1);
    if (laps >= 10) number_2_zero(laps); else number_1(laps);
}
void place_draw(const Car *car) {
    static const char *const names[4] = { 0, "1st/", "2nd/", "3rd/" };
    set_shade(0xffff00); text_move(262, LOW ? 162 : 142); text_style(0);
    if (car->rank >= 1 && car->rank <= 3) text_draw(names[car->rank]); else { number_1(car->rank); text_draw("th/"); }
    text_style(1); number_1(car_count);
}
void points_draw(s32 coloured) {
    music_shade(coloured); text_move(262, LAPS_Y); text_style(0);
    number_2(match_points[0]); letter_draw('-'); text_style(1);
    if (match_points[1] >= 10) number_2(match_points[1]); else number_1(match_points[1]);
}
void standing_draw(const Car *car) {
    switch (race_mode) {
    case 0: case 1: laps_draw(car, 1); place_draw(car); break;
    case 2: laps_draw(car, 0); break;
    case 4: if (match_by_laps) points_draw(1); else laps_draw(car, 1); place_draw(car); break;
    }
}
/* Pictures of the driver: how many more times this race can be tried */
void tries_draw(s32 type, s32 tries) {
    s32 y = 46;
    for (int i = 0; i < tries - 1; i++, y -= 13) face_draw(270, y, type);
    if (blink_count < 7) face_draw(270, y, type);
}
#endif
void face_draw(s32 x, s32 y, s32 type) {
    u32 *p = packet_alloc(6), colour = 0x64808080;
    if (type < 0 || type >= 8) { type = 0; colour = 0x64000000; }
    p[0] = 0x05000000; p[1] = face_modes[type] | (area_mode() & ~0x19fu); p[2] = colour;
    p[3] = (u32)y << 16 | (u32)x; p[4] = face_looks[type]; p[5] = 12 << 16 | 24;
    packet_put_here(p);
}
#ifndef GP_R

/* ---- coins, and how long items still work ---- */
static s32 seconds_draw(s32 y, s32 time, u32 colour) {
    if (!time) return y;
    set_shade(colour); text_move(TIMES_X, y); number_2((time + SECOND - 1) / SECOND);
    return y + TIMES_LINE;
}
void coins_draw(const Car *car) {
    set_shade(YELLOW); text_move(260, 76); text_style(1); text_draw("Coin: "); text_style(0);
    if (car->coins >= 10) number_2(car->coins); else number_1(car->coins);
    text_style(1);
    s32 y = seconds_draw(170, car->star_time, ORANGE);
    y = seconds_draw(y, car->shield_time, WHITE);
    y = seconds_draw(y, car->resized, car->size > ONE ? 0xffff00 : 0xff00ff);
    y = seconds_draw(y, car->frozen_time, 0x8000);
    y = seconds_draw(y, car->dizzy_time, RED);
    seconds_draw(y, car->heavy_time, 0x808080);
}

/* ---- map ---- */
static void map_dot(const Car *car, s32 size, u32 colour) {
    box_draw(car->draw_x / 1500 + (LOW ? 50 : 260) - size / 2, (LOW ? 120 : 190) - car->draw_z / 1500 - size / 2, size, size, colour, 0);
}
static int on_map(const Car *car) { return car->engine_type >= 0 && !(car->player == 2 && car->by_computer == 1); }
void map_draw(s32 mine) {
    if (!map_shown) return;
    map_dot(&cars[mine], 4, RED);
    for (int i = 0; i < car_count; i++) if (on_map(&cars[i]) && i != mine && !cars[i].shield_time) map_dot(&cars[i], 4, 0xff0000);
    for (int i = 0; i < car_count; i++) if (on_map(&cars[i]) && (i == mine || !cars[i].shield_time)) map_dot(&cars[i], 6, 0xc0c0c0);
    picture_draw((LOW ? 50 : 260) - 49, (LOW ? 120 : 190) - 49, &map_picture);
}

/* ---- times ---- */
static char *words;                                          /* each display has its own room for them */
static char *time_words(s32 t) { time_text(words, t); return words; }
static void left_line(int line, u32 colour, const char *t) { text_quick(TIMES_X, TIMES_Y + line * TIMES_LINE, colour, t); }
static void right_title(int y, const char *t) { set_shade(RED); text_right(RIGHT, y, t); }
static void right_time(int y, int is_new, s32 t) { set_shade(is_new ? ORANGE : WHITE); text_right(RIGHT, y, time_words(t)); }
static s32 seconds_between(s32 to, s32 from) { return to == NO_TIME || from == NO_TIME ? NO_LAP : to / SECOND - from / SECOND; }

void total_draw(const Car *car, s32 laps, s32 with_record) {
    int is_new = with_record && laps == laps_to_run && race_splits[car->number][laps - 1][1] / SECOND == best_splits[laps - 1][1];
    words = panel_text[0]; text_style(1);
    left_line(0, RED, "Total Time");
    if (laps < laps_to_run) left_line(1, WHITE, time_words(race_time / SECOND));
    else left_line(1, is_new ? ORANGE : WHITE, time_words(race_splits[car->number][laps_to_run - 1][1] / SECOND));
    if (!with_record) return;
    if (!is_replay() || blink_count >= 7) right_title(28, "Total Record");
    right_time(37, is_new, best_splits[laps_to_run - 1][1]);
}
void lap_times_draw(const Car *car, s32 laps, s32 with_record) {
    s32 last = 0; int is_new = 0;
    words = panel_text[1]; text_style(1);
    left_line(2, RED, "Lap Time");
    for (s32 i = 0; i < laps; i++) {
        s32 at = race_splits[car->number][i][1], t = seconds_between(at, last); int best = with_record && t == best_lap;
        if (best) is_new = 1;
        last = at; left_line(3 + i, best ? ORANGE : WHITE, time_words(t));
    }
    if (laps < laps_to_run) left_line(3 + laps, WHITE, time_words(last == NO_TIME ? NO_LAP : race_time / SECOND - last / SECOND));
    for (s32 i = laps + 1; i < laps_to_run; i++) left_line(3 + i, WHITE, time_words(-1));
    if (with_record) { right_title(46, "Course Record"); right_time(55, is_new, best_lap); }
}
void long_total_draw(const Car *car, s32 laps) {
    words = panel_text[2]; text_style(1);
    left_line(0, RED, "Total Time");
    left_line(1, WHITE, time_words((laps < laps_to_run ? race_time : long_race_splits[car->number][laps_to_run - 1][1]) / SECOND));
}
/* The last three laps of a longer race */
void long_lap_times_draw(const Car *car, s32 laps) {
    s32 last = 0, first, end;
    words = panel_text[3]; text_style(1);
    left_line(2, RED, "Lap Time");
    if (laps < 3) { first = 0; end = laps_to_run < 3 ? laps_to_run : 3; }
    else if (laps >= laps_to_run) { first = laps - 3; end = laps; if (laps != 3) last = long_race_splits[car->number][laps - 4][1]; }
    else { first = laps - 2; end = laps + 1; last = long_race_splits[car->number][laps - 3][1]; }
    for (s32 i = first; i < laps; i++) {
        s32 at = long_race_splits[car->number][i][1];
        left_line(3 + i - first, WHITE, time_words(seconds_between(at, last))); last = at;
    }
    if (laps < end) left_line(3 + laps - first, WHITE, time_words(last == NO_TIME ? NO_LAP : race_time / SECOND - last / SECOND));
    for (s32 i = laps + 1; i < end; i++) left_line(3 + i - first, WHITE, time_words(-1));
}
void single_laps_draw(const Car *car, s32 laps, s32 with_record) {
    int is_new = 0; s32 shown = laps < 5 ? laps : 4;
    words = panel_text[4]; text_style(1);
    left_line(0, RED, "Lap Time");
    for (s32 i = 0; i < shown; i++) {
        s32 t = lap_times[car->number][i] / SECOND; int best = with_record && t == best_lap;
        if (best) is_new = 1;
        left_line(1 + i, best ? ORANGE : WHITE, time_words(t));
    }
    left_line(1 + shown, WHITE, time_words(car->lap_time / SECOND));
    if (laps < 5) time_words(-1);
    for (s32 i = shown + 1; i < 5; i++) left_line(1 + i, WHITE, words);
    if (!with_record) return;
    if (!is_replay() || blink_count >= 7) right_title(28, "Course Record");
    right_time(37, is_new || best_lap == best_lap_today, best_lap);
    right_title(46, "Fastest Lap"); right_time(55, best_lap_today >= 0, best_lap_today);
}
void times_draw(const Car *car) {
    s32 laps = car->lap == 0 ? 0 : car->lap > 0 ? car->lap - 1 : -1 - car->lap;
    switch (race_mode) {
    case 0: total_draw(car, laps, 0); lap_times_draw(car, laps, 0); break;
    case 1: case 2: total_draw(car, laps, 1); lap_times_draw(car, laps, 1); break;
    case 3: single_laps_draw(car, laps, 1); break;
    case 4: if (!match_by_laps) { long_total_draw(car, laps); long_lap_times_draw(car, laps); } break;
    }
}

/* ---- messages ---- */
void message_clear(void) { message.time = 0; }
void message_draw(void) {
    if (!message.time) return;
    message.time--;
    text_style(message.style); set_shade(message.colour); text_centred(message.x, message.y, message.text);
}
void blink_clear(void) { blink_count = 0; }
void blink_step(void) { if (++blink_count > 14) blink_count = 0; }
#endif
/* Goes from one colour to the other and back, twice a second */
u32 colour_wave(u32 a, u32 b) {
    s32 t = frames_shown() & 31; u32 c = 0;
    if (t > 16) t = 32 - t;
    for (int i = 0; i < 24; i += 8) { s32 from = a >> i & 255, to = b >> i & 255; c |= (u32)((to - from) * t / 16 + from) << i; }
    return c;
}
#ifndef GP_R
void warning_draw(const char *t, u32 a, u32 b) { text_style(16); set_shade(colour_wave(a, b)); text_centred(160, 220, t); }
void warnings_draw(const Car *car) {
    if (car->stuck_time > 30) {
        if (car->stuck_how >= 1 && car->stuck_how <= 3) warning_draw("I will rescue you !", RED, 0xff00ff);
        else if (car->stuck_how == 4) warning_draw("Hold tight !", RED, 0xff00ff);
    } else if (race_mode != 3 && car->astray == 1) warning_draw("Wrong Way !", ORANGE, RED);
    else if (race_mode != 3 && car->astray == 3) warning_draw("Off Course", 0xffff00, 0xff0000);
    else if ((race_mode == 0 || race_mode == 1) && mode_below_3()) {
        const Buttons *b = buttons_of(car->player);
        if (!(b->kind == 1 ? b->gas : b->gas == 15)) warning_draw("Full throttle !", YELLOW, ORANGE);
    }
}

/* ---- all of it ---- */
void panel_start(void) { kept_clear(); kept_start(); slipstream_frame(&cars[camera_car]); kept_stop(); message_clear(); blink_clear(); }
void panel_draw(s32 n) {
    const Car *car = &cars[n];
    if (!is_replay()) blink_step();
    if (panel_style == STYLE_OFF) return;
    dial_draw(car); slipstream_draw(car); standing_draw(car);
    if (items_on) coins_draw(car);
    if (race_mode == 0) tries_draw(car->type, tries_left);
    map_draw(n); times_draw(car); message_draw(); warnings_draw(car); kept_show();
    matrix_use(4096);
}
void replay_draw(void) {
    blink_step();
    if (blink_count < 7) { set_shade(0xc0c0c0); text_style(1); text_right(RIGHT, 28, "Replay"); }
    if (is_demo()) { text_style(0); set_shade(colour_wave(0xebce87, 0x756743)); text_centred(160, 220, "Press any button to start."); }
}
#endif
