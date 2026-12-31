/* Tank Combat: two tanks on a field of 16 by 16 squares, against the computer or through the link cable. */
#ifndef TANK_H
#define TANK_H
#include "bonus.h"
#define MODEL_SHIFT 3                                                                                         /* how many distances share a place in the list of what is drawn */
#define VIEW_HEIGHT -0x1000
#define DISC_MODE 0
/* how far a thing reaches from its middle, to each side */
typedef struct { s16 z0, z1, x0, x1, y0, y1; } Reach;
typedef struct Actor Actor;
/* what a new thing begins with */
typedef struct {
    u32 flags; s32 shape; void (*step)(void *); s16 x, y, z, spare; const Reach *reach; s32 picture, colour; s16 size, colours;
} Kind;
struct Actor {
    Actor *next, *before, *list, *last;     /* a list's own entry uses `last` and `next` only */
    u32 number, flags; s32 colour, stock;    /* 10 14 18 1c */
    s32 power, timer, step_timer, bounces;  /* 20 24 28 2c */
    s16 picture, which; s32 phase; void (*step)(void *); s32 out;       /* 30 32 34 38 3c */
    Actor *owner, *hit, *near; const char *text;                        /* 40 44 48 4c */
    Vertex at, speed, old, turn, seen;      /* 50 58 60 68 70 */
    const s16 *film; Reach reach; s32 room; /* 78 7c 88 */
    s16 turning, driving;                   /* 8c 8e */
    s16 shots_most, shots, shaking, a96, ammo, wait, mine, film_at; /* 90 .. 9e */
    s16 a0, a2, a4, film_timer, a8, size, colours, shape, strength, b2; /* a0 .. b2 */
};
enum { A_HIT = 1, A_GONE = 2, A_AIMING = 4, A_SECOND = 8, A_SHOT = 0x20, A_TANK = 0x40, A_FROM_SECOND = 0x80, A_FROM_FIRST = 0x100, A_STANDING = 0x200,
       A_OVER = 0x1000, A_FILM = 0x2000, A_EXTRA = 0x8000, A_WATCHED = 0x10000, A_WIDE = 0x20000, A_DAMAGED = 0x40000, A_READY = 0x80000, A_RINGS_LOW = 0x100000, A_RINGS_HIGH = 0x200000, A_LOST = 0x400000 };
typedef struct { s32 turn, drive, shot, high_shot, missile, fast; } TankData;         /* how quick a tank and its shots are */
typedef struct { s32 *value; s32 count; const char *text; } MenuRow;                  /* 32 letters for every value */
typedef struct { u8 program, tone, note, spare; } SoundTone;
#define A_LANDED 0x80000000u
enum { S_BEGIN, S_PLAY, S_VIEW_BEGIN, S_VIEW, S_TEST_BEGIN, S_TEST, S_RESULT_BEGIN, S_RESULT, S_STAGE_BEGIN, S_STAGE, S_OVER_BEGIN, S_OVER, S_CHOOSE_BEGIN, S_CHOOSE, S_EDIT_BEGIN, S_EDIT,
       S_CARD_BEGIN, S_CARD, S_MENU_BEGIN, S_MENU, S_TITLE_BEGIN, S_TITLE, S_WAIT_BEGIN, S_WAIT, S_QUIT_BEGIN, S_QUIT, S_CONTROLS_BEGIN, S_CONTROLS, S_NONE, S_NONE_, S_LINK_ERROR, S_LINK_GONE };
enum { F_NEW_WORDS = 0x20, F_BEGUN = 0x10, F_NO_CLEAR = 0x40, F_NO_FRAME = 0x80 };                       /* game_flags */
enum { P_SELECT = 1, P_START = 0x800, P_UP = 0x1000, P_RIGHT = 0x2000, P_DOWN = 0x4000, P_LEFT = 0x8000, P_YES = 0x60, P_NO = 0x90 };         /* pads: the other player's in the upper half */
typedef struct { s32 *value; const char *text; s16 count, step; } TestRow;
#include "tank_functions.h"
#endif
