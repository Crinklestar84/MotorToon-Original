/* Original CD in a Windows optical drive: raw 2352-byte sectors, read ahead on a separate thread. */
#ifdef _WIN32
#include <windows.h>
#include <stdlib.h>
#include <winioctl.h>
#include <ntddscsi.h>
#include "psx.h"
#define N 64                         /* cached blocks of 16 sectors */
static HANDLE h = INVALID_HANDLE_VALUE; static u32 total; static CRITICAL_SECTION cs; static CONDITION_VARIABLE wake;
static struct { u32 at; int ok, age; u8 d[16 * 2352]; } *cache; static int clock_; static u32 want = ~0u;
#ifdef FAKE_DRIVE                    /* tests of the installer on a computer without a drive: FAKE_CD names an image, FAKE_BAD sectors that cannot be read */
#include <stdio.h>
#define IS_DRIVE(root) (root[0] == 'R' && getenv("FAKE_CD"))
static int scsi(const u8 *cdb, int len, void *buf, u32 n) {
    static FILE *f; u32 size; (void)len; if (!f && !(f = fopen(getenv("FAKE_CD"), "rb"))) return 0;
    if (cdb[0] == 0x25) { u8 *o = buf; fseek(f, 0, SEEK_END); size = (u32)(ftell(f) / 2352) - 1; o[0] = size >> 24; o[1] = size >> 16; o[2] = size >> 8; o[3] = size; memset(o + 4, 0, 4); return 1; }
    u32 at = (u32)cdb[2] << 24 | cdb[3] << 16 | cdb[4] << 8 | cdb[5]; const char *bad = getenv("FAKE_BAD");
    while (bad && *bad) { char *e; u32 b = strtoul(bad, &e, 10); if (b >= at && b < at + cdb[8]) return 0; bad = *e ? e + 1 : e; }
    return !fseek(f, (long)at * 2352, SEEK_SET) && fread(buf, 1, n, f) == n;
}
#else
#define IS_DRIVE(root) (GetDriveTypeA(root) == DRIVE_CDROM)
static int scsi(const u8 *cdb, int len, void *buf, u32 n) {
    struct { SCSI_PASS_THROUGH_DIRECT p; ULONG pad; UCHAR sense[32]; } s; DWORD got; memset(&s, 0, sizeof s);
    s.p.Length = sizeof s.p; s.p.CdbLength = (UCHAR)len; s.p.SenseInfoLength = 32; s.p.DataIn = SCSI_IOCTL_DATA_IN; s.p.DataTransferLength = n; s.p.TimeOutValue = 20; s.p.DataBuffer = buf; s.p.SenseInfoOffset = (ULONG)((char *)s.sense - (char *)&s); memcpy(s.p.Cdb, cdb, len);
    return DeviceIoControl(h, IOCTL_SCSI_PASS_THROUGH_DIRECT, &s, sizeof s, &s, sizeof s, &got, 0) && !s.p.ScsiStatus;
}
#endif
static int read16(u32 at, u8 *d) { u32 n = at + 16 > total ? total - at : 16; u8 c[12] = {0xbe, 0, at >> 24, at >> 16, at >> 8, at, 0, 0, n, 0xf8}; for (int i = 0; i < 4; i++) if (scsi(c, 12, d, n * 2352)) return 1; return 0; }
static int lookup(u32 at) { for (int i = 0; i < N; i++) if (cache[i].ok && cache[i].at == at) { cache[i].age = ++clock_; return i; } return -1; }
static int load(u32 at) {
    static _Thread_local _Alignas(64) u8 b[16 * 2352]; if (!read16(at, b)) return -1; EnterCriticalSection(&cs); int o = lookup(at);
    if (o < 0) { o = 0; for (int i = 1; i < N; i++) if (cache[i].age < cache[o].age) o = i; cache[o].at = at; cache[o].ok = 1; cache[o].age = ++clock_; memcpy(cache[o].d, b, sizeof b); } LeaveCriticalSection(&cs); return o;
}
static DWORD WINAPI ahead(void *u) {
    (void)u; for (;;) { EnterCriticalSection(&cs); while (want == ~0u) SleepConditionVariableCS(&wake, &cs, INFINITE); u32 w = want; want = ~0u; LeaveCriticalSection(&cs);
        for (u32 a = w; a < w + 96 && a < total && want == ~0u; a += 16) { EnterCriticalSection(&cs); int o = lookup(a); LeaveCriticalSection(&cs); if (o < 0 && load(a) < 0) break; } } return 0;
}
static int reader(u32 lba, u8 *out) {
    u32 at = lba & ~15u; for (int t = 0; t < 2; t++) { EnterCriticalSection(&cs); int o = lookup(at); if (o >= 0) memcpy(out, cache[o].d + (lba - at) * 2352, 2352); if (!t && !(lba & 7)) { want = at + 16; WakeConditionVariable(&wake); } LeaveCriticalSection(&cs); if (o >= 0) return 1; if (load(at) < 0) return 0; } return 0;
}
int drive_read(u32 at, u32 n, u8 *d) {       /* for the installer: up to 16 sectors, one try, not kept */
    static _Alignas(64) u8 b[16 * 2352]; u8 c[12] = {0xbe, 0, at >> 24, at >> 16, at >> 8, at, 0, 0, n, 0xf8}; if (!scsi(c, 12, b, n * 2352)) return 0; memcpy(d, b, n * 2352); return 1;
}
int drive_open(char *letter) {       /* first drive holding the game */
    static int init; if (!init++) { InitializeCriticalSection(&cs); InitializeConditionVariable(&wake); cache = calloc(N, sizeof *cache); CreateThread(0, 0, ahead, 0, 0, 0); }
    if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); h = INVALID_HANDLE_VALUE; }
    for (char c = 'A'; c <= 'Z'; c++) {
        char root[] = {c, ':', '\\', 0}, dev[] = {'\\', '\\', '.', '\\', c, ':', 0}; if (!IS_DRIVE(root)) continue;
        
#ifdef FAKE_DRIVE
        strcpy(dev, "NUL");
#endif
        h = CreateFileA(dev, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) continue;
        u8 cap[8], cdb[10] = {0x25}; if (scsi(cdb, 10, cap, 8)) { total = ((u32)cap[0] << 24 | cap[1] << 16 | cap[2] << 8 | cap[3]) + 1; EnterCriticalSection(&cs); for (int i = 0; i < N; i++) cache[i].ok = 0; LeaveCriticalSection(&cs); if (disc_use_reader(reader, total)) { *letter = c; return 1; } }
        CloseHandle(h); h = INVALID_HANDLE_VALUE;
    }
    return 0;
}
#elif !defined __linux__
int drive_open(char *letter) { (void)letter; return 0; }
#endif
