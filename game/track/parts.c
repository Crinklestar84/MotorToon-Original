/* The parts that move on a track: what all tracks share */
#include "track.h"
#include "callback.h"
#define EVEN 4096

/* ---- colours ---- */
static void colours_send(s16 x, s16 y, const u16 *c) { image_send(x, y, 16, 1, c); }
static void film_show(const Film *f) { colours_send(f->x, f->y, f->colours[f->now]); }
void film_start(Film *f) {
    f->now = f->first; f->left = f->wait_first; f->wait = (u8)(f->time * PER_SECOND / (f->count * 60));
    film_show(f);
}
void film_step(Film *f) {
    if (f->left) { f->left--; return; }
    f->left = f->wait;
    if (f->forward > 0) { if (++f->now == f->count) f->now = 0; }
    else f->now = f->now ? f->now - 1 : f->count - 1;
    film_show(f);
}
void films_start(Film *f, int n) { while (n--) film_start(f++); }
void films_step(Film *f, int n) { while (n--) film_step(f++); }
static void colours_dim(u16 *to, const u16 *from, s32 level) {
    for (int i = 0; i < 16; i++) {
        s32 c = from[i], r = (c & 31) * level >> 12, g = (c >> 5 & 31) * level >> 12, b = (c >> 10 & 31) * level >> 12;
        to[i] = (u16)((c & 0x8000) | b << 10 | g << 5 | r);
    }
}
/* without items on the track the second lamp stays at half its light */
void lamps_start(TrackColours *c, Glow *g) {
    g[0].level = EVEN; g[0].step = -256; g[1].level = EVEN / 4; g[1].step = 256;
    colours_send(192, 495, c->lamps[0]);
    if (items_on) colours_send(192, 496, c->lamps[1]);
    else { colours_dim(g[1].colours, c->lamps[1], EVEN / 2); colours_send(192, 496, g[1].colours); }
    film_start(&c->film);
}
void lamps_step(TrackColours *c, Glow *g) {
    for (int i = 0; i < 2; i++) {
        if (g[i].step > 0 ? g[i].level >= EVEN : g[i].step < 0 && g[i].level <= EVEN / 4) g[i].step = -g[i].step;
        g[i].level += g[i].step;
    }
    for (int i = 0; i < 2; i++) colours_dim(g[i].colours, c->lamps[i], g[i].level);
    colours_send(192, 495, g[0].colours);
    if (items_on) colours_send(192, 496, g[1].colours);
    film_step(&c->film);
}
static u32 pair(Spot s) { return (u32)(u16)s.y << 16 | (u16)s.x; }
static void slide_show(const Slide *s, int now) { Spot from = s->from[now]; picture_copy(from.x, from.y, s->size.x, s->size.y, s->to.x, s->to.y); }
static void slide_show_now(const Slide *s) {
    u32 p[5]; p[0] = 0x04ffffff; p[1] = 0x80000000; p[2] = pair(s->from[0]); p[3] = pair(s->to); p[4] = pair(s->size);
    packets_send(p);
}
void slides_start(Slides *s, int n) {
    for (; n--; s++) {
        s->now = 0; s->left = s->wait_first; s->wait = (u8)(s->time * PER_SECOND / 60);
        slide_show_now(&s->first); if (s->second.from) slide_show_now(&s->second);
        drawing_wait();
    }
}
void slides_step(Slides *s, int n) {
    for (; n--; s++) {
        if (--s->left) continue;
        s->left = s->wait; if (++s->now >= s->count) s->now = 0;
        slide_show(&s->first, s->now); if (s->second.from) slide_show(&s->second, s->now);
    }
}

/* ---- movers ---- */
static void spin_restart(void *v) { Mover *m = v; m->now = 0; }
static void spin_step(void *v) { Mover *m = v; m->now = (m->now + m->speed) & 4095; }
static void swing_restart(void *v) {
    Mover *m = v; m->u.swing.wait = m->u.swing.first_wait; m->speed = m->u.swing.first_speed;
    m->now = m->speed < 0 ? m->u.swing.most : m->u.swing.least;
}
static void swing_step(void *v) {
    Mover *m = v; s32 end;
    if (m->u.swing.wait > 0) { m->u.swing.wait--; return; }
    m->now += m->speed; end = m->speed < 0 ? m->u.swing.least : m->u.swing.most;
    if (m->speed < 0 ? m->now < end : m->now > end) { m->now = end; m->speed = -m->speed; }
}
static void pendulum_restart(void *v) { Mover *m = v; m->speed = 0; m->now = m->u.pendulum.most; m->u.pendulum.wait = m->u.pendulum.first_wait; }
static void pendulum_step(void *v) {
    Mover *m = v; s32 most = m->u.pendulum.most;
    if (m->u.pendulum.wait > 0) { m->u.pendulum.wait--; return; }
    m->speed -= m->u.pendulum.pull * sine[m->now & 4095] >> 12;
    m->now += m->speed * body_time_step >> 12;
    if (m->now > most) m->now = most; else if (m->now < -most) m->now = -most;
}
static void add(const Movers *list, Mover *m, void (*restart)(void *), u32 restart_at, void (*step)(void *), u32 step_at) {
    m->restart = KEEP(restart, list->code + restart_at); m->step = KEEP(step, list->code + step_at);
    m->next = *list->first; *list->first = m;
    restart(m);
}
void spin_add(const Movers *list, Mover *m, s32 speed) { m->speed = speed; add(list, m, spin_restart, 0x194, spin_step, 0x19c); }
void swing_add(const Movers *list, Mover *m, s32 from, s32 to, s32 speed, s32 wait) {
    m->u.swing.least = from < to ? from : to; m->u.swing.most = from < to ? to : from; m->u.swing.first_speed = speed; m->u.swing.first_wait = wait;
    add(list, m, swing_restart, 0x88, swing_step, 0xbc);
}
void pendulum_add(const Movers *list, Mover *m, s32 pull, s32 most, s32 wait) {
    m->u.pendulum.first_wait = wait; m->u.pendulum.most = most; m->u.pendulum.pull = body_time_step * pull >> 12;
    add(list, m, pendulum_restart, 0x1e0, pendulum_step, 0x1f8);
}
void movers_restart(const Movers *list) { for (Mover *m = *list->first, *next; m; m = next) { next = m->next; call_draw(m->restart, m); } }
void movers_step(const Movers *list) { for (Mover *m = *list->first, *next; m; m = next) { next = m->next; call_draw(m->step, m); } }

