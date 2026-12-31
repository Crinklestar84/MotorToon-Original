/* Grand Prix R: what is shown over the picture during a race. Its own two fonts, a dial for the engine and digits for the speed */
#include "game.h"
enum { WHITE = 0xffffff, RED = 0x2020ff, YELLOW = 0xffff, GREEN = 0xff00, ORANGE = 0x80ff, GREY = 0x808080, LIGHT = 0xc0c0c0 };
enum { FORMULA = 9 };                        /* the first car; its dial goes further than the other's */
#define SIN(a) sine[(a) & 4095]
#define COS(a) sine[((a) + 1024) & 4095]
#define NO_TIME (PER_SECOND * 6000000 - 1)
#define NO_LAP 5999999
#define NONE "--:--:---"

/* ---- letters: 16 in a row, all of one size, but a colon takes less room ---- */
static void letters(s32 x, s32 y, u32 colour, const char *t, s32 size, u32 page, u32 top, s32 narrow) {
    u32 half = ((colour >> 1 & 0x7f7f7f) + 0x10101) | 0x64000000, at = (u32)y << 16 | (u32)x, *p;
    for (; *t; t++) {
        s32 letter = (u8)*t - ' ', colon = letter == ':' - ' ';
        if (colon) at -= (u32)narrow;
        if (letter > 0) {
            p = packet_alloc(5);
            p[0] = 0x04000000; p[1] = half; p[2] = at; p[3] = page << 16 | ((u32)((letter >> 4) * size) + top) << 8 | (u32)((letter & 15) * size); p[4] = (u32)size << 16 | (u32)size;
            ot_link(draw_slot, p);
        }
        at += (u32)size + 1;
        if (colon) at -= (u32)narrow;
    }
    p = packet_alloc(2); p[0] = 0x01000000; p[1] = (draw_area->mode & ~0x19fu) | 15;
    ot_link(draw_slot, p);
}
void letters_8(s32 x, s32 y, u32 colour, const char *t) { letters(x, y, colour, t, 8, 0x143c, 48, 2); }
void letters_12(s32 x, s32 y, u32 colour, const char *t) { letters(x, y, colour, t, 12, 0x147c, 0, 4); }

/* ---- the message in the middle ---- */
void message_clear(void) { message.time = 0; }
void message_show(s32 time, s32 x, s32 y, s32 size, u32 colour, const char *text) {
    message.style = size; message.time = time;
    message.x = (s16)(x - (text_length(text) * (size == 12 ? 13 : 9) >> 1)); message.y = (s16)y; message.colour = colour;
    text_copy(message.text, text);
}
void message_draw(void) {
    if (!message.time) return;
    message.time--;
    (message.style == 12 ? letters_12 : letters_8)(message.x, message.y, message.colour, message.text);
}

/* ---- speed ---- */
void triangle_draw(u32 a, u32 b, u32 c, u32 colour, s32 is_clear) {
    u32 *p = keeping ? kept_alloc(5) : packet_alloc(5);
    p[0] = 0x04000000; p[1] = colour | (is_clear ? 0x22000000 : 0x20000000); p[2] = a; p[3] = b; p[4] = c;
    if (keeping) kept_link(p); else packet_put_here(p);
}
enum { DIAL_X = 280, DIAL_Y = 200, DIAL_TURN = 2548 };
static u32 on_dial(s32 angle, s32 far) { return ((u32)(DIAL_X - (SIN(angle) * far >> 12)) & 0xffff) | (u32)((COS(angle) * far >> 12) + DIAL_Y) << 16; }
/* Numbers round the dial, in thousands of turns a minute, with dots between them */
static void dial_numbers(s32 first, s32 last, s32 step) {
    static const char *const words[13] = { 0, 0, "2", "3", "4", 0, "6", 0, "8", "9", 0, 0, "12" };
    for (s32 i = first; i <= last; i++) {
        s32 angle = i * DIAL_TURN / last, dot = i % step;
        letters_8((dot ? 278 : i < 10 ? 276 : 272) - (SIN(angle) * 28 >> 12), (COS(angle) * 28 >> 12) + (dot ? 194 : 196), GREY, dot ? "." : words[i]);
    }
}
void dial_draw(const Car *car) {
    static const char *const gears[8] = { "N", "R", "1", "2", "3", "4", "5", "6" };
    s32 power = car->dial_power < 1024 ? 1024 : car->dial_power, turn = power * DIAL_TURN / 4096;
    s32 speed = car->dial_speed < 0 ? -car->dial_speed : car->dial_speed;
    triangle_draw(on_dial(turn + 192, -5), on_dial(turn - 192, -5), on_dial(turn, 32), WHITE, 0);
    if (car->engine_type == FORMULA) dial_numbers(3, 12, 3); else dial_numbers(2, 8, 2);
    if (speed > 999) speed = 999;
    speed_digits[0] = speed >= 100 ? (char)('0' + speed / 100) : ' ';
    speed_digits[1] = speed >= 10 ? (char)('0' + speed / 10 % 10) : ' ';
    speed_digits[2] = (char)('0' + speed % 10);
    letters_8(164, 216, GREEN, speed_digits); letters_8(194, 216, GREEN, "MPH");
    letters_12(295, 210, ORANGE, gears[car->holding ? car->gear + 1 : 0]);
}

