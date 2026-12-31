/* The two halves of picture memory: one is shown while the next picture is drawn in the other. */
#include "game.h"
#include "packets.h"
enum { NORMAL = 1 };

/* ---- the picture chip ---- */
void drawing_wait(void) { chip_wait(0); }
void area_send(DrawArea *a) { chip_draw(a->start); }
void packets_send(const u32 *packet) { chip_draw(packet); }
void image_send(s16 x, s16 y, s16 w, s16 h, const void *data) { s16 place[4]; place[0] = x; place[1] = y; place[2] = w; place[3] = h; image_put(place, data); }
/* a picture file: the colours, if any, then the dots, each with size and place before it */
void picture_load(const u32 *file) {
    const u8 *part = (const u8 *)file + 8;
    if (file[0] != 0x10) return;
    if (file[1] & 8) { image_put((const s16 *)(part + 4), part + 12); drawing_wait(); part += file[2]; }
    image_put((const s16 *)(part + 4), part + 12); drawing_wait();
}
void picture_copy(s32 x, s32 y, s32 w, s32 h, s32 to_x, s32 to_y) {
    u32 *p = packet_alloc(5);
    p[0] = 0x04ffffff; p[1] = 0x80000000; p[2] = (u32)y << 16 | (u32)x; p[3] = (u32)to_y << 16 | (u32)to_x; p[4] = (u32)h << 16 | (u32)w;
    packets_send(p);
}
void display_show(const s16 *display) { display_use(display); display_at = display; }
void display_fill(const s16 *display, s32 r, s32 g, s32 b) {
    u32 *p = packet_short();
    p[0] = 0x03ffffff; p[1] = (u32)b << 16 | 0x02000000 | (u32)g << 8 | (u32)r;
    p[2] = (u32)display[1] << 16 | (u32)display[0]; p[3] = (u32)display[3] << 16 | (u32)display[2];
    chip_draw(p); drawing_wait();
}
void display_dark(s32 dark) { display_mask(dark == 0); }

/* ---- pictures and time ---- */
u32 ticks_now(void) { s32 high; u32 low; do { high = ticks_high; low = (u32)ticks_low(0xf2000002); } while (high != ticks_high); return ((u32)high << 16) + low; }
s32 frames_shown(void) { return frame_wait(-1); }
void wait_picture(void) { frame_wait(0); picture_began = ticks_now(); }
/* waits until `pictures` have been shown since the last time */
void wait_pictures(s32 pictures) { frame_wait(pictures >= 2 ? pictures : 0); picture_began = ticks_now(); }

/* ---- the two halves ---- */
s32 display_make(Display *d, s32 kind, s32 x, s32 y) {
    const ScreenKind *k; s32 fine = kind >= 12;
    if (kind < 0 || kind >= 24) return -1;
    k = &screen_kinds[fine ? kind - 12 : kind];
    d->place[0] = (s16)x; d->place[1] = (s16)y; d->place[2] = (s16)k->w; d->place[3] = (s16)k->h;
    d->window[0] = 0; d->window[1] = screen_pal ? 24 : 0; d->window[2] = screen_pal ? 256 : 0; d->window[3] = screen_pal ? 240 : 0;
    d->two_fields = (u8)k->two_fields; d->fine = (u8)fine; d->pal = (u8)screen_pal; d->unk13 = 0;
    return 0;
}
void screens_make(s32 kind) {
    const ScreenPlaces *p = &screen_places[kind];
    screen_box[2] = (s16)p->w; screen_box[3] = (s16)p->h;
    display_make(&displays[0], kind, p->x, p->y[0]); display_make(&displays[1], kind, p->x, p->y[1]);
}
void screens_make_normal(void) { screens_make(NORMAL); }
void screen_start(void) {
    screen_state.half = 0; screen_state.pictures = 1;
    screens_make(NORMAL);
    wait_picture(); display_dark(1);
    display_show(displays[screen_state.half].place);
    display_fill(displays[0].place, 0, 0, 0); display_fill(displays[1].place, 0, 0, 0);
    wait_picture(); display_dark(0);
}
static void timing_set(s32 pictures, s32 fine, s32 swap_first) {
    screen_state.pictures = (u8)pictures; screen_state.fine = (u8)fine; screen_state.first = 1; screen_state.swap_first = (u8)swap_first;
    display_set(displays[screen_state.half ^ 1].place);
}
/* how many pictures each drawing stays; `fine` for 24 bit movies. The first drawing of these is not waited for */
void screen_timing(s32 pictures, s32 fine) { timing_set(pictures, fine, 0); }
void screen_timing_now(s32 pictures, s32 fine) { timing_set(pictures, fine, 1); }
void screen_swap(void) {
    s32 next = screen_state.half ^ 1; Display *d = &displays[next];
    if (screen_state.swap_first) {
        d->fine = screen_state.fine;
        if (screen_state.first) { screen_state.first = 0; wait_picture(); } else wait_pictures(screen_state.pictures);
        display_show(d->place);
        display_set(displays[next ^ 1].place);
    } else {
        if (screen_state.first) { screen_state.first = 0; display_set(displays[screen_state.half].place); return; }
        d->fine = screen_state.fine;
        wait_pictures(screen_state.pictures);
        display_show(d->place);
    }
    screen_state.half = (u8)next;
}
void screen_finish(void) { drawing_wait(); screen_swap(); }
/* finishes, then makes the other half the same */
void screen_copy(void) {
    const s16 *from, *to;
    drawing_wait(); screen_swap();
    from = displays[screen_state.half].place; to = displays[screen_state.half ^ 1].place;
    picture_copy(from[0], from[1], from[2], from[3], to[0], to[1]);
    drawing_wait();
}
const s16 *screen_hidden(void) { return displays[screen_state.half ^ 1].place; }
s32 is_screen_fine(void) { return displays[screen_state.half].fine; }
/* from now on drawing goes to the half that is shown */
u8 screen_both_draw(void) {
    const s16 *at = displays[screen_state.half].place; u32 *p = packet_short(), x = (u32)at[0], y = (u32)at[1];
    p[0] = 0x05ffffff; p[1] = 0xe1000200; p[2] = 0xe20ffc00;
    p[3] = y << 10 | 0xe3000000 | x; p[4] = (y + (u32)at[3] - 1) << 10 | 0xe4000000 | (x + (u32)at[2] - 1); p[5] = y << 11 | 0xe5000000 | x;
    chip_draw(p); drawing_wait();
    return displays[screen_state.half].fine;
}
/* the picture shown gets darker, `speed` of 255 for every picture (the chip only takes steps of 8) */
void screen_darken(s32 speed) {
    s32 owed = 0, done = 0;
    if (screen_both_draw()) return;
    if (speed < 0) speed = 1;
    while (done < 255) {
        s32 now;
        owed += speed; now = owed >> 3 << 3; owed -= now;
        if (now > 255) now = 255;
        if (now) {
            u32 *p = packet_short();
            p[0] = 0x06ffffff; p[1] = 0xe1000240; p[2] = (u32)now << 16 | 0x2a000000 | (u32)now << 8 | (u32)now;
            p[3] = 0; p[4] = 240 << 16; p[5] = 320; p[6] = 240 << 16 | 320;
            wait_picture(); packets_send(p); drawing_wait();
        } else wait_picture();
        done += now;
    }
}
