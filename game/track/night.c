/* The amusement park at night: a train and a boat on their paths, and the big wheel */
#include "track.h"
#define colours here(TrackColours, 0x801f3620)
#define glows (&here(Glow, 0x801f37b0))
#define films (&here(Film, 0x801f35f8))
#define first_mover here(Mover *, 0x801f35e0)
#define round_model here(Model *, 0x801f35e4)
#define seat here(Model *, 0x801f35e8)
#define round_path here(const PathPoint *, 0x801f35ec)
#define back_path here(const PathPoint *, 0x801f35f0)
#define back_model here(Model *, 0x801f35f4)
#define round_count here(s32, 0x801f3754)
#define round_flight here(Flight, 0x801f3758)
#define back_count here(s32, 0x801f3780)
#define back_flight here(Flight, 0x801f3788)
#define mover(at) (&here(Mover, at))
#define TURNING mover(0x801f3700)
#define BIG_WHEEL mover(0x801f3718)
#define ROCKING mover(0x801f3730)
static Movers movers(void) { Movers m; m.first = &first_mover; m.code = 0x801f2cd0; return m; }
void night_start(void) {
    Movers m = movers();
    lamps_start(&colours, glows);
    if (!round_model) {
        Extra e = {track_extra};
        seat = extra_model(&e); round_model = extra_model(&e); round_path = extra_path(&e, &round_count); back_model = extra_model(&e); back_path = extra_path(&e, &back_count);
    }
    flight_start(&round_flight, round_path, round_count, 90); flight_start(&back_flight, back_path, back_count, 20);
    if (first_mover) movers_restart(&m);
    else { spin_add(&m, TURNING, SPIN(10)); spin_add(&m, BIG_WHEEL, SPIN(20)); pendulum_add(&m, ROCKING, 1338, 1365, 0); }
    films_start(films, 2);
}
void night_step(void) { Movers m = movers(); lamps_step(&colours, glows); movers_step(&m); flight_round(&round_flight); flight_there_and_back(&back_flight); films_step(films, 2); }
void night_part(s32 part) { if (part == 0) matrix_turn_y(TURNING->now); else if (part == 3) matrix_turn_y(ROCKING->now); }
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
void night_draw(void) {
    flyer_draw(flight_now(&round_flight), round_model, 0); flyer_draw(flight_now(&back_flight), back_model, 1);
    if (near_camera(-55357, 45252, 2559, 40960)) { matrix_push(); matrix_move(-55357, 45252, 2559); matrix_turn_z(-879); wheel_draw(BIG_WHEEL->now); matrix_pop(); }
}
s32 night_echo(s32 distance) { static const Tunnel tunnels[] = {{39390, 42220}, {79319, 81720}, {138516, 139933}, {372383, 375009}}; return IN_TUNNEL(tunnels, distance); }
static const TrackCode code = {night_start, night_step, night_part, night_draw, night_echo, {0x801f2000u, 0x801f2364u, 0x801f23c4u, 0x801f24d4u, 0x801f2860u}};
void night_open(TrackHooks *to) { track_hooks_set(to, &code, &colours); }
