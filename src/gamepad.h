/* A modern controller as the neGcon that Motor Toon Grand Prix knows: steering in 256 steps, gas and brake in 16 */
#ifndef GAMEPAD_H
#define GAMEPAD_H
#include "psx.h"
enum { GP_A = 1, GP_B = 2, GP_X = 4, GP_Y = 8, GP_LB = 16, GP_RB = 32, GP_BACK = 64, GP_START = 128, GP_UP = 256, GP_RIGHT = 512, GP_DOWN = 1024, GP_LEFT = 2048 };
typedef struct { int buttons, x, y, lt, rt; } Gamepad;      /* sticks -32768 to 32767, triggers 0 to 32767 */
int gamepad_can_steer(void);                                /* the main game or Grand Prix R is running, not a bonus game */
u32 gamepad_step(const Gamepad *g, u8 *four);               /* once per picture: the buttons, and the neGcon's four bytes */
#endif
