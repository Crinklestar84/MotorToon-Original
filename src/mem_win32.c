/* Windows part of the check build: memory at the PS1's addresses, and a report when a function crashes. */
#include <windows.h>
#include <stdio.h>
#include "cpu.h"
const char *check_where(void);
int check_may_go_on(void); void check_go_on(void);      /* a clean function crashed: count it as wrong and go on with the old result */
static LONG WINAPI crashed(EXCEPTION_POINTERS *e) {
    printf("CRASH %08lx at %p (base %p) address %08lx in %s\n", e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress, (void *)GetModuleHandleA(0),
           (unsigned long)(e->ExceptionRecord->NumberParameters > 1 ? e->ExceptionRecord->ExceptionInformation[1] : 0), check_where());
    fflush(stdout);
    if (check_may_go_on()) { e->ContextRecord->Eip = (DWORD)(size_t)check_go_on; return EXCEPTION_CONTINUE_EXECUTION; }
    return EXCEPTION_EXECUTE_HANDLER;
}
/* Lists the 4 KB pages of game memory written since the last call */
int mem_written(int *page) {
    static void *at[512]; ULONG_PTR n = 512; DWORD size;
    if (GetWriteWatch(WRITE_WATCH_FLAG_RESET, (void *)0x80000000u, 0x200000, at, &n, &size)) { printf("CRASH no write tracking\n"); ExitProcess(5); }
    for (ULONG_PTR i = 0; i < n; i++) page[i] = (int)(((u32)at[i] - 0x80000000u) >> 12);
    return (int)n;
}
extern volatile unsigned check_serial;
static DWORD WINAPI watch(void *x) {     /* a function that runs for 5 seconds is stuck */
    for (unsigned last = 0, same = 0; ; Sleep(1000)) {
        if (!check_phase || check_serial != last) { last = check_serial; same = 0; } else if (++same == 5) { printf("CRASH stuck in %s\n", check_where()); fflush(stdout); ExitProcess(4); }
    }
}
int mem_map(void) {
    CreateThread(0, 0, watch, 0, 0, 0);
    SetUnhandledExceptionFilter(crashed);
    return VirtualAlloc((void *)0x80000000u, 0x200000, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_READWRITE) == (void *)0x80000000u
        && VirtualAlloc((void *)0x1f800000u, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) == (void *)0x1f800000u;
}
