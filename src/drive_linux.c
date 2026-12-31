/* Original CD in a Linux optical drive: raw 2352-byte sectors, read ahead on a separate thread. As src/drive_win32.c. */
#ifdef __linux__
#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <scsi/sg.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "psx.h"
#define N 64                         /* cached blocks of 16 sectors */
static int h = -1; static u32 total; static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t wake = PTHREAD_COND_INITIALIZER;
static struct { u32 at; int ok, age; u8 d[16 * 2352]; } *cache; static int clock_; static volatile u32 want = ~0u;

static int scsi(u8 *cdb, int len, void *buf, u32 n) {
    u8 sense[32]; sg_io_hdr_t s; memset(&s, 0, sizeof s);
    s.interface_id = 'S'; s.dxfer_direction = SG_DXFER_FROM_DEV; s.cmdp = cdb; s.cmd_len = (u8)len; s.dxferp = buf; s.dxfer_len = n; s.sbp = sense; s.mx_sb_len = sizeof sense; s.timeout = 20000;
    return ioctl(h, SG_IO, &s) >= 0 && (s.info & SG_INFO_OK_MASK) == SG_INFO_OK && !s.resid;
}
static int read16(u32 at, u8 *d) {
    u32 n = at + 16 > total ? total - at : 16; u8 c[12] = {0xbe, 0, at >> 24, at >> 16, at >> 8, at, 0, 0, n, 0xf8};
    for (int i = 0; i < 4; i++) if (scsi(c, 12, d, n * 2352)) return 1;
    return 0;
}
static int lookup(u32 at) { for (int i = 0; i < N; i++) if (cache[i].ok && cache[i].at == at) { cache[i].age = ++clock_; return i; } return -1; }
static int load(u32 at) {
    static _Thread_local _Alignas(64) u8 b[16 * 2352]; if (!read16(at, b)) return 0;
    pthread_mutex_lock(&lock);
    if (lookup(at) < 0) { int o = 0; for (int i = 1; i < N; i++) if (cache[i].age < cache[o].age) o = i; cache[o].at = at; cache[o].ok = 1; cache[o].age = ++clock_; memcpy(cache[o].d, b, sizeof b); }
    pthread_mutex_unlock(&lock); return 1;
}
static void *ahead(void *u) {
    for (;;) {
        pthread_mutex_lock(&lock); while (want == ~0u) pthread_cond_wait(&wake, &lock); u32 w = want; want = ~0u; pthread_mutex_unlock(&lock);
        for (u32 a = w; a < w + 96 && a < total && want == ~0u; a += 16) { pthread_mutex_lock(&lock); int o = lookup(a); pthread_mutex_unlock(&lock); if (o < 0 && !load(a)) break; }
    }
    return u;
}
static int reader(u32 lba, u8 *out) {
    u32 at = lba & ~15u;
    for (int t = 0; t < 2; t++) {
        pthread_mutex_lock(&lock); int o = lookup(at); if (o >= 0) memcpy(out, cache[o].d + (lba - at) * 2352, 2352);
        if (!t && !(lba & 7)) { want = at + 16; pthread_cond_signal(&wake); }
        pthread_mutex_unlock(&lock); if (o >= 0) return 1; if (!load(at)) return 0;
    }
    return 0;
}
int drive_open(char *letter) {       /* first drive holding the game; its number instead of a letter */
    static int init; if (!init++) { pthread_t t; cache = calloc(N, sizeof *cache); if (!cache || pthread_create(&t, 0, ahead, 0)) return 0; pthread_detach(t); }
    if (h >= 0) { close(h); h = -1; }
    for (int i = 0; i < 8; i++) {
        char dev[16]; snprintf(dev, sizeof dev, "/dev/sr%d", i); if ((h = open(dev, O_RDONLY | O_NONBLOCK | O_CLOEXEC)) < 0) continue;
        u8 cap[8], cdb[10] = {0x25};
        if (scsi(cdb, 10, cap, 8)) {
            total = ((u32)cap[0] << 24 | cap[1] << 16 | cap[2] << 8 | cap[3]) + 1;
            pthread_mutex_lock(&lock); for (int k = 0; k < N; k++) cache[k].ok = 0; pthread_mutex_unlock(&lock);
            if (disc_use_reader(reader, total)) { *letter = (char)('0' + i); return 1; }
        }
        close(h); h = -1;
    }
    return 0;
}
#endif
