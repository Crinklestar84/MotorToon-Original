/* Files and music on the disc. All files but the movies and the music are inside one big file; its list of contents is kept in memory. */
#include "game.h"
#include "moment.h"
#include "callback.h"
#include "packets.h"
enum { SECTOR = 2048, MINUTE = 60 * 75, SECOND = 75 };
enum { ASK_PLACE = 1, SET_PLACE = 2, READ_SOUND = 6, PAUSE = 9, SOUND_ON = 12, CHOOSE = 13, SET_MODE = 14, WHERE = 16, GO_TO = 21 };       /* orders to the drive */
enum { DRIVE_DONE = 2, DRIVE_ERROR = 5, SEEKING = 0x40, STEP = 8 };
enum { SILENT = 0, STOPPING = 1, PLAYING = 2, PAUSED = 4 };

static u8 two_digits(s32 v) { return (u8)(v / 10 * 16 + v % 10); }
static s32 from_digits(u8 v) { return (v >> 4) * 10 + (v & 15); }
/* The drive counts minutes, seconds and 75ths, each as two decimal digits. Without `time` the answer lies in one of four places used in turn */
u8 *disc_time(s32 sector, u8 *time) {
    if (!time) { time = disc_times[disc_time_next]; if (++disc_time_next >= 4) disc_time_next = 0; }
    time[0] = two_digits(sector / MINUTE); time[1] = two_digits(sector % MINUTE / SECOND); time[2] = two_digits(sector % SECOND); time[3] = 0;
    return time;
}
s32 disc_sector(const u8 *time) { return from_digits(time[0]) * MINUTE + from_digits(time[1]) * SECOND + from_digits(time[2]); }
s32 disc_time_compare(const u8 *a, const u8 *b) { return a[0] != b[0] ? a[0] - b[0] : a[1] != b[1] ? a[1] - b[1] : a[2] - b[2]; }

