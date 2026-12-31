/* Grand Prix R: things that shared code asks for and this game does not have: storms, earthquakes and movies */
#include "game.h"
void storms_clear(void) { }
s32 storm_start(s32 car) { (void)car; return -1; }
s32 quake_start(s32 car) { (void)car; return 0; }
void cup_files_load(void) { }
