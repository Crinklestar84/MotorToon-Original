/* What the ten tracks (and Grand Prix R's) share for the parts that move: lights, films, movers, things that fly along a path.
   Each track's own file from the disc brings the colours and the places; it is loaded at track_room, and what changes is kept there too. */
#ifndef TRACK_H
#define TRACK_H
#include "game.h"
#define here(type, at) (*(type *)(track_room + ((at) - 0x801f2000)))

/* ---- colours in the picture memory ---- */
/* Rows of 16 colours used one after the other; all of them together take time / 60 seconds */
typedef struct { const u16 (*colours)[16]; s16 x, y; u8 count, first, time; s8 forward; u8 wait_first, wait, left, now; } Film;
void film_start(Film *f);
void film_step(Film *f);
void films_start(Film *f, int n);
void films_step(Film *f, int n);
/* Two lamps that get brighter and darker, and one film */
typedef struct { u16 lamps[2][16], other[4][16]; const void *game; Film film; } TrackColours;
typedef struct { s32 level, step; u16 colours[16]; } Glow;
void lamps_start(TrackColours *c, Glow *g);
void lamps_step(TrackColours *c, Glow *g);
/* A place in the picture memory that gets one of several pictures from elsewhere in it; and a second place that follows */
typedef struct { s16 x, y; } Spot;
typedef struct { Spot to, size; const Spot *from; } Slide;
typedef struct { u8 now, count, left, wait; Slide first, second; u8 time, wait_first, unk1e[2]; } Slides;
void slides_start(Slides *s, int n);
void slides_step(Slides *s, int n);

/* ---- movers: numbers that change with time, in a list ---- */
typedef struct Mover {
    struct Mover *next; void (*restart)(void *), (*step)(void *);
    s32 now, speed;                              /* a Spin has only these */
    union { struct { s32 least, most, first_speed, wait, first_wait; } swing; struct { s32 wait, pull, first_wait, most; } pendulum; } u;
} Mover;
#define SPIN_SIZE 20
#define PENDULUM_SIZE 36
#define SWING_SIZE 40
/* where the original keeps its functions for movers, see KEEP */
typedef struct { Mover **first; u32 code; } Movers;
void spin_add(const Movers *list, Mover *m, s32 speed);                                        /* an angle that goes round */
void swing_add(const Movers *list, Mover *m, s32 from, s32 to, s32 speed, s32 wait);           /* back and forth, evenly */
void pendulum_add(const Movers *list, Mover *m, s32 pull, s32 most, s32 wait);
void movers_restart(const Movers *list);
void movers_step(const Movers *list);

/* ---- flying along a path ---- */
typedef struct { Position now; s32 time, speed, count; const PathPoint *path; } Flight;
void flight_start(Flight *f, const PathPoint *path, s32 count, s32 seconds);
void flight_round(Flight *f);
void flight_there_and_back(Flight *f);
const Position *flight_now(Flight *f);

/* ---- what the track brings along: models and paths, one after the other ---- */
typedef struct { const u8 *at; } Extra;
Model *extra_model(Extra *e);
const PathPoint *extra_path(Extra *e, s32 *count);

/* ---- what the game calls ---- */
typedef struct { void (*start)(void), (*step)(void), (*part)(s32), (*draw)(void); s32 (*echo)(s32); u32 original[5]; } TrackCode;      /* original: see KEEP */
void track_hooks_set(TrackHooks *to, const TrackCode *code, TrackColours *c);

/* ---- drawing ---- */
s32 near_camera(s32 x, s32 z, s32 y, s32 distance);
void turn_by(const Position *p);                 /* nose, bank, heading */
void matrix_push_at(const Position *p);

typedef struct { s32 from, to; } Tunnel;
#define LEAST (-2147483647 - 1)
#define MOST 2147483647
s32 in_tunnel(const Tunnel *t, int n, s32 distance);
#define IN_TUNNEL(tunnels, distance) in_tunnel(tunnels, (int)(sizeof tunnels / sizeof *tunnels), distance)
#define SPIN(seconds) (4096 / (PER_SECOND * (seconds)))          /* once round in that time */
#define TRACK(name) void name##_open(TrackHooks *to); void name##_start(void); void name##_step(void); void name##_part(s32 part); void name##_draw(void); s32 name##_echo(s32 distance);
TRACK(island) TRACK(night) TRACK(fly) TRACK(gulliver) TRACK(horror) TRACK(island_r) TRACK(night_r) TRACK(fly_r) TRACK(gulliver_r) TRACK(horror_r) TRACK(grand_prix_r)
#endif
