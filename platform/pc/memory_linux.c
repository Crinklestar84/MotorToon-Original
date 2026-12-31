/* PC (Linux): the PS1's memory at its own addresses. */
#ifdef __linux__
#define _GNU_SOURCE
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>
#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000     /* Linux before 4.17 does not know it and takes the address as a wish: the result is looked at either way */
#endif
extern char __executable_start;
void logf_(const char *f, ...);
static void say(const char *f, ...) {
    char text[200]; va_list v; va_start(v, f); vsnprintf(text, sizeof text, f, v); va_end(v);
    fprintf(stderr, "%s\n", text); logf_("%s", text);
}
static void crashed(int sign, siginfo_t *i, void *context) {
    const greg_t *r = ((ucontext_t *)context)->uc_mcontext.gregs;
    signal(sign, SIG_DFL);                                       /* a crash in here ends the program */
    say("crashed: signal %d at %08lx (program at %p), address %p", sign, (unsigned long)r[REG_EIP], (void *)&__executable_start, i->si_addr);
    unsigned long f = (unsigned long)r[REG_EBP], stack = (unsigned long)r[REG_ESP];
    for (int n = 0; n < 8 && f >= stack && f < stack + 0x100000 && !(f & 3); n++) { say("  from %08lx", ((unsigned long *)f)[1]); unsigned long up = *(unsigned long *)f; if (up <= f) break; f = up; }
    fflush(stdout); fflush(stderr); raise(sign);
}
static int room(size_t at, size_t size) {
    void *got = mmap((void *)at, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (got == (void *)at) return 1;
    if (got != MAP_FAILED) munmap(got, size);
    return 0;
}
int mem_map(void) {
    struct sigaction a = { .sa_sigaction = crashed, .sa_flags = SA_SIGINFO };
    static const int signs[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP };
    for (size_t i = 0; i < sizeof signs / sizeof *signs; i++) sigaction(signs[i], &a, 0);
    return room(0x80000000u, 0x200000) && room(0x1f800000u, 0x10000);
}
#endif
