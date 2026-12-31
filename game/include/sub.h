/* Submarine-X: two fleets hidden on fields of 10 by 10 squares, against the computer or through the link cable. */
#ifndef SUB_H
#define SUB_H
#include "bonus.h"
#define MODEL_SHIFT 2
#define VIEW_HEIGHT -0x800
#define DISC_MODE 4
typedef struct Actor Actor;
enum { K_NONE, K_MODEL, K_PICTURE, K_SPLASH, K_CLEAR };                                /* how a thing is drawn */
/* what a new thing begins with */
typedef struct { u32 flags; s16 drawn, unused_6; void (*step)(void *); s16 x, y, z, unused_12, picture; s16 size_x, size_y, size_z, unused_1c, unused_1e; } Kind;
struct Actor {
    Actor *next, *before, *list, *last;     /* a list's own entry uses `last` and `next` only */
    u32 number, unused_14, unused_18; s32 out;                          /* 10 14 18 1c */
    u32 flags; s16 drawn, turn, whose, unused_2a, second, unused_2e;      /* 20 24 26 28 2a 2c 2e */
    void (*step)(void *); u32 unused_34;    /* 30 34 */
    Vertex at;                              /* 38 */
    union {
        struct { Vertex size, unused_48, speed; s32 unused_58, unused_5c, timer, step_timer, turns; };          /* 40 48 50 58 5c 60 64 68 */
        struct { s16 left[4], goals[9][2]; };                                                                      /* the moving eye: see flight_start */
    };
    s32 model;                              /* 6c */
    s16 stock, film_end, film_at, film_timer, picture, unused_7a, unused_7c, unused_7e; /* 70 .. 7e */
    s16 aim_x, aim_y, x, y, grow_out, grow_up, phase, unused_8e;                        /* 80 .. 8e: x and y are squares of the field */
};
enum { A_GONE = 2, A_FILM = 0x10 };
typedef struct { u8 flags, unit, unused[2]; } Square;                                   /* unit: 0 for none, else its number plus one */
typedef Square Column[32];
typedef s16 Goal[2];                                                                    /* how quickly, and where to */
enum { Q_EDGE = 1, Q_TAKEN = 2, Q_HIT = 8 };
typedef struct { s32 turned; s16 w, h; const u8 *shape; } UnitKind;
typedef struct { s32 turned; s16 x, y, which, unused_a, w, h; s32 left; } Unit;         /* left: squares not hit yet */
typedef struct { s16 *value; s32 count; const char *text; } MenuRow;                  /* 32 letters for every value */
typedef struct { s16 tone, note; } SoundTone;
enum { S_TEST_BEGIN, S_TEST, S_PLACE_BEGIN, S_PLACE, S_RIVAL_BEGIN, S_RIVAL, S_ATTACK_BEGIN, S_ATTACK, S_TITLE_BEGIN, S_TITLE, S_DICE_BEGIN, S_DICE, S_RULES_BEGIN, S_RULES,
       S_WAIT_BEGIN, S_WAIT, S_QUIT_BEGIN, S_QUIT, S_LINK_ERROR, S_LINK_GONE };
enum { F_ATTACK_DONE = 1, F_RIVAL_DONE = 2, F_FLYING = 4, F_ARRIVED = 8, F_BOMB = 0x10, F_OVER = 0x20, F_WAIT = 0x40 };                /* game_flags */
enum { P_L2 = 1, P_R2 = 2, P_L1 = 4, P_R1 = 8, P_START = 0x800, P_UP = 0x1000, P_RIGHT = 0x2000, P_DOWN = 0x4000, P_LEFT = 0x8000, P_YES = 0x60, P_NO = 0x90 };   /* pads: the other player's in the upper half */
#include "sub_functions.h"
#endif
