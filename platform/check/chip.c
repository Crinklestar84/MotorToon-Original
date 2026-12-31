/* Check build: the original reads the place of a missing sample through a null pointer. On the PS1 that is the BIOS's memory, where the stars
   (stars_step, also through a null pointer) leave numbers. The voice is silent then, so it is never heard. */
#include "cpu.h"
#include "chip.h"
u16 sample_none_at(void) { return rd16(0x80000004u); }
/* the original's stopwatch: reads a timer, nobody looks at the result */
void picture_time_note(void) { u32 sp = R(29), ra = R(31); R(29) -= 24; call(0x80067d48u); R(29) = sp; R(31) = ra; }
