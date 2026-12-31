/* The track in the air: wheels and propellers turn */
#include "track.h"
#define colours here(TrackColours, 0x801f3420)
#define glows (&here(Glow, 0x801f35f0))
#define films (&here(Film, 0x801f33d4))
#define first_mover here(Mover *, 0x801f33d0)
#define mover(at) (&here(Mover, at))
#define PROPELLER mover(0x801f3500)
#define SLOW mover(0x801f3518)
#define WHEEL mover(0x801f3530)
#define WHEEL_2 mover(0x801f3548)
#define ROCKING mover(0x801f3560)
#define WHEEL_4 mover(0x801f3588)
#define SWAYING mover(0x801f35a0)
#define SLIDING mover(0x801f35c8)
static Movers movers(void) { Movers m; m.first = &first_mover; m.code = 0x801f2da0; return m; }
void fly_start(void) {
    Movers m = movers();
    lamps_start(&colours, glows); films_start(films, 4);
    if (first_mover) { movers_restart(&m); return; }
    spin_add(&m, PROPELLER, 8192 / PER_SECOND); spin_add(&m, SLOW, SPIN(10)); spin_add(&m, WHEEL, 17); spin_add(&m, WHEEL_2, 34);
    pendulum_add(&m, ROCKING, 4014, 1934, 0); spin_add(&m, WHEEL_4, 68); pendulum_add(&m, SWAYING, 200, 1934, 0);
    swing_add(&m, SLIDING, 0, 4000, 4000 / (PER_SECOND * 5), 0);
}
void fly_step(void) { Movers m = movers(); lamps_step(&colours, glows); films_step(films, 4); movers_step(&m); }
void fly_part(s32 part) {
    switch (part) {
    case 0: matrix_turn_z(WHEEL->now); break;
    case 1: matrix_turn_z(-WHEEL->now); break;
    case 2: matrix_turn_z(WHEEL_2->now); break;
    case 3: matrix_turn_x(ROCKING->now * -3 & 4095); break;
    case 4: matrix_turn_x(ROCKING->now * 3 & 4095); break;
    case 5: matrix_turn_z(WHEEL->now); matrix_turn_x(227); matrix_turn_z(WHEEL_4->now); break;
    case 6: matrix_turn_z(PROPELLER->now); break;
    case 7: matrix_turn_z(-PROPELLER->now); break;
    case 8: matrix_turn_y(SLOW->now); break;
    case 9: matrix_turn_y(-SLOW->now); break;
    case 10: matrix_turn_z(SWAYING->now * 7 & 4095); break;
    case 11: matrix_turn_y(-PROPELLER->now); break;
    case 12: matrix_turn_y(PROPELLER->now); break;
    case 13: matrix_move(0, 0, SLIDING->now); break;
    }
}
void fly_draw(void) {}
s32 fly_echo(s32 distance) { static const Tunnel tunnels[] = {{LEAST, 13904}, {138587, 140359}, {155931, 158674}, {324579, 340580}, {436284, MOST}}; return IN_TUNNEL(tunnels, distance); }
static const TrackCode code = {fly_start, fly_step, fly_part, fly_draw, fly_echo, {0x801f2000u, 0x801f2270u, 0x801f22ccu, 0x801f2560u, 0x801f2568u}};
void fly_open(TrackHooks *to) { track_hooks_set(to, &code, &colours); }
