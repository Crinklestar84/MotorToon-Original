/* The track of Grand Prix R: only a film */
#include "track.h"
#define colours here(TrackColours, 0x801f2a40)
#define water here(Film, 0x801f2a30)
void grand_prix_r_start(void) { film_start(&water); }
void grand_prix_r_step(void) { film_step(&water); }
void grand_prix_r_part(s32 part) { (void)part; }
void grand_prix_r_draw(void) {}
s32 grand_prix_r_echo(s32 distance) { static const Tunnel tunnels[] = {{280681, 317323}}; return IN_TUNNEL(tunnels, distance); }
static const TrackCode code = {grand_prix_r_start, grand_prix_r_step, grand_prix_r_part, grand_prix_r_draw, grand_prix_r_echo, {0x801f2000u, 0x801f2024u, 0x801f2048u, 0x801f2050u, 0x801f2058u}};
void grand_prix_r_open(TrackHooks *to) { track_hooks_set(to, &code, &colours); }
