/* PC: which of the disc's programs runs, and how one starts another. */
#include "psx.h"
#include "pc.h"
#include <setjmp.h>
Cpu cpu;                                 /* of it only the clock is left, and what is asked of src/bios.c */
const Game *game_now;
static jmp_buf top; static char next[64];
/* only what is after the folder and before the ; counts */
static const char *plain(const char *path) { const char *p = path; for (; *path && *path != ';'; path++) if (*path == '\\' || *path == '/' || *path == ':') p = path + 1; return p; }
static int same(const char *a, const char *b) { size_t n = strcspn(a, ";"); return n == strcspn(b, ";") && !strncmp(a, b, n); }
void program_loaded(const char *path) {
    path = plain(path); game_now = 0;
    for (const Game *g = games; g->file; g++) if (same(path, plain(g->file))) game_now = g;
    if (!game_now) { host_fatal("This version does not have the program the game asks for"); __builtin_trap(); }
    { extern int stick_only_steers; stick_only_steers = 0; }
    functions_forget(); system_reset(); disc_reset(); movie_reset(); sound_reset();
}
void cpu_forget_programs(void) {}
void cpu_code_changed(u32 a, u32 n) { (void)a; (void)n; }
void cpu_exec(u32 pc) { (void)pc; longjmp(top, 1); }
void cpu_run(u32 pc) {
    (void)pc;
    if (setjmp(top)) bios_unwound();
    if (*next) { char name[64]; strcpy(name, next); *next = 0; bios_next(name); }
    game_now->run();
}
void game_go(const char *file) { snprintf(next, sizeof next, "%s", file); longjmp(top, 1); }
