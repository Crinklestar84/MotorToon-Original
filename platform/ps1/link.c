/* PS1: the cable between two consoles. Words of six bytes go through it, each with a byte that says who it is for and a sum.
   Another console gives its own version of this file: the same functions over its network. */
#ifdef BONUS
#include "bonus_game.h"
#else
#include "game.h"
#define LINK_PATIENCE 31                    /* how many pictures one side waits for the other */
#endif
#include "callback.h"
#include "moment.h"
enum { OFF = -2, CABLE_OUT = -3, LOST = -4, REFUSED = -1, WAITING = 0, LINKED = 1 };
enum { FOR_LINK = 0x80, SPEED = 0x1fa400 };
static s32 sent_all(void) { return serial_do(3, 0, 0); }
static void ring_clear(void) { interrupts_off(); link_get = 0; link_put = 0; interrupts_on(); }

void link_write(u8 who_for, const u8 *word) {
    u32 sum = who_for;
    for (int i = 0; i < 6; i++) { link_out[i] = word[i]; sum += word[i]; }
    link_out[6] = who_for; link_out[7] = (u8)sum;
    while (!sent_all()) moment();
    interrupts_off(); file_write(link_file_out, link_out, 8); interrupts_on();
}
/* a word with the name of the program */
void link_greet(const char *word) {
    u8 w[6]; w[0] = (u8)word[0]; w[1] = (u8)word[1];
    for (int i = 0; i < 4; i++) w[2 + i] = link_name[i];
    link_write(FOR_LINK, w);
}
/* called when a word has come in */
void link_received(void) {
    if (link_in[6] & FOR_LINK) {
        u32 sum = 0;
        for (int i = 0; i < 8; i++) link_order[i] = link_in[i];
        for (int i = 0; i < 7; i++) sum += link_order[i];
        if (link_order[7] == (u8)sum && link_order[0] == 'D' && link_order[1] == 'O') link_now = WAITING;     /* DOWN: the other one stops */
    } else {
        for (int i = 0; i < 8; i++) link_ring[link_put][i] = link_in[i];
        if (++link_put == link_get) link_get++;
    }
    file_read(link_file_in, link_in, 8);
}
void link_failed(void) { link_now = CABLE_OUT; serial_do(2, 0, 0); }

void link_start(const char *name) {
    for (int i = 0; i < 4; i++) link_name[i] = (u8)name[i];
    interrupts_off();
    link_event_in = event_open(0xf000000bu, 0x400, 0x1000, KEEP(link_received, 0x800505d8));
    link_event_failed = event_open(0xf000000bu, 0x8000, 0x1000, KEEP(link_failed, 0x800506e4));
    serial_add();
    link_file_out = file_open("sio:", 2); link_file_in = file_open("sio:", 0x8001);
    serial_do(1, 3, SPEED);
    event_on(link_event_in); event_on(link_event_failed);
    interrupts_on();
    link_now = WAITING; link_greeted = 0; link_get = 0; link_put = 0; link_order[6] = 0;
    file_read(link_file_in, link_in, 8);
}
void link_stop(void) {
    if (link_now == OFF) return;
    if (sent_all()) link_write(FOR_LINK, (const u8 *)"DOWN  ");
    file_close(link_file_in); file_close(link_file_out);
    interrupts_off();
    event_off(link_event_in); event_off(link_event_failed); event_close(link_event_in); event_close(link_event_failed);
    interrupts_on();
    serial_remove();
    link_now = OFF;
}
static s32 is_same_name(const u8 *w) { return w[2] == link_name[0] && w[3] == link_name[1] && w[4] == link_name[2] && w[5] == link_name[3]; }
/* called for every picture: both sides say 01, answer 02 and then LINKED */
void link_step(void) {
    u8 w[8]; u32 sum = 0;
    if (link_now == OFF) return;
    if (link_now != LINKED && !link_greeted) { link_greeted = 1; if (sent_all()) { link_greet("01    "); return; } }
    if (!(link_order[6] & FOR_LINK)) return;
    interrupts_off(); for (int i = 0; i < 8; i++) w[i] = link_order[i]; link_order[6] = 0; interrupts_on();
    for (int i = 0; i < 7; i++) sum += w[i];
    if (w[7] != (u8)sum) return;
    if (w[0] == '0' && w[1] == '1') { link_greet("02    "); if (!is_same_name(w)) link_now = REFUSED; }
    else if (w[0] == '0' && w[1] == '2') {
        if (is_same_name(w)) { link_write(FOR_LINK, (const u8 *)"LINKED"); ring_clear(); link_now = LINKED; } else link_now = REFUSED;
    } else if (w[0] == 'L' && w[1] == 'I' && link_now != LINKED) { ring_clear(); link_now = LINKED; }
}
void link_restart(void) {
    s32 was = link_now;
    interrupts_off(); link_now = WAITING; link_greeted = 0; link_get = 0; link_put = 0; link_order[6] = 0; interrupts_on();
    if (was == CABLE_OUT) file_read(link_file_in, link_in, 8);
}
s32 link_state(void) { return link_now; }