/* ---- flying ---- */
static s32 part_of(u32 part, s32 v) { return (s32)((s64)(s32)part * v >> 30); }        /* parts: 1 is 1 << 30 */
/* A curve that goes through both points in the direction each asks for (Hermite) */
void position_between(Position *out, const PathPoint *from, const PathPoint *to, s32 part) {
    u32 t = (u32)part, square = t * t << 6, cube = (t * t >> 5) * t >> 1; s32 at[3];
    for (int i = 0; i < 3; i++)
        at[i] = part_of(cube - square, to->way[i]) + part_of(2 * cube - 3 * square + (1u << 30), from->at[i]) + part_of(3 * square - 2 * cube, to->at[i])
            + part_of(cube - 2 * square + (t << 18), from->way[i]);
    out->x = at[0]; out->z = at[1]; out->y = at[2];
    out->nose = turn_toward(from->nose, to->nose, part); out->bank = turn_toward(from->bank, to->bank, part); out->heading = turn_toward(from->heading, to->heading, part);
}
void flight_start(Flight *f, const PathPoint *path, s32 count, s32 seconds) {
    mem_fill(&f->now, 0, sizeof f->now); f->time = 0;
    f->path = path; f->count = count; f->speed = (count << 12) / (PER_SECOND * seconds);
}
void flight_round(Flight *f) { f->time += f->speed; if (f->time >> 12 >= f->count) f->time = 0; }
void flight_there_and_back(Flight *f) {
    s32 end = (f->count - 1) << 12;
    f->time += f->speed;
    if (f->speed > 0 ? f->time >= end : f->time < 0) { f->time = f->speed > 0 ? end * 2 - f->time : -f->time; f->speed = -f->speed; }
}
const Position *flight_now(Flight *f) {
    s32 n = f->time >> 12, next = n + 1 >= f->count ? 0 : n + 1;
    position_between(&f->now, &f->path[n], &f->path[next], f->time & 4095);
    return &f->now;
}

/* ---- models and paths ---- */
static s32 word(const u8 *at) { s32 v; memory_copy(&v, at, 4); return v; }
static const u8 *extra_next(Extra *e) { const u8 *at = e->at; e->at = at + 4 + word(at); return at; }
Model *extra_model(Extra *e) { Model *m = (Model *)(extra_next(e) + 4); model_prepare(m); return m; }
const PathPoint *extra_path(Extra *e, s32 *count) { const u8 *at = extra_next(e); *count = word(at + 8); return (const PathPoint *)(at + 12); }

void track_hooks_set(TrackHooks *to, const TrackCode *code, TrackColours *c) {
    to->start = KEEP(code->start, code->original[0]); to->step = KEEP(code->step, code->original[1]); to->part = KEEP(code->part, code->original[2]);
    to->draw = KEEP(code->draw, code->original[3]); to->echo = KEEP(code->echo, code->original[4]);
    c->game = to;
}

/* ---- drawing ---- */
/* about how far the camera is: the longest side and a quarter of the other two */
s32 near_camera(s32 x, s32 z, s32 y, s32 distance) {
    s32 a = x - camera.x, b = z - camera.z, c = y - camera.y, longest;
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    if (c < 0) c = -c;
    longest = a > b ? a : b; if (c > longest) longest = c;
    return ((a + b + c - longest) >> 2) + longest < distance;
}
void turn_by(const Position *p) { matrix_turn_x(p->nose); matrix_turn_y(p->bank); matrix_turn_z(p->heading); }
void matrix_push_at(const Position *p) { matrix_push(); matrix_move(p->x, p->z, p->y); }
s32 in_tunnel(const Tunnel *t, int n, s32 distance) {
    for (int i = 0; i < n; i++) if (distance >= t[i].from && distance < t[i].to) return 1;
    return 0;
}
