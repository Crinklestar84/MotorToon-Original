/* Check build: a few cycles go by, and the emulated interrupts get their turn. */
#include "cpu.h"
#include "moment.h"
void moment(void) { cpu.cyc -= 6; POLL(cpu.pc); }
