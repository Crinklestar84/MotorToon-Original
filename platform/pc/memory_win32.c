/* PC (Windows): the PS1's memory at its own addresses. */
#ifdef _WIN32
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
enum { TRIES = 5 };
void logf_(const char *f, ...);
static void say(const char *f, ...) {
    char text[200]; va_list v; va_start(v, f); vsnprintf(text, sizeof text, f, v); va_end(v);
    fprintf(stderr, "%s\n", text); if (!GetStdHandle(STD_ERROR_HANDLE)) logf_("%s", text);           /* the program with a window has no other place for it */
}
static LONG WINAPI crashed(EXCEPTION_POINTERS *e) {
    say("crashed: %08lx at %p (program at %p), address %08lx", e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress, (void *)GetModuleHandleA(0),
        (unsigned long)(e->ExceptionRecord->NumberParameters > 1 ? e->ExceptionRecord->ExceptionInformation[1] : 0));
    DWORD *f = (DWORD *)(size_t)e->ContextRecord->Ebp; for (int i = 0; i < 8 && f && !IsBadReadPtr(f, 8); i++) { say("  from %08lx", f[1]); f = (DWORD *)(size_t)f[0]; }
    fflush(stdout); fflush(stderr);
    return EXCEPTION_EXECUTE_HANDLER;
}
static int room(size_t at, size_t size) { return VirtualAlloc((void *)at, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) == (void *)at; }
/* Windows places its own parts by chance: when one is in the way, the program starts itself again */
int mem_map(void) {
    char tries[8] = "0"; STARTUPINFOW s = { sizeof s }; PROCESS_INFORMATION p; DWORD code = 1;
    SetUnhandledExceptionFilter(crashed);
    if (room(0x80000000u, 0x200000) && room(0x1f800000u, 0x10000)) return 1;
    GetEnvironmentVariableA("MOTORTOON_TRIES", tries, sizeof tries);
    if (atoi(tries) >= TRIES) return 0;
    snprintf(tries, sizeof tries, "%d", atoi(tries) + 1); SetEnvironmentVariableA("MOTORTOON_TRIES", tries);
    if (!CreateProcessW(0, GetCommandLineW(), 0, 0, TRUE, 0, 0, 0, &s, &p)) return 0;
    WaitForSingleObject(p.hProcess, INFINITE); GetExitCodeProcess(p.hProcess, &code); ExitProcess(code);
}
#endif