/* ---- music ---- */
void music_soften(void) {
    s16 v;
    frame_wait(0); v = (s16)(music_state.volume / 2); disc_sound_volume(0, v, v);
    frame_wait(0); v = (s16)(music_state.volume / 4); disc_sound_volume(0, v, v);
}
void disc_seek_wait(void) {
    u8 answer[8];
    if (music_state.doing == READ_SOUND || music_state.doing == ASK_PLACE) do disc_command(ASK_PLACE, 0, answer); while (answer[0] & SEEKING);
}
void music_end(void) {
    if (music_state.state == PAUSED) music_state.state = SILENT;
    else if (music_state.state == PLAYING || music_state.state == STOPPING) { music_soften(); disc_seek_wait(); disc_do(PAUSE, 0, 0); music_state.state = SILENT; }
}
void music_stop(void) { music_end(); }
static void music_channel(u8 channel) { u8 what[4]; what[0] = 1; what[1] = channel; disc_do(CHOOSE, what, 0); }
void music_begin(s32 sector, s32 channel, s32 length, s32 volume, s32 again) {
    u8 mode[4];
    disc_time(sector, music_state.from); disc_time(sector + length, music_state.to);
    music_end();
    disc_do(SOUND_ON, 0, 0);
    mode[0] = 0xc8; disc_do(SET_MODE, mode, 0);
    music_channel((u8)channel);
    disc_command(READ_SOUND, music_state.from, 0);
    music_state.doing = READ_SOUND; music_state.wait = STEP; music_again = again;
    music_state.channel = (s16)channel; music_state.volume = (s16)volume; music_state.next = 0; music_state.is_guest = 0;
    disc_sound_volume(0, volume, volume);
    music_state.state = PLAYING;
}
/* a piece to play once in the middle of another, which goes on after it if `go_back` */
void music_insert(s32 sector, s32 channel, s32 length, s32 volume, s32 go_back) {
    if (music_state.state != PLAYING) { music_begin(sector, channel, length, volume, 0); music_state.is_guest = 1; music_state.channel = -1; return; }
    music_state.next = 1; music_state.guest_volume = (u8)volume; music_state.guest_channel = (u8)channel;
    disc_time(sector, music_state.guest_from); disc_time(sector + length, music_state.guest_to);
    if (!go_back) music_state.channel = -1;
}
s32 is_music_playing(void) { return music_state.state == PLAYING; }
void music_pause(void) {
    if (music_state.state != PLAYING) return;
    music_soften(); disc_seek_wait(); disc_do(PAUSE, 0, 0); music_state.state = PAUSED;
}
void music_go_on(void) {
    if (music_state.state != PAUSED) return;
    disc_do(SOUND_ON, 0, 0); disc_sound_volume(0, music_state.volume, music_state.volume); disc_command(READ_SOUND, 0, 0);
    music_state.doing = READ_SOUND; music_state.state = PLAYING;
}
static void music_ask(s32 what) { disc_ask(what, 0); music_state.doing = what; }
static void music_play_from(const u8 *time) { disc_command(READ_SOUND, time, 0); music_state.doing = READ_SOUND; }
/* Called for every picture: now and then asks the drive where it is, and starts what comes next at the end of a piece */
void music_step(s32 pictures) {
    u8 answer[8]; s32 is;
    if (music_state.state != PLAYING) return;
    if (music_state.wait >= 0) { music_state.wait -= pictures; return; }
    music_state.wait = STEP;
    is = disc_answer(1, answer);
    if (is == DRIVE_ERROR) switch (music_state.doing) {                          /* once more */
        case READ_SOUND: disc_command(READ_SOUND, music_state.from, 0); return;
        case ASK_PLACE: disc_command(ASK_PLACE, 0, 0); return;
        case PAUSE: disc_command(PAUSE, 0, 0); return;
        case WHERE: disc_ask(WHERE, 0); return;
        default: return;
    }
    if (is != DRIVE_DONE) return;
    switch (music_state.doing) {
    case READ_SOUND: music_ask(ASK_PLACE); return;
    case ASK_PLACE: if (answer[0] & SEEKING) { disc_ask(ASK_PLACE, 0); return; } break;
    case PAUSE: music_state.state = SILENT; return;
    case WHERE:
        if (music_state.next) {
            music_state.back[0] = answer[0]; music_state.back[1] = answer[1]; music_state.back[2] = answer[2];
            music_channel(music_state.guest_channel); music_play_from(music_state.guest_from);
            disc_sound_volume(0, music_state.guest_volume, music_state.guest_volume);
            music_state.next = 0; music_state.is_guest = 1;
            return;
        }
        if (music_state.is_guest) {
            if (disc_time_compare(answer, music_state.guest_to) < 0) break;
            if (music_state.channel >= 0) {
                music_channel((u8)music_state.channel); music_play_from(music_state.back);
                disc_sound_volume(0, music_state.volume, music_state.volume);
                music_state.is_guest = 0;
                return;
            }
        } else {
            if (disc_time_compare(answer, music_state.to) < 0) break;
            if (music_again) { music_play_from(music_state.from); return; }
        }
        disc_command(PAUSE, 0, 0); music_state.doing = PAUSE;
        return;
    }
    music_ask(WHERE);
}

/* ---- files ---- */
s32 disc_load(void *to, s32 sector, s32 sectors) {
    u8 time[4];
    music_end();
    disc_time(sector, time);
    do { disc_command(SET_PLACE, time, 0); disc_sectors_read(sectors, to, 0x80); } while (disc_sectors_left(0, 0));
    disc_do(PAUSE, 0, 0);
    return 0;
}
s32 disc_where(const char *name) {
    char path[32]; DiscFile file, *found; s32 n = text_length(name);
    music_end();
    path[0] = '\\'; memory_copy(path + 1, name, n);
    path[n + 1] = ';'; path[n + 2] = '1'; path[n + 3] = 0;
    do found = disc_search(&file, path); while (found == (DiscFile *)-1);
    return found ? disc_sector(file.time) : 0;
}
void disc_seek(s32 sector) { u8 time[4]; disc_time(sector, time); music_end(); disc_command(GO_TO, time, 0); }

