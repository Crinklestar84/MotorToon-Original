/* The island: two things fly round it */
#include "track.h"
#define colours here(TrackColours, 0x801f3010)
#define glows (&here(Glow, 0x801f3150))
#define water here(Film, 0x801f2ff0)
#define far_path here(const PathPoint *, 0x801f3000)
#define near_path here(const PathPoint *, 0x801f3004)
#define flyers here(Model *, 0x801f3008)
#define far_count here(s32, 0x801f30f0)
#define near_count here(s32, 0x801f30f4)
#define far_flight here(Flight, 0x801f30f8)
#define near_flight here(Flight, 0x801f3120)
void island_start(void) {
    lamps_start(&colours, glows); film_start(&water);
    if (!flyers) { Extra e = {track_extra}; flyers = extra_model(&e); far_path = extra_path(&e, &far_count); near_path = extra_path(&e, &near_count); }
    flight_start(&far_flight, far_path, far_count, 11); flight_start(&near_flight, near_path, near_count, 19);
}
void island_step(void) { lamps_step(&colours, glows); film_step(&water); flight_round(&far_flight); flight_round(&near_flight); }
void island_part(s32 part) { (void)part; }
static void flyer_draw(Flight *f, s32 which) {
    const Position *p = flight_now(f);
    if (!near_camera(p->x, p->z, p->y, 30001)) return;
    matrix_push_at(p); turn_by(p); model_draw(flyers, which, 0); matrix_pop();
}
void island_draw(void) { flyer_draw(&far_flight, 0); flyer_draw(&near_flight, 1); }
s32 island_echo(s32 distance) { static const Tunnel tunnels[] = {{91675, 92608}, {96104, 97062}, {100434, 101482}, {134334, 148405}, {280681, 317323}}; return IN_TUNNEL(tunnels, distance); }
static const TrackCode code = {island_start, island_step, island_part, island_draw, island_echo, {0x801f2000u, 0x801f2190u, 0x801f21d4u, 0x801f227cu, 0x801f244cu}};
void island_open(TrackHooks *to) { track_hooks_set(to, &code, &colours); }
