/* The track in the air, the second one */
#include "track.h"
#define colours here(TrackColours, 0x801f36c0)
#define glows (&here(Glow, 0x801f3b60))
#define films (&here(Film, 0x801f3674))
#define first_mover here(Mover *, 0x801f3670)
#define mover(at) (&here(Mover, at))
#define PROPELLER mover(0x801f37a0)
#define TURNING mover(0x801f37b8)
#define CIRCLING mover(0x801f37d0)
#define ROLLING mover(0x801f37e8)
#define RISING(n) mover(0x801f3800 + (n) * SWING_SIZE)
#define ROCKING mover(0x801f3ad0)
#define FAST mover(0x801f3af8)
#define SWAYING mover(0x801f3b10)
#define SLIDING mover(0x801f3b38)
static Movers movers(void) { Movers m; m.first = &first_mover; m.code = 0x801f3000; return m; }
void fly_r_start(void) {
    Movers m = movers();
    lamps_start(&colours, glows); films_start(films, 4);
    if (first_mover) { movers_restart(&m); return; }
    spin_add(&m, PROPELLER, 8192 / PER_SECOND); spin_add(&m, TURNING, SPIN(5)); spin_add(&m, CIRCLING, SPIN(5)); spin_add(&m, ROLLING, SPIN(3));
    for (int i = 0; i < 18; i++) swing_add(&m, RISING(i), -1000, 1000, 2000 / (PER_SECOND * 2), PER_SECOND * 2 * i / 18);
    pendulum_add(&m, ROCKING, 4014, 1934, 0); spin_add(&m, FAST, 16384 / PER_SECOND - 1); pendulum_add(&m, SWAYING, 200, 1934, 0);
    swing_add(&m, SLIDING, 0, 4000, 4000 / (PER_SECOND * 4), 0);
}
void fly_r_step(void) { Movers m = movers(); lamps_step(&colours, glows); films_step(films, 4); movers_step(&m); }
/* round a circle, rolling twice as fast */
static void circle(s32 a) { matrix_turn_z(a); matrix_move(1000, 0, 0); matrix_turn_z(-(a * 2000 / 1000)); }
void fly_r_part(s32 part) {
    if (part >= 2 && part < 20) { matrix_move(0, 0, RISING(part - 2)->now); matrix_turn_z(ROLLING->now); return; }
    switch (part) {
    case 0: circle(CIRCLING->now); break;
    case 1: circle(-CIRCLING->now); break;
    case 20: matrix_turn_x(ROCKING->now * 2); break;
    case 21: matrix_turn_x(ROCKING->now * -2); break;
    case 22: matrix_turn_z(-FAST->now); break;
    case 23: matrix_turn_z(PROPELLER->now); break;
    case 24: matrix_turn_z(-PROPELLER->now); break;
    case 25: matrix_turn_y(-TURNING->now); break;
    case 26: matrix_turn_y(TURNING->now); break;
    case 27: matrix_turn_z(SWAYING->now * -7); break;
    case 28: matrix_turn_x(1024); matrix_turn_z(-PROPELLER->now); break;
    case 29: matrix_turn_x(1024); matrix_turn_z(PROPELLER->now); break;
    case 30: matrix_move(0, 0, SLIDING->now); break;
    }
}
void fly_r_draw(void) {}
s32 fly_r_echo(s32 distance) { static const Tunnel tunnels[] = {{LEAST, 14943}, {113449, 127652}, {294893, 297050}, {312868, 314686}, {439358, MOST}}; return IN_TUNNEL(tunnels, distance); }
static const TrackCode code = {fly_r_start, fly_r_step, fly_r_part, fly_r_draw, fly_r_echo, {0x801f2000u, 0x801f23f0u, 0x801f244cu, 0x801f27ccu, 0x801f27d4u}};
void fly_r_open(TrackHooks *to) { track_hooks_set(to, &code, &colours); }
