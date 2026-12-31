/* PS1: starts and stops the picture chip, the controllers and the memory cards, and answers for the last two. */
#include "game.h"
#include "callback.h"
#include "moment.h"
#include "geometry.h"
enum { CLOCK = (int)0xf2000002, CARD_EVENTS = 4 };

/* ---- pictures and the clock ---- */
void ticks_more(void) { ticks_high++; }
void picture_start(void) {
    interrupts_off();
    ticks_event = event_open(0xf2000002u, 2, 0x1000, KEEP(ticks_more, 0x80052450)); event_on(ticks_event);
    clock_set(0xf2000002u, 0xffff, 0x1000); clock_start(0xf2000002u);
    interrupts_on();
    geometry_start(); chip_reset(0);
    wait_picture(); display_dark(1); view_reset();
    average_scales(0x555, 0x400);                      /* a third and a quarter */
}
void picture_stop(void) { chip_reset(1); interrupts_off(); event_close(ticks_event); interrupts_on(); }

/* ---- controllers: their answers come into pad_data by themselves ---- */
void pads_start(void) { pads_room_set(&pad_data[0], sizeof pad_data[0], &pad_data[1], sizeof pad_data[1]); pads_begin(); pads_clear_interrupt(0); }
void pads_stop(void) { pads_end(); }
/* the number a controller gives for what it is */
s32 pad_maker(s32 port) { const u8 *p = pad_data[port].b; if (p[0]) return 0; if (p[1] != 0x80) return p[1]; return p[2] ? 0 : p[3]; }
s32 pad_kind(s32 port) { u8 *data; const PadType *t = pad_type(port, &data); return t ? t->b[1] : 255; }
/* Buttons, a bit each. From bit 16 on: the parts that can be pressed more or less, when they are pressed enough */
u32 pad_held(s32 port) {
    u8 *data; const PadType *t = pad_type(port, &data); u32 held = 0;
    if (!t || t->b[1] == 0) return 0;
    if (t->b[2] != 255) held = (u32)(data[t->b[2]] ^ 255) << 8;
    if (t->b[3] != 255) held |= data[t->b[3]] ^ 255;
    if (t->b[1] == 1) return held;
    for (int i = 0; i < 8; i++) { const u8 *part = &t->b[4 + i * 4]; if (part[0] && data[part[1]] > 32) held |= (u32)(part[2] | part[3] << 8) | 0x10000u << i; }
    return held;
}
static u8 axis_of(s32 port, s32 n, u8 **data) { const PadType *t; if (n < 0 || n >= 8) return 0; t = pad_type(port, data); return t && t->b[1] == 2 ? t->b[36 + n] : 0; }
/* how far, 0 to 255. How to read it: 2: from the middle up, 3: from the middle down; 4: the other way round */
s32 pad_axis(s32 port, s32 n) {
    u8 *data; u8 how = axis_of(port, n, &data); s32 v;
    if (!how) return 0;
    v = data[how >> 3 & 7];
    if ((how & 3) == 2) v = (v - 128) * 2; else if ((how & 3) == 3) v = (128 - v) * 2;
    if (how & 4) v = 255 - v;
    return v > 255 ? 255 : v < 0 ? 0 : v;
}
s32 pad_axis_kind(s32 port, s32 n) { u8 *data; return axis_of(port, n, &data) >> 6; }

/* ---- memory cards: the answer to a question comes as one of four events ---- */
static const u32 card_event_kinds[CARD_EVENTS] = { 4, 0x8000, 0x100, 0x2000 };            /* done, wrong, nothing there, a new card */
void card_start(const char *prefix) {
    card_prefix = prefix; card_prefix_length = text_length(prefix);
    frame_wait(0); cards_begin(1); cards_go(); pads_clear_interrupt(0); card_files_start(); cards_by_themselves(0);
    interrupts_off();
    for (int i = 0; i < CARD_EVENTS; i++) card_events[i] = event_open(0xf4000001u, card_event_kinds[i], 0x2000, 0);
    for (int i = 0; i < CARD_EVENTS; i++) event_on(card_events[i]);
    interrupts_on();
}
void card_stop(void) {
    interrupts_off();
    for (int i = 0; i < CARD_EVENTS; i++) event_off(card_events[i]);
    for (int i = 0; i < CARD_EVENTS; i++) event_close(card_events[i]);
    interrupts_on();
    cards_end();
}
s32 card_answer(void) { for (int i = 0; i < CARD_EVENTS; i++) if (event_test(card_events[i]) == 1) return i; return -1; }
s32 card_wait(void) { s32 r; while ((r = card_answer()) < 0) moment(); return r; }
void card_forget(void) { for (int i = 0; i < CARD_EVENTS; i++) event_test(card_events[i]); }
void card_watch(CardWatch *w, s32 port) { w->port = port; w->state = 0; }
/* asks and looks at the answer in turns, without waiting */
s32 card_is_there(CardWatch *w) {
    s32 r;
    if (w->state == 0) { if (!card_ask(w->port)) return 0; w->state = 1; return 1; }
    if (w->state != 1 || (r = card_answer()) < 0) return 1;
    w->state = 0;
    return r == 0 || r == 3;
}
/* 0: the same card as before, 1: another one, 2: none, 3: it does not work, 4: it has to be prepared first */
s32 card_state(s32 port) {
    s32 is_new = card_was_bad, r;
    card_was_bad = 0;
    for (int tries = 4;; tries--) {
        card_forget(); while (card_ask(port) != 1) moment();
        r = card_wait();
        if (r == 0 && !is_new) return 0;
        if (r == 1) { if (!tries) return 3; continue; }
        if (r == 2) { if (!tries) return 2; continue; }
        if (r == 3) { is_new = 1; while (card_clear(port) != 1) moment(); }
        card_forget(); while (card_read_head(port) != 1) moment();
        r = card_wait();
        if (r == 0) return 1;
        if (r == 3) { card_was_bad = 1; return 4; }
        if (!tries) { card_was_bad = 1; return 3; }
    }
}
