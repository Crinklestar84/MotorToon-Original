/* The haunted country, the second track */
#include "track.h"
#define colours here(TrackColours, 0x801f3400)
#define glows (&here(Glow, 0x801f35b0))
#define films (&here(Film, 0x801f33b4))
#define first_mover here(Mover *, 0x801f33b0)
#define mover(at) (&here(Mover, at))
#define WHEEL mover(0x801f34e0)
#define TOP mover(0x801f34f8)
#define ROCKING mover(0x801f3510)
#define SLIDING mover(0x801f3538)
#define RISING mover(0x801f3560)
#define RISING_2 mover(0x801f3588)
static Movers movers(void) { Movers m; m.first = &first_mover; m.code = 0x801f27a0; return m; }
void horror_r_start(void) {
    Movers m = movers();
    lamps_start(&colours, glows);
    if (first_mover) movers_restart(&m);
    else {
        spin_add(&m, WHEEL, -SPIN(7)); spin_add(&m, TOP, -SPIN(7)); pendulum_add(&m, ROCKING, 800, 227, 0); swing_add(&m, SLIDING, 0, 3000, 3000 / (PER_SECOND * 5), 0);
        swing_add(&m, RISING, -750, 750, 1500 / (PER_SECOND * 3), PER_SECOND * 3 / 4); swing_add(&m, RISING_2, -750, 750, 1500 / (PER_SECOND * 3), PER_SECOND * 3 / 4 * 2);
    }
    films_start(films, 4);
}
void horror_r_step(void) { Movers m = movers(); lamps_step(&colours, glows); movers_step(&m); films_step(films, 4); }
void horror_r_part(s32 part) {
    switch (part) {
    case 0: matrix_turn_z(WHEEL->now); break;
    case 1: matrix_move(0, 0, SLIDING->now); break;
    case 2: matrix_turn_y(TOP->now); break;
    case 3: matrix_turn_x(ROCKING->now); break;
    case 4: matrix_turn_x(-ROCKING->now); break;
    case 5: matrix_move(0, RISING->now, 0); break;
    case 6: matrix_move(0, RISING_2->now, 0); break;
    }
}
void horror_r_draw(void) {}
s32 horror_r_echo(s32 distance) { static const Tunnel tunnels[] = {{11984, 130651}, {175536, 211820}, {248898, 253139}}; return IN_TUNNEL(tunnels, distance); }
static const TrackCode code = {horror_r_start, horror_r_step, horror_r_part, horror_r_draw, horror_r_echo, {0x801f2000u, 0x801f22f8u, 0x801f2354u, 0x801f2480u, 0x801f2488u}};
void horror_r_open(TrackHooks *to) { track_hooks_set(to, &code, &colours); }
