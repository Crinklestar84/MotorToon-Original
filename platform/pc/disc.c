/* PC: the disc drive. Orders go to src/cdrom.c, which reads the image or a real disc and answers in the time the PS1's drive takes. */
#include "psx.h"
#include "pc.h"
#include <stdlib.h>
enum { NOTHING, HAS_SECTOR, DONE, HEARD, AT_END, BAD };                       /* the drive's answers */
enum { ASK = 1, AIM = 2, READ = 6, PAUSE = 9, START = 10, SOUND_ON = 12, MODE = 14, STREAM = 0x1b, PATIENCE = 480, TRIES = 4, MEMORY = 0x1f8010b0, SECTOR_IN = 3 };
#define BIT(n) (1u << (n))
static const u32 aims = BIT(3) | BIT(6) | BIT(21) | BIT(22) | BIT(27);           /* orders that begin at a place */
static const u32 twice = BIT(7) | BIT(8) | BIT(9) | BIT(10) | BIT(18) | BIT(21) | BIT(22);            /* those answered twice: heard, done */
static const u32 plays = BIT(3) | BIT(4) | BIT(5) | BIT(6) | BIT(21) | BIT(22) | BIT(27), no_state = BIT(16) | BIT(17);
static int words_with(u8 what) { return what == AIM ? 3 : what == 13 ? 2 : what == MODE || what == 18 || what == 20 ? 1 : 0; }
static struct { u8 done, sector, end, state, last, done_says[8], sector_says[8], end_says[8]; void *when_done, *when_sector; } drive;
static struct { s32 tries, count, left, how, words, until, began; u8 *to, *at, place[4]; void *when_done, *when_sector; } job;       /* sectors asked for with disc_sectors_read */

/* one answer of the drive, if there is one: bit 1: about an order, bit 2: about a sector */
static int answer_take(void) {
    u8 says[8] = {0}; int bad = 0; u32 what;
    cd_write(0, 1); what = cd_read(3) & 7;
    if (!what) { cd_write(0, 0); return 0; }
    for (int i = 0; i < 8 && cd_read(0) & 0x20; i++) says[i] = (u8)cd_read(1);
    cd_write(3, 7); cd_write(2, 7); cd_write(0, 0);
    if (!(BIT(drive.last) & no_state)) { drive.state = says[0]; bad = says[0] & 0x1d; }
    switch (what) {
    case HEARD:
        memcpy(drive.done_says, says, 8); drive.done = bad ? BAD : twice & BIT(drive.last) ? HEARD : DONE;
        return drive.done == HEARD ? 1 : 2;
    case DONE: memcpy(drive.done_says, says, 8); drive.done = bad ? BAD : DONE; return 2;
    case HAS_SECTOR: memcpy(drive.sector_says, says, 8); drive.sector = bad ? BAD : HAS_SECTOR; return 4;
    case AT_END: memcpy(drive.end_says, says, 8); memcpy(drive.sector_says, says, 8); drive.end = drive.sector = AT_END; return 4;
    case BAD: memcpy(drive.done_says, says, 8); memcpy(drive.sector_says, says, 8); drive.done = drive.sector = BAD; return 6;
    }
    return 0;
}
void disc_interrupt(void) {
    int news;
    while ((news = answer_take()) != 0) {
        if (news & 4 && drive.when_sector) call_place(drive.when_sector, drive.sector, (u32)drive.sector_says);
        if (news & 2 && drive.when_done) call_place(drive.when_done, drive.done, (u32)drive.done_says);
    }
}
static void look(void) { if (interrupted()) disc_interrupt(); }
static void tell(u8 *answer, const u8 *says) { if (answer) memcpy(answer, says, 8); }

/* waits (how 0) or looks whether the last order is done */
static s32 order_done(s32 how, u8 *answer) {
    s32 until = frame_wait(-1) + PATIENCE;
    for (;;) {
        look();
        if (drive.done == DONE || drive.done == BAD) { u8 is = drive.done; drive.done = DONE; tell(answer, drive.done_says); return is; }
        if (how) return 0;
        if (frame_wait(-1) > until) return -1;
        wait_next();
    }
}
static s32 sector_ready(u8 *answer) {
    look();
    if (drive.end) { u8 is = drive.end; drive.end = 0; tell(answer, drive.end_says); return is; }
    if (drive.sector) { u8 is = drive.sector; drive.sector = 0; tell(answer, drive.sector_says); return is; }
    return 0;
}
static s32 order(u8 what, const u8 *with, u8 *answer, int go_on) {
    s32 until;
    if (words_with(what) && !with) return -2;
    if (what == AIM) memcpy(job.place, with, 4);
    order_done(0, 0);
    drive.done = 0; if (plays & BIT(what)) drive.sector = 0;
    cd_write(0, 0); for (int i = 0; i < words_with(what); i++) cd_write(2, with[i]);
    drive.last = what; cd_write(1, what);
    if (go_on) return 0;
    until = frame_wait(-1) + PATIENCE;
    for (look(); !drive.done; look()) { if (frame_wait(-1) > until) return -1; wait_next(); }
    /* heard is enough: the next order waits until it is done */
    tell(answer, drive.done_says);
    return drive.done == BAD ? -1 : 0;
}
static s32 order_tried(u8 what, const u8 *with, u8 *answer, int go_on) {
    void *before = drive.when_done;
    for (int i = 0; i < TRIES; i++) {
        drive.when_done = 0;
        if (with && aims & BIT(what) && order(AIM, with, answer, 0)) continue;
        drive.when_done = before;
        if (!order(what, with, answer, go_on)) return 1;
    }
    drive.when_done = before;
    return 0;
}
s32 disc_command(s32 what, const u8 *value, u8 *answer) { return order_tried((u8)what, value, answer, 0); }
s32 disc_ask(s32 what, const u8 *value) { return order_tried((u8)what, value, 0, 1); }
s32 disc_do(s32 what, const u8 *value, u8 *answer) { return order_tried((u8)what, value, answer, 0) && order_done(0, answer) == DONE; }
s32 disc_answer(s32 how, u8 *answer) { return order_done(how, answer); }
s32 disc_sector_answer(u8 *answer) { return sector_ready(answer); }
void *disc_ready_call(void *f) { void *before = drive.when_sector; drive.when_sector = f; return before; }
static void *when_in; static void sector_in(void) { if (when_in) call_place(when_in, 0, 0); }
void *disc_in_call(void *f) { void *before = when_in; when_in = f; transfer_call(SECTOR_IN, f ? sector_in : 0); return before; }

