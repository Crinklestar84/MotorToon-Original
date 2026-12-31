/* Movies from the disc. The picture is unpacked in two steps: the processor turns the packed data into codes, the picture chip turns
   the codes into strips 16 dots wide, and each finished strip is copied to the screen while the next one is made. */
#include "game.h"
#include "callback.h"
#include "moment.h"
enum { STRIP = 16, FRAME_TRIES = 0x8000000, START_TRIES = 8, SECTOR = 2048, DISC_AIM = 2, DISC_STREAM = 0x1c0, DISC_SOUND_ON = 12, DISC_PAUSE = 9 };

static void strip_done(Movie *m) {
    s32 other = m->strip ^ 1;
    image_put(m->place, m->strips[m->strip]);
    m->place[0] = (s16)(m->place[0] + m->place[2]);
    if (m->place[0] >= m->right) m->ready = 1; else strip_ask(m->strips[other], (u32)m->strip_size >> 2);
    m->strip = other;
}
/* called by the picture chip when a strip is ready */
void movie_strip(void) { strip_done(movie_now); }
void movie_strip_fine(void) {
    if (disc_waits) { disc_go_on(); disc_waits = 0; }
    strip_done(movie_now);
}

/* `fine`: 24 bits for each dot in place of 16 */
void movie_set(Movie *m, s32 w, s32 h, s32 fine) {
    m->w = w; m->h = h; m->fine = fine; m->code = 0; m->codes[0] = m->codes[1] = 0; m->strip = 0; m->strips[0] = m->strips[1] = 0;
    m->place[0] = m->place[1] = 0; m->place[3] = (s16)h;
    if (fine != 0 && fine != 1) return;
    m->place[2] = fine ? STRIP * 3 / 2 : STRIP; m->right = 0;
    m->before = strip_call(fine ? KEEP(movie_strip_fine, 0x80043510) : KEEP(movie_strip, 0x80043464));
    m->strip_size = m->place[2] * h * 2;
}
/* Shares out `room`: two strips and two pictures of codes, these taking size/4096 of the picture's 16 bit size. Returns how much is used */
s32 movie_rooms(Movie *m, u8 *room, s32 size) {
    size_t start = (size_t)room, at; s32 codes = m->w * m->h * 2 * size >> 12;
    m->strips[0] = room;
    at = (start + (size_t)m->strip_size + 3) & ~(size_t)3; m->strips[1] = (u8 *)at;
    at = (at + (size_t)m->strip_size + 3) & ~(size_t)3; m->codes[0] = (u32 *)at;
    at = (at + (size_t)codes + 3) & ~(size_t)3; m->codes[1] = (u32 *)at;
    return (s32)(((at + (size_t)codes + 3) & ~(size_t)3) - start);
}
void movie_start(Movie *m, void *ring, u32 ring_size, const u8 *time) {
    s32 tries = START_TRIES;
    picture_chip_reset(0);
    stream_ring_set(ring, ring_size / SECTOR); stream_set(m->fine, 0, -1, 0, 0);
    m->code = 0; m->strip = 0; m->error = 0; m->ready = 1;
    movie_now = m;
    if (!time) return;
    for (;;) {
        while (!disc_command(DISC_AIM, time, 0)) moment();
        tries--;
        if (disc_read(DISC_STREAM)) return;
        if (tries < 0) { m->error = "Could not start CD."; return; }
    }
}
void movie_stop(void) { strip_call(movie_now->before); stream_ring_free(); movie_now = 0; }

/* Waits for the next picture and, if `show`, begins to unpack it to `at`. Returns its number, or -1 when it does not come */
s32 movie_next(const s16 *at, s32 show) {
    Movie *m = movie_now; s32 tries = FRAME_TRIES, number; u32 *data, *head;
    while (stream_next(&data, &head)) {
        if (--tries == 0) { m->error = "Could not get frame."; m->ready = 1; return -1; }
        moment();
    }
    number = (s32)head[2];
    if (!show) { stream_free(data); return number; }
    m->code ^= 1;
    codes_unpack(data, m->codes[m->code]);
    stream_free(data);
    while (!m->ready) { if (--tries < 0) { m->error = "MDEC timeout."; m->ready = 1; return -1; } moment(); }
    m->ready = 0;
    m->place[0] = at[0]; m->place[1] = at[1];
    if (m->fine == 0) m->right = at[0] + at[2]; else if (m->fine == 1) m->right = at[0] + (at[2] * 3 + 1) / 2;
    if (number >= 0) { codes_send(m->codes[m->code], m->fine); strip_ask(m->strips[m->strip], (u32)m->strip_size >> 2); }
    return number;
}
void movie_wait(void) { while (!movie_now->ready) moment(); }

/* What every movie has around it: the disc's sound on, and off again little by little */
void movie_sound_on(void) { disc_sound_set(0, 0, 1); disc_sound_volume(0, 120, 120); disc_do(DISC_SOUND_ON, 0, 0); }
void movie_sound_off(void) {
    wait_picture(); disc_sound_volume(0, 60, 60);
    wait_picture(); disc_sound_volume(0, 30, 30);
    disc_do(DISC_PAUSE, 0, 0);
}

/* one still picture, 320 dots wide, packed the same way */
void still_show(const u32 *data) {
    u8 *strip = big_room + 320 * 240; const s16 *hidden; s16 place[4];
    picture_chip_reset(0);
    codes_unpack(data, (u32 *)big_room); codes_send((u32 *)big_room, 0);
    screen_timing_now(1, 0);
    hidden = screen_hidden();
    place[0] = hidden[0]; place[1] = hidden[1]; place[2] = STRIP; place[3] = hidden[3];
    for (int x = 0; x < 320; x += STRIP) {
        strip_ask(strip, STRIP * 240 * 2 / 4); strip_wait(0);
        image_put(place, strip);
        place[0] = (s16)(place[0] + STRIP);
    }
    drawing_wait(); screen_swap();
}
void cup_track_show(s32 track) {
    char name[24]; u32 *room = (u32 *)video_room;
    text_copy(name, track_files[track]); text_copy(name + text_length(name), "/PICTURE");
    file_load_plain(room, name);
    still_show(room);
}
