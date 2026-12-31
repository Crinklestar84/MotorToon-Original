/* See gamepad.h. The game does the rest itself: its menu Options, controller, sets sensitivity, middle and buttons. */
#include "gamepad.h"
#include "../platform/pc/pc.h"
enum { NEGCON_A = 0x20, NEGCON_B = 0x10, NEGCON_L = 4, NEGCON_R = 8, SELECT = 0x100, START = 0x800,        /* as the game sees them; host_pad's order has the two bytes the other way round */
       REST = 4000, PULLED = 1500, CAR_SPEED = 0x98, REVERSE_SET = 10, WAIT = 12, PEDAL_FROM = 24, PEDAL_FULL = 143 };
static const struct { const char *file; u32 car, settings; } places[] = { {"SCUS_943.55", 0x800dc210, 0x800e4584}, {"R.EXE", 0x800d55d0, 0x800ddbb4} };     /* cars, pad_settings: game/globals.txt, and what tools/second.py makes of it */
static int place(void) { for (int i = 0; i < 2; i++) if (game_now && !strcmp(game_now->file, places[i].file)) return i; return -1; }
int stick_only_steers;                                  /* set by game/pads.c */
int gamepad_can_steer(void) { return place() >= 0; }

/* -4096 to 4096: nothing near the middle, finer at first, all of it at the edge */
static int curved(int v) {
    int a = v < 0 ? -v : v; if (a > 32000) a = 32000; if (a <= REST) return 0;
    a = (a - REST) * 4096 / (32000 - REST); a = (a + a * a / 4096) / 2;
    return v < 0 ? -a : a;
}
static u8 pedal(int v) { return v <= PULLED ? 0 : (u8)(PEDAL_FROM + (v - PULLED) * (PEDAL_FULL - PEDAL_FROM) / (32767 - PULLED)); }

u32 gamepad_step(const Gamepad *g, u8 *four) {
    static int cross, stopped, backwards;
    int at = place(), b = g->buttons, steer = curved(g->x), way = !!(b & GP_RIGHT) - !!(b & GP_LEFT); u32 held = 0;
    if (at < 0) return 0;
    /* the cross goes over in a sixth of a second, as steering with buttons does in the game */
    cross = way ? cross * way < 0 ? 0 : cross + way * 410 : 0; if (cross > 4096) cross = 4096; if (cross < -4096) cross = -4096;
    if (way) steer = cross;
    if (b & GP_A) held |= NEGCON_A;
    if (b & GP_B) held |= NEGCON_B;
    if (b & (GP_X | GP_LB)) held |= NEGCON_L;
    if (b & (GP_Y | GP_RB)) held |= NEGCON_R;
    if (b & GP_BACK) held |= SELECT;
    if (b & GP_START) held |= START;
    if (b & GP_UP || g->y < -16000) held |= 0x1000;
    if (b & GP_RIGHT || (g->x > 16000 && !stick_only_steers)) held |= 0x2000;
    if (b & GP_DOWN || g->y > 16000) held |= 0x4000;
    if (b & GP_LEFT || (g->x < -16000 && !stick_only_steers)) held |= 0x8000;
    four[0] = (u8)(128 + steer * 64 / 4096);            /* with the game's usual sensitivity 64 is all of it */
    four[1] = pedal(g->rt); four[2] = pedal(g->lt); four[3] = 0;
    /* the left trigger brakes, and when the car stands goes backwards */
    if (!four[2] || four[1]) stopped = backwards = 0;
    else {
        s32 speed = (s32)rd32(places[at].car + CAR_SPEED);
        if (!backwards) { if (speed > 0) stopped = 0; else if (++stopped > WAIT) backwards = 1; }      /* for a moment the car can still show a little speed forwards */
        if (backwards) { four[2] = 0; held |= rd16(places[at].settings + REVERSE_SET * 2); }
    }
    return (held >> 8 | held << 8) & 0xffff;            /* host_pad's order */
}