s32 link_say(const char *word) {
    if (link_now != LINKED) return 0;
    link_write(0, (const u8 *)word);
    for (s32 n = 0x7ff; !sent_all(); n--) { if (!n) { link_now = LOST; return 0; } moment(); }
    return 1;
}
/* the next word that has come in, if any */
s32 link_hear(u8 *word) {
    u32 sum = 0; u8 told;
    if (link_now != LINKED || link_get == link_put) return 0;
    if (!word) return 1;
    interrupts_off();
    for (int i = 0; i < 7; i++) sum += link_ring[link_get][i];
    for (int i = 0; i < 6; i++) word[i] = link_ring[link_get][i];
    told = link_ring[link_get][7]; link_get++;
    interrupts_on();
    if (told != (u8)sum) link_now = LOST;
    return 1;
}
static void number_word(char *w, char a, char b, u32 v) { w[0] = a; w[1] = b; w[2] = (char)(v >> 24); w[3] = (char)(v >> 16); w[4] = (char)(v >> 8); w[5] = (char)v; }
/* waits for a word with a number; gives up after `most` pictures */
static u32 number_wait(char a, char b, u32 most) {
    u32 began = (u32)frame_wait(-1); u8 w[6];
    for (;;) {
        if (link_now != LINKED) return 0;
        if (link_hear(w) && w[0] == (u8)a && w[1] == (u8)b) return (u32)w[2] << 24 | (u32)w[3] << 16 | (u32)w[4] << 8 | w[5];
        if ((u32)frame_wait(-1) - began >= most) link_now = LOST;
        moment();
    }
}
void link_send(u32 v) { char w[6]; if (link_now != LINKED) return; number_word(w, 'I', 'P', v); link_say(w); }
u32 link_receive(void) { return number_wait('I', 'P', LINK_PATIENCE); }
/* both sides say the same word and go on together */
s32 link_meet(const char *word) {
    u32 began = (u32)frame_wait(-1); u8 w[6];
    link_say(word);
    for (;;) {
        if (link_now != LINKED) return -1;
        if (link_hear(w)) { int i = 0; while (i < 6 && w[i] == (u8)word[i]) i++; if (i == 6) return 0; }
        if ((u32)frame_wait(-1) - began >= 601) link_now = LOST;
        moment();
    }
}
u32 link_swap(u32 v) { char w[6]; number_word(w, 'C', 'O', v); link_say(w); return number_wait('C', 'O', 601); }
/* which of the two is the first: 0 or 1, -1 when the other one is gone */
s32 link_draw_lots(void) {
    while (link_now == LINKED) { s32 mine = ticks_low(0xf2000002u), other = (s32)link_swap((u32)mine); if (mine != other) return other < mine; }
    return -1;
}
