/* Gulliver's country, the second track */
#include "track.h"
typedef struct { Position place; u32 wings[PENDULUM_SIZE / 4]; } Bird;                       /* wings: a Mover */
#define WINGS(b) ((Mover *)(void *)(b)->wings)
typedef s32 Spot3[3];
#define colours here(TrackColours, 0x801f3b90)
#define glows (&here(Glow, 0x801f3cc0))
#define films (&here(Film, 0x801f3b80))
#define slides (&here(Slides, 0x801f3aa0))
#define first_mover here(Mover *, 0x801f3940)
#define birds (&here(Bird, 0x801f3944))
#define turning_model here(Model *, 0x801f3a70)
#define turning_places (&here(const Spot3, 0x801f3a74))
#define bird_model here(Model *, 0x801f3a98)
#define circling_model here(Model *, 0x801f3a9c)
#define mover(at) (&here(Mover, at))
#define TURNING mover(0x801f3c70)
#define CIRCLING mover(0x801f3c88)
#define BACKWARDS mover(0x801f3ca0)
static Movers movers(void) { Movers m; m.first = &first_mover; m.code = 0x801f2c30; return m; }
void gulliver_r_start(void) {
    Movers m = movers();
    lamps_start(&colours, glows);
    if (!bird_model) { Extra e = {track_extra}; bird_model = extra_model(&e); circling_model = extra_model(&e); turning_model = extra_model(&e); }
    if (first_mover) movers_restart(&m);
    else {
        for (int i = 0; i < 5; i++) pendulum_add(&m, WINGS(&birds[i]), 401408 / (PER_SECOND / 10), 682, i * 100);
        spin_add(&m, CIRCLING, -SPIN(4)); spin_add(&m, BACKWARDS, -SPIN(8)); spin_add(&m, TURNING, SPIN(10));
    }
    slides_start(slides, 7); films_start(films, 1);
}
void gulliver_r_step(void) { Movers m = movers(); lamps_step(&colours, glows); movers_step(&m); slides_step(slides, 7); films_step(films, 1); }
void gulliver_r_part(s32 part) { if (part == 0) matrix_turn_z(BACKWARDS->now); }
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
void gulliver_r_draw(void) {
    for (int i = 0; i < 5; i++) bird_draw(&birds[i]);
    for (int i = 0; i < 3; i++) windmill_draw(turning_places[i], TURNING->now);
    if (near_camera(-13078, 51736, 3176, 40960)) {
        matrix_push(); matrix_move(-13078, 51736, 3176); matrix_turn_y(CIRCLING->now); matrix_move(0, 0, -2913); model_draw(circling_model, 0, 0); matrix_pop();
    }
}
s32 gulliver_r_echo(s32 distance) { static const Tunnel tunnels[] = {{99244, 113471}, {245693, 251546}, {269277, 271775}, {323709, 375588}, {393577, 394746}}; return IN_TUNNEL(tunnels, distance); }
static const TrackCode code = {gulliver_r_start, gulliver_r_step, gulliver_r_part, gulliver_r_draw, gulliver_r_echo, {0x801f2000u, 0x801f2348u, 0x801f23c8u, 0x801f2400u, 0x801f28ccu}};
void gulliver_r_open(TrackHooks *to) { track_hooks_set(to, &code, &colours); }
