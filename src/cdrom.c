/* CD-ROM controller: commands, responses, sector delivery. */
#include "psx.h"
typedef struct { u8 irq, len, data[16]; u64 at; int sector; } Resp;
static Resp q[8]; static int qn;
static u8 idx, ie, ifl, param[16], np, resp[16], rlen, rpos, stat, mode, ffile, fchan, vol[4], muted;
static u8 raw[2352], ready[2352], fifo[2352]; static u32 fpos, flen;
static u32 setloc, cur; static int loc_set, reading, playing;
#define PERIOD (CPU_HZ / (mode & 0x80 ? 150 : 75))
static u8 bcd(u32 v) { return (u8)(v / 10 << 4 | v % 10); }
static u32 unbcd(u8 v) { return (v >> 4) * 10u + (v & 15); }

static void plan(void) { if (qn && !ifl) { u64 n = hw_now(); hw_schedule(EV_CD_RESP, q[0].at > n ? q[0].at - n : 1); } }
static void push(int irq, u32 delay, const u8 *d, int n) {
    if (qn == 8) { logf_("CD response queue full"); return; }
    Resp *r = &q[qn++]; r->irq = (u8)irq; r->len = (u8)n; memcpy(r->data, d, n); r->at = hw_now() + delay; r->sector = 0; plan();
}
static void push_stat(int irq, u32 delay) { push(irq, delay, &stat, 1); }
void cd_response_event(void) {
    if (ifl || !qn) return;
    if (q[0].at > hw_now()) { plan(); return; }
    Resp r = q[0]; memmove(q, q + 1, sizeof *q * --qn);
    memcpy(resp, r.data, 16); rlen = r.len; rpos = 0; ifl = r.irq;
    if (r.sector) memcpy(ready, raw, sizeof ready);
    if (ie & ifl) hw_irq(2);
}
static void stop_read(void) { reading = playing = 0; stat &= ~0xe0; hw_cancel(EV_CD_SECTOR); int k = 0; for (int i = 0; i < qn; i++) if (!q[i].sector) q[k++] = q[i]; qn = k; }
void cd_sector_event(void) {
    if (!reading) return;
    if (!disc_read_raw(cur, raw)) { stop_read(); u8 e[2] = {(u8)(stat | 1), 0x80}; push(5, 1000, e, 2); return; }
    cur++; hw_schedule_next(EV_CD_SECTOR, PERIOD);
    u8 sub = raw[18]; int audio = (sub & 0x44) == 0x44;
    if (audio && mode & 0x40) { if (!(mode & 8) || (raw[16] == ffile && raw[17] == fchan)) { if (!muted) spu_xa_sector(raw); } return; }
    if (audio && mode & 8) return;
    for (int i = 0; i < qn; i++) if (q[i].sector) return;     /* the game is late: newest sector replaces it */
    push_stat(1, 500); q[qn - 1].sector = 1;
}
static void start_read(void) {
    u32 seek = 0; if (loc_set) { seek = setloc == cur ? 0 : CPU_HZ / 12; cur = setloc; loc_set = 0; }
    stat = (stat & ~0xe0) | 0x22; reading = 1; spu_xa_reset(); hw_schedule(EV_CD_SECTOR, PERIOD + seek);
}
static void command(u8 c) {
    const u32 ACK = 25000; u8 d[8];
    switch (c) {
    case 0x01: push_stat(3, ACK); stat &= ~0x10; break;
    case 0x02: { u32 m = unbcd(param[0]) * 60 * 75 + unbcd(param[1]) * 75 + unbcd(param[2]); setloc = m >= 150 ? m - 150 : 0; loc_set = 1; push_stat(3, ACK); break; }
    case 0x03: push_stat(3, ACK); break;                       /* no audio tracks on this disc */
    case 0x06: case 0x1b: stop_read(); start_read(); push_stat(3, ACK); break;
    case 0x07: stat |= 2; push_stat(3, ACK); push_stat(2, ACK * 4); break;
    case 0x08: stop_read(); push_stat(3, ACK); stat &= ~2; push_stat(2, ACK * 8); break;
    case 0x09: push_stat(3, ACK); { int r = reading; stop_read(); push_stat(2, r ? PERIOD * 2 : ACK * 2); } break;
    case 0x0a: stop_read(); mode = 0x20; stat = 2; push_stat(3, ACK * 3); push_stat(2, ACK * 20); break;
    case 0x0b: muted = 1; push_stat(3, ACK); break;
    case 0x0c: muted = 0; push_stat(3, ACK); break;
    case 0x0d: ffile = param[0]; fchan = param[1]; push_stat(3, ACK); break;
    case 0x0e: mode = param[0]; push_stat(3, ACK); break;
    case 0x0f: d[0] = stat; d[1] = mode; d[2] = 0; d[3] = ffile; d[4] = fchan; push(3, ACK, d, 5); break;
    case 0x10: push(3, ACK, raw + 12, 8); break;
    case 0x11: { u32 a = cur + 150; d[0] = 1; d[1] = 1; d[2] = bcd(cur / 4500); d[3] = bcd(cur / 75 % 60); d[4] = bcd(cur % 75); d[5] = bcd(a / 4500); d[6] = bcd(a / 75 % 60); d[7] = bcd(a % 75); push(3, ACK, d, 8); break; }
    case 0x13: d[0] = stat; d[1] = d[2] = 1; push(3, ACK, d, 3); break;
    case 0x14: { u32 a = param[0] ? 150 : disc_sectors() + 150; d[0] = stat; d[1] = bcd(a / 4500); d[2] = bcd(a / 75 % 60); push(3, ACK, d, 3); break; }
    case 0x15: case 0x16: stop_read(); if (loc_set) { cur = setloc; loc_set = 0; } push_stat(3, ACK); push_stat(2, CPU_HZ / 12); break;
    case 0x19: d[0] = 0x94; d[1] = 9; d[2] = 0x19; d[3] = 0xc0; push(3, ACK, d, 4); break;
    case 0x1a: push_stat(3, ACK); { u8 id[8] = {2, 0, 0x20, 0, 'S', 'C', 'E', 'A'}; push(2, ACK * 2, id, 8); } break;
    case 0x1e: push_stat(3, ACK); push_stat(2, CPU_HZ / 2); break;
    default: logf_("CD command %02x?", c); d[0] = stat | 1; d[1] = 0x40; push(5, ACK, d, 2);
    }
    np = 0;
}
u32 cd_read(u32 a) {
    switch (a & 3) {
    case 0: return idx | (np == 0) << 3 | (np < 16) << 4 | (rpos < rlen) << 5 | (fpos < flen) << 6;
    case 1: return rpos < rlen ? resp[rpos++] : 0;
    case 2: return fpos < flen ? fifo[fpos++] : 0;
    default: return idx & 1 ? 0xe0 | ifl : 0xe0 | ie;
    }
}
void cd_write(u32 a, u32 v) {
    static u8 nv[4];
    switch ((a & 3) << 2 | idx) {
    case 0: case 1: case 2: case 3: idx = v & 3; break;
    case 4: command((u8)v); break;
    case 8: if (np < 16) param[np++] = (u8)v; break;
    case 9: ie = v & 31; break;
    case 12: if (v & 0x80) { if (fpos >= flen) { int full = mode & 0x20; memcpy(fifo, ready + (full ? 12 : 24), full ? 2340 : 2048); flen = full ? 2340 : 2048; fpos = 0; } } else fpos = flen = 0; break;
    case 13: ifl &= ~v & 31; if (v & 0x40) np = 0; if (!(ifl & 7)) { ifl = 0; plan(); } break;
    case 10: nv[0] = (u8)v; break; case 14: nv[1] = (u8)v; break;
    case 7: nv[2] = (u8)v; break; case 11: nv[3] = (u8)v; break;
    case 15: if (v & 0x20) { memcpy(vol, nv, 4); spu_cd_volume(vol, v & 1); } break;
    }
}
void cd_dma(u32 a, u32 n) { cpu_code_changed(a, n * 4); for (u32 i = 0; i < n * 4; i++) wr8(a + i, (u8)cd_read(2)); }
void cd_reset(void) { stat = 2; mode = 0x20; qn = 0; idx = ifl = np = rlen = rpos = muted = 0; fpos = flen = 0; loc_set = reading = playing = 0; ie = 31; /* the console leaves CD interrupts enabled */ vol[0] = vol[2] = 0x80; spu_cd_volume(vol, 0); }
