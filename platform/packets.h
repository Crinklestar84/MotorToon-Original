/* Room for one short drawing list that is sent at once and waited for. The picture chip reads it by itself, so on a PS1 it must be in main memory. */
#ifndef PACKETS_H
#define PACKETS_H
#include "types.h"
u32 *packet_short(void);              /* 8 words */
/* Room for four sectors of the disc: the drive writes them by itself as well */
u8 *room_end(void);                          /* the end of the room to load a track into */
u8 *sector_room(void);
#endif
