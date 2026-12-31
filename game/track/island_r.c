/* The island, the second track: planes that turn round themselves as they go */
#include "track.h"
typedef struct { u32 spin[5], roll[5], away[10]; } Plane;
#define colours here(TrackColours, 0x801f3540)
#define glows (&here(Glow, 0x801f37a0))
#define films (&here(Film, 0x801f352c))
#define first_mover here(Mover *, 0x801f3520)
#define plane_path here(const PathPoint *, 0x801f3524)
#define plane_model here(Model *, 0x801f3528)
#define planes (&here(Plane, 0x801f3620))
#define PROPELLER (&here(Mover, 0x801f3760))
#define plane_count here(s32, 0x801f3774)
#define flight here(Flight, 0x801f3778)
#define AS_MOVER(words) ((Mover *)(words))
static Movers movers(void) { Movers m; m.first = &first_mover; m.code = 0x801f2b10; return m; }
void island_r_start(void) {
    Movers m = movers();
    lamps_start(&colours, glows);
    if (!plane_model) { Extra e = {track_extra}; plane_model = extra_model(&e); plane_path = extra_path(&e, &plane_count); }
    flight_start(&flight, plane_path, plane_count, 30);
    if (first_mover) movers_restart(&m);
    else {
        spin_add(&m, PROPELLER, SPIN(3));
        for (Plane *p = planes; p < planes + 4; p++) {
            spin_add(&m, AS_MOVER(p->spin), SPIN(1)); spin_add(&m, AS_MOVER(p->roll), SPIN(7));
            swing_add(&m, AS_MOVER(p->away), -1000, 1000, 2000 / (PER_SECOND * 5), 0);
        }
    }
    films_start(films, 1);
}
void island_r_step(void) { Movers m = movers(); lamps_step(&colours, glows); films_step(films, 1); movers_step(&m); flight_round(&flight); }
static void plane_move(Plane *p) {
    matrix_turn_z(AS_MOVER(p->roll)->now); matrix_move(1800, 0, AS_MOVER(p->away)->now); matrix_turn_z(PROPELLER->now); matrix_turn_x(113); matrix_turn_z(AS_MOVER(p->spin)->now);
}
void island_r_part(s32 part) { if (part == 0 || part == 1) plane_move(&planes[part]); else if (part == 3) plane_move(&planes[3]); }
void island_r_draw(void) {
    const Position *p = flight_now(&flight);
    if (!near_camera(p->x, p->z, p->y, 40960)) return;
    matrix_push_at(p); turn_by(p); plane_move(&planes[2]);
    model_draw(plane_model, 0, 0); matrix_move(1684, 0, 200); matrix_turn_y(-1024); model_draw(plane_model, 1, 0);
    matrix_pop();
}
s32 island_r_echo(s32 distance) { static const Tunnel tunnels[] = {{32336, 68905}, {200412, 215304}, {248232, 249214}, {252794, 253583}, {257176, 257974}}; return IN_TUNNEL(tunnels, distance); }
static const TrackCode code = {island_r_start, island_r_step, island_r_part, island_r_draw, island_r_echo, {0x801f2000u, 0x801f2320u, 0x801f2368u, 0x801f2440u, 0x801f2674u}};
void island_r_open(TrackHooks *to) { track_hooks_set(to, &code, &colours); }
