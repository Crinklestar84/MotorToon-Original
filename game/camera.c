/* The camera: behind the car, or on a weapon in flight */
#include "game.h"
#define PLAYER_NONE (-1)
enum { BACK, UP, NOSE, BANK, HEADING };
enum { VIEW_DRIVER, VIEW_NEAR, VIEW_SKIPPED, VIEW_FAR };

static s32 sin_of(s32 a) { return sine[a & 4095]; }
static s32 cos_of(s32 a) { return sine[(a + 1024) & 4095]; }

/* Looks from one place at another */
void look_at(Position *out, const Position *from, const Position *to) {
    s32 dx = to->x - from->x, dz = to->z - from->z, dy = to->y - from->y;
    out->x = from->x; out->z = from->z; out->y = from->y;
    out->nose = ANGLE(dy, square_root_whole(dx * dx + dz * dz)) + 1024;
    out->bank = 0;
    out->heading = ANGLE(dz, dx) - 1024;
}

/* Puts the camera where it belongs, at rest */
/* The place the camera looks at, seen from above */
#ifdef GP_R
enum { LAST_VIEW = VIEW_NEAR, AHEAD = 100 };                    /* a formula car is long: a place in front of its middle */
static void aim(const Car *car, s32 *x, s32 *z) { *x = car->draw_x + (-sin_of(car->drift) * AHEAD >> 12); *z = car->draw_z + (cos_of(car->drift) * AHEAD >> 12); }
#else
enum { LAST_VIEW = VIEW_FAR };
static void aim(const Car *car, s32 *x, s32 *z) { *x = car->draw_x; *z = car->draw_z; }
#endif

void camera_start(Position *c, const Car *car) {
    s32 x, z;
    int type = car->type, view = car->camera_view;
    s32 heading = car->drift + car->lean, back = camera_back[type][view], up = camera_up[type][view];
    aim(car, &x, &z);
    c->x = x - (-sin_of(heading) * back >> 12);
    c->z = z - (cos_of(heading) * back >> 12);
    c->y = car->draw_y + up;
    c->nose = camera_tilt[type][view] + 1024 + (view == VIEW_DRIVER ? car->draw_nose : 0);
    c->bank = view == VIEW_DRIVER ? car->draw_bank : 0;
    c->heading = heading;
    const s32 now[5] = { back, up, c->nose, c->bank, heading };
    for (int i = 0; i < 5; i++) { camera_move.want[i] = camera_move.now[i] = now[i]; camera_move.speed[i] = 0; }
}

/* Is the camera behind or above the car, not in it? */
s32 camera_is_outside(const Car *car) { return camera_move.now[BACK] > 200 || camera_up[car->type][VIEW_DRIVER] + 50 < camera_move.now[UP]; }

/* Every part of the camera's place follows what is wanted like a weight on a spring */
static void follow(int i, s32 away, s32 pull, s32 drag) {
    camera_move.speed[i] += ((away * pull >> 12) - (camera_move.speed[i] * drag >> 12)) * body_time_step >> 12;
    camera_move.now[i] += camera_move.speed[i] * body_time_step >> 12;
}
static s32 away(int i) { return camera_move.want[i] - camera_move.now[i]; }

void camera_follow(Position *c, Car *car, const Buttons *b) {
    enum { NEXT = 1, BEFORE = 2, AROUND = 4, LOOK_BACK = 8, LOOK_RIGHT = 16, LOOK_LEFT = 32 };
    s32 x, z; int view, type = car->type;
    aim(car, &x, &z);
    if (b->look & NEXT) { car->camera_view++; if (car->camera_view == VIEW_SKIPPED || car->camera_view > LAST_VIEW) car->camera_view = LAST_VIEW; }
    if (b->look & BEFORE) { car->camera_view--; if (car->camera_view == VIEW_SKIPPED) car->camera_view = VIEW_NEAR; else if (car->camera_view < 0) car->camera_view = VIEW_DRIVER; }
    if (b->look & AROUND) { car->camera_view++; if (car->camera_view == VIEW_SKIPPED) car->camera_view = VIEW_FAR;
        if (car->camera_view > LAST_VIEW) car->camera_view = VIEW_DRIVER; }

    if (car->stuck_time > TIME(30) && car->stuck_how == 2) {      /* the car is gone: only look toward it */
        Position p;
        look_at(&p, &camera, CAR_DRAWN(car));
        c->nose += angle_difference(p.nose, camera.nose) * 2 / PER_SECOND;
        c->bank += angle_difference(p.bank, camera.bank) * 2 / PER_SECOND;
        c->heading += angle_difference(p.heading, camera.heading) * 2 / PER_SECOND;
        return;
    }
    view = car->camera_view;
    if ((car->trick == 2 || car->trick == 3 || car->stuck_time) && view < 2) {      /* while the car tumbles, seen from farther away */
        for (int i = 0; i < 5; i++) { camera_move.now[i] = camera_move.want[i]; camera_move.speed[i] = 0; }
        view = VIEW_SKIPPED;
    }
    camera_move.want[NOSE] = camera_tilt[type][view] + 1024 + (view == VIEW_DRIVER ? car->draw_nose : 0);
    camera_move.want[BANK] = view == VIEW_DRIVER ? car->draw_bank : 0;
    camera_move.want[HEADING] = wrap_angle(view == VIEW_DRIVER ? car->drift + car->lean : car->drift - car->shown_steer);
    camera_move.want[BACK] = camera_back[type][view];
    camera_move.want[UP] = camera_up[type][view];

    follow(HEADING, angle_difference(camera_move.want[HEADING], camera_move.now[HEADING]), 0x3c000, 0xa000);
    c->heading = camera_move.now[HEADING] = wrap_angle(camera_move.now[HEADING]);
    if (b->look & LOOK_BACK) c->heading += 2048; else if (b->look & LOOK_RIGHT) c->heading += 1024; else if (b->look & LOOK_LEFT) c->heading -= 1024;
    follow(BACK, away(BACK), 0x32000, 0x14000);
    c->x = x - (-sin_of(c->heading) * camera_move.now[BACK] >> 12);
    c->z = z - (cos_of(c->heading) * camera_move.now[BACK] >> 12);
    follow(UP, away(UP), 0x32000, 0x14000);
    c->y = car->draw_y + camera_move.now[UP];
    follow(NOSE, away(NOSE), 0x3c000, 0xa000);
    follow(BANK, away(BANK), 0x3c000, 0xa000);

    s32 lift = camera_move.now[UP] - camera_up[type][VIEW_DRIVER];
    if (lift < 0) lift = 0;
    s32 down = ANGLE(lift, camera_move.now[BACK] + 300), nose = camera_move.now[NOSE], bank = camera_move.now[BANK];
    if (b->look & LOOK_BACK) { c->nose = nose - down; c->bank = -bank; if (!camera_is_outside(car)) c->nose = 2048 - c->nose; }
    else if (b->look & LOOK_RIGHT) { c->nose = bank - down + 1024; c->bank = 0; }
    else if (b->look & LOOK_LEFT) { c->nose = -bank - down + 1024; c->bank = 0; }
    else { c->nose = nose - down; c->bank = bank; }
}

void camera_follow_weapon(Position *c, const Weapon *w, const Buttons *b) {
    s32 heading = w->at.heading - w->turn / 8;
    if (b->look & 8) heading += 2048;
    c->x = w->at.x - (sin_of(heading + 2048) * 2048 >> 12);
    c->z = w->at.z - (cos_of(heading) * 2048 >> 12);
    c->y = w->at.y + 500;
    c->nose = 1024; c->bank = 0; c->heading = heading;
}
