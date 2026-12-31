/* Check build: a place in the memory the PS1 keeps for its BIOS; the emulated one is not there. */
#include "packets.h"
u32 *packet_short(void) { return (u32 *)0x8000f000u; }
/* the part of the stack that is never reached, after the largest program of a track (it ends at 801f5000) */
u8 *room_end(void) { return (u8 *)0x801f2000u; }
u8 *sector_room(void) { return (u8 *)0x801f6000u; }