/* ---- laps and times ---- */
void laps_draw(const Car *car, s32 coloured) {
    s32 lap = car->lap < 0 ? -car->lap : car->lap; char number[4] = "0"; (void)coloured;
    if (lap == 0) lap = 1;
    if (lap > laps_to_run) lap = laps_to_run;
    number[0] = (char)('0' + lap);
    letters_8(265, 65, WHITE, "LAP:"); letters_8(303, 65, WHITE, number);
}
void standing_draw(const Car *car) { if (race_mode == 2) laps_draw(car, 0); }

static char *words;                                          /* each display has its own room for them */
static void title(s32 x, s32 y, const char *a, s32 x2, const char *b) { letters_8(x, y, RED, a); letters_8(x2, y, RED, b); }
static void time_at(s32 x, s32 y, int is_new, s32 t) { time_text(words, t); letters_8(x, y, is_new ? ORANGE : WHITE, words); }
static s32 seconds_between(s32 to, s32 from) { return to == NO_TIME || from == NO_TIME ? NO_LAP : to / PER_SECOND - from / PER_SECOND; }

void total_draw(const Car *car, s32 laps, s32 with_record) {
    int is_new = with_record && laps == laps_to_run && race_splits[car->number][laps - 1][1] / PER_SECOND == best_splits[laps - 1][1];
    words = panel_text[0];
    title(8, 20, "TOTAL", 57, "TIME");
    if (laps < laps_to_run) time_at(8, 29, 0, race_time / PER_SECOND);
    else time_at(8, 29, is_new, race_splits[car->number][laps_to_run - 1][1] / PER_SECOND);
    if (!with_record) return;
    title(208, 20, "TOTAL", 258, "RECORD"); time_at(239, 29, is_new, best_splits[laps_to_run - 1][1]);
}
void lap_times_draw(const Car *car, s32 laps, s32 with_record) {
    s32 last = 0; int is_new = 0;
    words = panel_text[1];
    title(8, 38, "LAP", 39, "TIME");
    for (s32 i = 0; i < laps; i++) {
        s32 at = race_splits[car->number][i][1], t = seconds_between(at, last); int best = with_record && t == best_lap;
        if (best) is_new = 1;
        last = at; time_at(8, 47 + i * 9, best, t);
    }
    if (laps < laps_to_run) time_at(8, 47 + laps * 9, 0, last == NO_TIME ? NO_LAP : race_time / PER_SECOND - last / PER_SECOND);
    for (s32 i = laps + 1; i < laps_to_run; i++) letters_8(8, 47 + i * 9, WHITE, NONE);
    if (with_record) { title(199, 38, "COURSE", 258, "RECORD"); time_at(239, 47, is_new, best_lap); }
}
void single_laps_draw(const Car *car, s32 laps, s32 with_record) {
    int is_new = 0; s32 shown = laps < 5 ? laps : 4;
    words = panel_text[2];
    title(8, 20, "LAP", 39, "TIME");
    for (s32 i = 0; i < shown; i++) {
        s32 t = lap_times[car->number][i] / PER_SECOND; int best = with_record && t == best_lap;
        if (best) is_new = 1;
        time_at(8, 29 + i * 9, best, t);
    }
    time_at(8, 29 + shown * 9, 0, car->lap_time / PER_SECOND);
    for (s32 i = shown + 1; i < 5; i++) letters_8(8, 29 + i * 9, WHITE, NONE);
    if (!with_record) return;
    title(199, 20, "COURSE", 258, "RECORD"); time_at(239, 29, is_new || best_lap == best_lap_today, best_lap);
    title(217, 38, "FASTEST", 285, "LAP"); time_at(239, 47, best_lap_today >= 0, best_lap_today);
}
void times_draw(const Car *car) {
    s32 laps = car->lap == 0 ? 0 : car->lap > 0 ? car->lap - 1 : -1 - car->lap;
    if (race_mode == 2) { total_draw(car, laps, 1); lap_times_draw(car, laps, 1); }
    else if (race_mode == 3) single_laps_draw(car, laps, 1);
}

/* ---- all of it ---- */
void blink_clear(void) { blink_count = 0; }
void blink_step(void) { if (++blink_count >= 30) blink_count = 0; }
void warnings_draw(const Car *car) { if (race_mode != 3 && car->astray == 1) letters_12(106, 48, colour_wave(YELLOW, ORANGE), "WRONG WAY"); }
void panel_start(void) { message_clear(); blink_clear(); }
void panel_draw(s32 n) {
    const Car *car = &cars[n];
    dial_draw(car); standing_draw(car); times_draw(car); message_draw(); warnings_draw(car);
    if (!is_replay()) blink_step();
}
void replay_draw(void) {
    if (blink_count < 15) letters_12(8, 212, LIGHT, "REPLAY");
    blink_step();
    if (!is_demo()) return;
    text_style(0); set_shade(colour_wave(RED, YELLOW)); text_centred(160, 40, "Press any button to start.");
    set_shade(0xebce87); text_right(308, 209, "Motor Toon"); text_right(308, 222, "Grand Prix` R");
}