/* like strncmp, but goes on for one letter more */
s32 name_compare(const char *a, const char *b, s32 n) {
    const u8 *p = (const u8 *)a, *q = (const u8 *)b;
    for (; n; n--, p++, q++) if (*p != *q) return *p - *q;
    return *p - *q;
}
static s32 big_number(const u8 *p) { return (s32)((u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]); }
/* The list: length of a name (0 ends it), name with a zero, first sector, size. Returns 0, or -1 when `name` is not there */
s32 file_find(const char *name, s32 *sector, s32 *size) {
    const u8 *p = file_list; s32 n;
    while ((n = *p++) != 0) {
        if (name_compare((const char *)p, name, n) == 0) { *sector = big_number(p + n); *size = big_number(p + n + 4); return 0; }
        p += n + 8;
    }
    return -1;
}
void file_list_load(const char *name) { file_base = disc_where(name); disc_load(file_list, file_base, 2); }
static s32 sectors_of(s32 size) { return (size + SECTOR - 1) / SECTOR; }
s32 file_load_plain(void *to, const char *name) {
    s32 sector, size;
    if (file_find(name, &sector, &size) < 0) return 0;
    return disc_load(to, file_base + sector, sectors_of(size)) < 0 ? -1 : size;
}
/* a packed file */
s32 file_load(void *to, const char *name) {
    s32 sector, size; u8 time[4]; s32 result;
    if (file_find(name, &sector, &size) < 0) return 0;
    disc_time(file_base + sector, time);
    result = unpack_from_disc(to, time, sectors_of(size));
    if (result == -1) debug_print("LoadCompressedFile: ERROR\n");
    return result;
}

/* ---- packed files that are unpacked while they are read ---- */
/* four sectors wait to be unpacked: the drive fills them in turn. The first eight bytes: "BCPR" and the size of all */
static struct { volatile s32 put, get, full; u8 *room[4]; const char *volatile bad; } reading;
#define SECTOR_WORDS 512
/* eight things for each byte: bit set: a byte as it is, else 12 bits how far back to copy from and 4 bits how many, less 3 */
u8 *part_unpack(const u16 *from, u8 *to, const u8 *end) {
    const u8 *p = (const u8 *)(from + 1);
    for (u32 n = *from; n; n--) {
        u32 kinds = *p++;
        for (int i = 0; i < 8; i++) {
            if (kinds >> i & 1) *to++ = *p++;
            else { u32 v = (u32)(p[0] | p[1] << 8); const u8 *back = to - (v >> 4); s32 k = (s32)(v & 15) + 3; p += 2; while (k--) *to++ = *back++; }
            if (to >= end) return to;
        }
    }
    return to;
}
void unpack_sector_ready(s32 what, u8 *answer) {
    (void)answer;
    if ((what & 255) == 5) reading.bad = "DISK ERROR";
    else if (reading.full >= 4) reading.bad = "OVER RUN";
    else disc_sector_take(reading.room[reading.put], SECTOR_WORDS);
}
void unpack_sector_in(void) { reading.full++; reading.put = (reading.put + 1) & 3; }
const void *unpack_sector_wait(void) { while (!reading.full) { if (reading.bad) return 0; moment(); } return reading.room[reading.get]; }
void unpack_sector_done(void) { interrupts_off(); reading.full--; interrupts_on(); reading.get = (reading.get + 1) & 3; }
s32 unpack_from_disc(void *to, const u8 *time, s32 sectors) {
    u8 mode = 0x80, *room = sector_room();
    music_end();
    for (int i = 0; i < 4; i++) reading.room[i] = room + i * 2048;
    for (;;) {
        void *ready_before, *in_before; const u32 *head; s32 size = 0;
        reading.put = reading.get = reading.full = 0; reading.bad = 0;
        disc_do(14, &mode, 0);
        ready_before = disc_ready_call(KEEP(unpack_sector_ready, 0x8003f940)); in_before = disc_in_call(KEEP(unpack_sector_in, 0x8003f9b8));
        disc_command(6, time, 0);
        head = unpack_sector_wait();
        if (head && head[0] != 0x52504342) reading.bad = "BAD MAGIC";
        else if (head) {
            u8 *at, *end; size = (s32)head[1]; end = (u8 *)to + size;
            at = part_unpack((const u16 *)(head + 2), to, end); unpack_sector_done();
            for (s32 n = sectors - 1; n > 0; n--) { const u16 *part = unpack_sector_wait(); if (!part) break; at = part_unpack(part, at, end); unpack_sector_done(); }
        }
        if (!reading.bad) { disc_ready_call(ready_before); disc_in_call(in_before); }
        if (!reading.bad) { disc_do(9, 0, 0); return size; }
        debug_print("DecompressFromCD: again\n");
    }
}
