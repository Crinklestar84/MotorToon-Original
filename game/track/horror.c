/* The haunted country: a ghost ship that flies, doors, lids and pistons */
#include "track.h"
#define colours here(TrackColours, 0x801f4870)
#define glows (&here(Glow, 0x801f4c80))
#define films (&here(Film, 0x801f47d4))
#define first_mover here(Mover *, 0x801f47d0)
#define flyer here(Model *, 0x801f4854)
#define flyer_path here(const PathPoint *, 0x801f4858)
#define flyer_count here(s32, 0x801f485c)
#define things here(Model *, 0x801f4860)
#define flight here(Flight, 0x801f4c30)
#define mover(at) (&here(Mover, at))
#define ROCKING (&here(PendulumRoom, 0x801f4950))
#define WHEEL mover(0x801f49e0)
#define FAST_WHEEL mover(0x801f49f8)
#define SWAYING mover(0x801f4a10)
#define SLIDING mover(0x801f4a38)
#define LID mover(0x801f4a60)
#define RISING (&here(SwingRoom, 0x801f4a88))
#define DOORS (&here(SwingRoom, 0x801f4b28))
#define TOP mover(0x801f4ba0)
#define DRAWER mover(0x801f4bb8)
#define PISTONS (&here(SwingRoom, 0x801f4be0))
#define ARMS mover(0x801f4c58)
typedef struct { u32 words[PENDULUM_SIZE / 4]; } PendulumRoom;
typedef struct { u32 words[SWING_SIZE / 4]; } SwingRoom;
#define NOW(m) (((const Mover *)&(m))->now)
static Movers movers(void) { Movers m; m.first = &first_mover; m.code = 0x801f36e0; return m; }
static void swing(const Movers *m, SwingRoom *s, s32 from, s32 to, s32 speed, s32 wait) { swing_add(m, (Mover *)s, from, to, speed, wait); }
void horror_start(void) {
    Movers m = movers();
    lamps_start(&colours, glows);
    if (!flyer) { Extra e = {track_extra}; flyer = extra_model(&e); flyer_path = extra_path(&e, &flyer_count); things = extra_model(&e); }
    flight_start(&flight, flyer_path, flyer_count, 17);
    if (first_mover) movers_restart(&m);
    else {
        static const s32 waits[4] = {PER_SECOND * 6 / 5, 0, PER_SECOND * 2 / 5, PER_SECOND * 4 / 5};
        debug_print("START!\n");
        spin_add(&m, WHEEL, SPIN(10)); spin_add(&m, FAST_WHEEL, SPIN(3));
        for (int i = 0; i < 4; i++) pendulum_add(&m, (Mover *)&ROCKING[i], 1338, 341, waits[i]);
        pendulum_add(&m, SWAYING, 4800, 136, 0); swing_add(&m, SLIDING, -600, 0, 600 / (PER_SECOND * 3), 0); pendulum_add(&m, LID, 9600, 250, 0);
        for (int i = 0; i < 4; i++) swing(&m, &RISING[i], -750, 750, 1500 / (PER_SECOND * 3), PER_SECOND * 3 / 4 * (i + 1));
        spin_add(&m, TOP, 682);
        swing(&m, &DOORS[0], -1592, -455, 2274 / PER_SECOND, 0); swing(&m, &DOORS[1], -2616, -1592, 5120 / PER_SECOND, 0); swing(&m, &DOORS[2], -455, 796, 3753 / PER_SECOND, 0);
        swing(&m, &PISTONS[0], 0, 2800, 2800 / (PER_SECOND * 5), 0); swing(&m, &PISTONS[1], 0, 2800, 2800 / (PER_SECOND * 7), 0);
        swing_add(&m, ARMS, -796, 455, 13761 / PER_SECOND, 0); swing_add(&m, DRAWER, -100, 0, 300 / PER_SECOND, 0);
    }
    films_start(films, 8);
}
void horror_step(void) { Movers m = movers(); lamps_step(&colours, glows); movers_step(&m); flight_round(&flight); films_step(films, 8); }
void horror_part(s32 part) {
    switch (part) {
    case 0: matrix_turn_z(WHEEL->now); break;
    case 1: matrix_turn_y(NOW(ROCKING[0])); break;
    case 2: matrix_turn_y(-NOW(ROCKING[1])); break;
    case 3: matrix_turn_y(NOW(ROCKING[2])); break;
    case 4: matrix_turn_y(-NOW(ROCKING[3])); break;
    case 5: matrix_turn_z(FAST_WHEEL->now); break;
    case 6: matrix_turn_z(-FAST_WHEEL->now); break;
    case 9: case 10: case 11: matrix_move(0, NOW(RISING[part - 9]), 0); break;
    case 13: case 14: case 15: matrix_turn_z(NOW(DOORS[part - 13])); break;
    case 16: matrix_turn_y(TOP->now * 3); break;
    case 17: matrix_turn_y(TOP->now); break;
    case 18: matrix_turn_y(-TOP->now); break;
    case 21: matrix_move(0, 0, NOW(PISTONS[0])); break;
    case 22: matrix_move(0, 0, NOW(PISTONS[1])); break;
    }
}
static void part_draw(const Model *m, s32 part, s32 x, s32 z, s32 y, s32 turn) { matrix_push(); matrix_move(x, z, y); matrix_turn_z(turn); model_draw(m, part, 0); matrix_pop(); }
void horror_draw(void) {
    const Position *p = flight_now(&flight); s32 at;
    if (near_camera(p->x, p->z, p->y, 40960)) {
        matrix_push_at(p); turn_by(p);
        model_draw(flyer, 0, 0); part_draw(flyer, 1, 279, 56, 685, ARMS->now); part_draw(flyer, 2, -298, 11, 671, -ARMS->now);
        matrix_pop();
    }
    if (in_view(-37169, -9394)) {
        matrix_push(); matrix_move(-37169, -9394, 4700); matrix_turn_z((SLIDING->now * 341 + 102300) / 600 - 341); matrix_turn_y(SWAYING->now); matrix_move(0, 0, SLIDING->now);
        model_draw(things, 0, 0); matrix_pop();
    }
    at = (LID->now * 500 - 125000) / 500 - 1795;
    if (in_view(-25357, at)) {
        matrix_push(); matrix_move(-25357, at, 4998);
        model_draw(things, 1, 0); part_draw(things, 2, -10, 934, 1142, LID->now); part_draw(things, 3, 963, 307, 1170, 136 - LID->now);
        matrix_pop();
    }
    if (in_view(-25912, 17934)) { matrix_push(); matrix_move(-25912, 17934, DRAWER->now + 4182); model_draw_cut(things, 4, 0); matrix_pop(); }
}
s32 horror_echo(s32 distance) { static const Tunnel tunnels[] = {{81064, 85227}, {127642, 159601}, {192152, 322000}}; return IN_TUNNEL(tunnels, distance); }
static const TrackCode code = {horror_start, horror_step, horror_part, horror_draw, horror_echo, {0x801f2000u, 0x801f2998u, 0x801f2a00u, 0x801f2c74u, 0x801f3284u}};
void horror_open(TrackHooks *to) { track_hooks_set(to, &code, &colours); }
