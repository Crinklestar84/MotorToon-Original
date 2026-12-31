/* The amusement park at night, the second track */
#include "track.h"
#define colours here(TrackColours, 0x801f3330)
#define glows (&here(Glow, 0x801f3490))
#define first_mover here(Mover *, 0x801f3320)
#define seat here(Model *, 0x801f3324)
#define back_path here(const PathPoint *, 0x801f3328)
#define back_model here(Model *, 0x801f332c)
#define back_count here(s32, 0x801f3464)
#define back_flight here(Flight, 0x801f3468)
#define mover(at) (&here(Mover, at))
#define TURNING mover(0x801f3410)
#define BIG_WHEEL mover(0x801f3428)
#define ROCKING mover(0x801f3440)
static Movers movers(void) { Movers m; m.first = &first_mover; m.code = 0x801f29d0; return m; }
void night_r_start(void) {
    Movers m = movers();
    lamps_start(&colours, glows);
    if (!seat) { Extra e = {track_extra}; seat = extra_model(&e); back_model = extra_model(&e); back_path = extra_path(&e, &back_count); }
    if (first_mover) movers_restart(&m);
    else { spin_add(&m, TURNING, SPIN(10)); spin_add(&m, BIG_WHEEL, SPIN(20)); pendulum_add(&m, ROCKING, 1338, 1365, 0); }
    flight_start(&back_flight, back_path, back_count, 40);
}
void night_r_step(void) { Movers m = movers(); lamps_step(&colours, glows); movers_step(&m); flight_there_and_back(&back_flight); }
void night_r_part(s32 part) { if (part == 0) matrix_turn_y(TURNING->now); else if (part == 3) matrix_turn_y(ROCKING->now); }
/* ten seats on a big wheel; each stays upright */
static void wheel_draw(s32 turn) {
    for (s32 i = 0; i < 10; i++) {
        s32 a = turn + i * 4096 / 10;
        matrix_push(); matrix_turn_y(a); matrix_move(0, 0, -2868); matrix_turn_y(-a); model_draw(seat, 0, 0); matrix_pop();
    }
}
static void flyer_draw(const Position *p, const Model *m, s32 cut) {
    if (!near_camera(p->x, p->z, p->y, 60001)) return;
    matrix_push_at(p); turn_by(p); if (cut) model_draw_cut(m, 0, 0); else model_draw(m, 0, 0); matrix_pop();
}
void night_r_draw(void) {
    if (near_camera(-35177, 27319, 1234, 40960)) {
        matrix_push(); matrix_move(-35177, 27319, 1234); matrix_turn_z(159); matrix_scale(2867, 2867, 2867); wheel_draw(BIG_WHEEL->now); matrix_pop();
    }
    flyer_draw(flight_now(&back_flight), back_model, 1);
}
s32 night_r_echo(s32 distance) { static const Tunnel tunnels[] = {{85686, 88395}, {321998, 322707}, {378835, 381286}, {418510, 421078}}; return IN_TUNNEL(tunnels, distance); }
static const TrackCode code = {night_r_start, night_r_step, night_r_part, night_r_draw, night_r_echo, {0x801f2000u, 0x801f2280u, 0x801f22bcu, 0x801f23ccu, 0x801f2690u}};
void night_r_open(TrackHooks *to) { track_hooks_set(to, &code, &colours); }