/* ---- the sector the drive has goes to memory ---- */
s32 disc_sector_take(void *to, s32 words) {
    s32 until = frame_wait(-1) + PATIENCE;
    while (transfer_runs(SECTOR_IN)) { if (frame_wait(-1) > until) return 0; pass(100); }
    cd_write(0, 0); cd_write(3, 0x80);
    transfer_start(SECTOR_IN, to, (u32)words | 0x10000, 0x11000000);
    return 1;
}

/* ---- many sectors, one after the other ---- */
static void job_end(void) { drive.when_done = job.when_done; drive.when_sector = job.when_sector; }
static void job_sector(s32 what, u8 *answer);
static int job_start(void) {
    job.left = -1;
    while (job.tries && job.left < 0) {
        u8 mode = (u8)job.how;
        if (--job.tries < 15) { order(PAUSE, 0, 0, 0); order_done(0, 0); }
        while (answer_take()) {}
        drive.sector = drive.end = 0; drive.done = DONE;
        job.at = job.to; drive.when_done = 0; drive.when_sector = (void *)job_sector;
        if (order(MODE, &mode, 0, 0) || order(AIM, job.place, 0, 0) || order(READ, 0, 0, 0)) continue;
        job.left = job.count; job.until = frame_wait(-1) + job.count + PATIENCE;
    }
    return job.left;
}
static void job_sector(s32 what, u8 *answer) {
    (void)answer;
    if (what == HAS_SECTOR && job.left > 0) { disc_sector_take(job.at, job.words); job.at += job.words * 4; job.left--; } else job.left = -1;
    if (job.left < 0) job_start();
    if (job.left <= 0) { job_end(); order(PAUSE, 0, 0, 0); }
}
s32 disc_sectors_read(s32 n, void *to, s32 mode) {
    job.how = mode; job.words = !(mode & 0x30) ? 512 : (mode & 0x30) == 0x20 ? 585 : 582;
    job.to = to; job.count = n; job.tries = 16; job.when_done = drive.when_done; job.when_sector = drive.when_sector;
    return job_start() > 0;
}
/* how many are still to come; -1: it went wrong */
s32 disc_sectors_left(s32 how, u8 *answer) {
    for (;;) {
        look(); tell(answer, drive.sector_says);
        if (job.until < frame_wait(-1)) job_start();
        if (job.left == 0) while (transfer_runs(SECTOR_IN)) pass(100);
        if (how || job.left <= 0) return job.left;
        wait_next();
    }
}

/* ---- the rest ---- */
typedef struct { u8 time[4]; u32 size; char name[16]; } DiscFile;
static u8 two_digits(u32 v) { return (u8)(v / 10 << 4 | v % 10); }
/* path: \FOLDER\FILE;1 */
void *disc_search(void *to, const char *path) {
    DiscFile *file = to; char plain[128]; const char *name = path; u32 sector, size; int n = 0;
    for (; *path && *path != ';' && n < 127; path++) { if (*path == '\\' || *path == '/') { name = path + 1; if (n) plain[n++] = '/'; } else plain[n++] = *path; }
    plain[n] = 0;
    if (!disc_find(plain, &sector, &size)) return 0;
    sector += 150; file->time[0] = two_digits(sector / 4500); file->time[1] = two_digits(sector / 75 % 60); file->time[2] = two_digits(sector % 75);
    file->size = size; strncpy(file->name, name, 16);
    return file;
}
s32 disc_start(void) {
    memset(&drive, 0, sizeof drive); drive.done = DONE;
    cd_write(0, 1); while (cd_read(3) & 7) { cd_write(3, 7); cd_write(2, 7); }
    order(ASK, 0, 0, 0); order(START, 0, 0, 0); order(SOUND_ON, 0, 0, 0); order_done(0, 0);
    if (!spu_read(0x1f801d80) && !spu_read(0x1f801d82)) { spu_write(0x1f801d80, 0x3fff); spu_write(0x1f801d82, 0x3fff); }
    spu_write(0x1f801db0, 0x3fff); spu_write(0x1f801db2, 0x3fff); spu_write(0x1f801daa, 0xc001);
    cd_write(0, 2); cd_write(2, 128); cd_write(3, 0); cd_write(0, 3); cd_write(1, 128); cd_write(2, 0); cd_write(3, 0x20); cd_write(0, 0);
    if (getenv("SHIFT")) frame_wait(atoi(getenv("SHIFT")));
    return 1;
}
void disc_stop(void) { while (answer_take()) {} drive.sector = drive.end = 0; drive.done = DONE; }
void disc_reset(void) { memset(&drive, 0, sizeof drive); memset(&job, 0, sizeof job); drive.done = DONE; when_in = 0; }
