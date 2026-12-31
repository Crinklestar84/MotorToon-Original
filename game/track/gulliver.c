/* Gulliver's country: birds, turning things and a waterfall */
#include "track.h"
typedef struct { Position place; u32 wings[PENDULUM_SIZE / 4]; } Bird;                       /* wings: a Mover */
#define WINGS(b) ((Mover *)(void *)(b)->wings)
typedef s32 Spot3[3];
#define colours here(TrackColours, 0x801f3c10)
#define glows (&here(Glow, 0x801f3d60))
#define films (&here(Film, 0x801f3bfc))
#define slides (&here(Slides, 0x801f3b3c))
#define first_mover here(Mover *, 0x801f39e0)
#define turning_model here(Model *, 0x801f39e4)
#define turning_places (&here(const Spot3, 0x801f39e8))
#define birds (&here(Bird, 0x801f3a0c))
#define bird_model here(Model *, 0x801f3b38)
#define mover(at) (&here(Mover, at))
#define BACKWARDS mover(0x801f3cf0)
#define FORWARDS mover(0x801f3d08)
#define ROCKING mover(0x801f3d20)
#define TURNING mover(0x801f3d48)
static Movers movers(void) { Movers m; m.first = &first_mover; m.code = 0x801f2ce0; return m; }
/* the waterfall is 8 dots wide in the picture memory, 256 high: it moves down by 16, with a copy beside it */
static void waterfall_step(void) { picture_copy(568, 0, 8, 256, 560, 0); picture_copy(560, 0, 8, 240, 568, 16); picture_copy(560, 240, 8, 16, 568, 0); }
void gulliver_start(void) {
    Movers m = movers();
    lamps_start(&colours, glows);
    if (!turning_model) { Extra e = {track_extra}; turning_model = extra_model(&e); bird_model = extra_model(&e); }
    if (first_mover) movers_restart(&m);
    else {
        spin_add(&m, BACKWARDS, -SPIN(5)); spin_add(&m, FORWARDS, SPIN(3)); pendulum_add(&m, ROCKING, 401408 / (PER_SECOND * 10), 682, 0); spin_add(&m, TURNING, SPIN(2));
        for (int i = 0; i < 5; i++) pendulum_add(&m, WINGS(&birds[i]), 401408 / (PER_SECOND / 15), 682, i * 100);
    }
    slides_start(slides, 6); films_start(films, 1);
}
void gulliver_step(void) { Movers m = movers(); lamps_step(&colours, glows); movers_step(&m); slides_step(slides, 6); films_step(films, 1); waterfall_step(); }
void gulliver_part(s32 part) {
    switch (part) {
    case 0: matrix_turn_z(BACKWARDS->now); break;
    case 1: matrix_turn_z(FORWARDS->now); break;
    case 2: matrix_turn_x(ROCKING->now); break;
    }
}
static void bird_draw(const Bird *b) {
    const Position *p = &b->place; s32 wings = ((const Mover *)(const void *)b->wings)->now;
    if (!near_camera(p->x, p->z, p->y, 40960)) return;
    matrix_push(); matrix_move(p->x, p->z, wings * 100 / 341 + p->y); matrix_turn_y(p->bank); matrix_turn_x(p->nose); matrix_turn_z(p->heading);
    model_draw(bird_model, 0, 0);
    matrix_push(); matrix_turn_y(wings); model_draw(bird_model, 1, 0); matrix_pop();
    matrix_push(); matrix_turn_y(-wings); model_draw(bird_model, 2, 0); matrix_pop();
    matrix_pop();
}
static void windmill_draw(const s32 at[3], s32 turn) {
    if (!near_camera(at[0], at[1], at[2], 40960)) return;
    matrix_push(); matrix_move(at[0], at[1], at[2]); matrix_turn_z(turn); model_draw(turning_model, 0, 0); matrix_pop();
}
void gulliver_draw(void) {
    for (int i = 0; i < 3; i++) windmill_draw(turning_places[i], TURNING->now);
    for (int i = 0; i < 5; i++) bird_draw(&birds[i]);
}
s32 gulliver_echo(s32 distance) { static const Tunnel tunnels[] = {{88040, 137395}, {189476, 193395}, {209845, 215130}, {234236, 235415}}; return IN_TUNNEL(tunnels, distance); }
static const TrackCode code = {gulliver_start, gulliver_step, gulliver_part, gulliver_draw, gulliver_echo, {0x801f2148u, 0x801f24dcu, 0x801f2568u, 0x801f2600u, 0x801f29a0u}};
void gulliver_open(TrackHooks *to) { track_hooks_set(to, &code, &colours); }
