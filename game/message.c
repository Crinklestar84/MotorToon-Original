/* Messages in the middle of the screen during a race */
#include "game.h"
enum { YELLOW = 0x00ffff, RED = 0x2020ff, WHITE = 0xffffff };          /* 0xBBGGRR */

#ifndef GP_R
void message_show(s32 time, s32 x, s32 y, s32 unk, u32 colour, const char *text) {
    message.time = time; message.x = (s16)x; message.y = (s16)y; message.style = unk; message.colour = colour;
    text_copy(message.text, text);
}
#endif
#ifdef GP_R
enum { STYLE = 8 };
#else
enum { STYLE = 0 };
#endif
static void show(u32 colour, const char *text) { if (!is_replay()) message_show(TIME(90), 160, 64, STYLE, colour, text); }   /* 3 seconds */

/* How far the player is behind (+) or ahead (-) */
void message_gap(s32 t) {
    if (is_replay()) return;
    s32 sign = time_text_signed(gap_text, t);
    show(sign == 0 ? WHITE : sign > 0 ? RED : YELLOW, gap_text);
}
#ifdef GP_R                                  /* Grand Prix R only shows the times */
void message_leader(void) {}
void message_your_point(void) {}
void message_rival_point(void) {}
void message_your_match(void) {}
void message_rival_match(void) {}
void message_deuce(void) {}
void message_advantage(void) {}
void message_behind(void) {}
void message_sudden_death(void) {}
#else
void message_leader(void) { show(YELLOW, "Leader"); }
void message_your_point(void) { show(YELLOW, "Your Point"); }
void message_rival_point(void) { show(RED, "Rival's Point"); }
void message_your_match(void) { show(YELLOW, "Match Point"); }
void message_rival_match(void) { show(RED, "Match Point"); }
void message_deuce(void) { show(WHITE, "Deuce"); }
void message_advantage(void) { show(YELLOW, "Advantage"); }
void message_behind(void) { show(RED, "Behind"); }
void message_sudden_death(void) { show(WHITE, "Sudden Death"); }
#endif
