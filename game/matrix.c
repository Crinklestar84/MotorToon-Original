/* Turning and moving the current view, and walking through the parts of 3D models */
#include "game.h"
#include "callback.h"
#define SIN(a) sine[(a) & 4095]
#define COS(a) sine[((a) + 1024) & 4095]

/* ---- the current view ---- */
void views_clear(void) { view_top = views; }
void view_reset(void) { view_set(&view_plain); views_clear(); }
void matrix_clear(void) { view_set(&view_none); }
void matrix_push(void) { view_get(++view_top); }
void matrix_pop(void) { view_set(view_top--); }

static s64 turned(const Matrix *v, int row, s16 x, s16 y, s16 z) { const s16 *m = v->m[row]; return (s64)(m[0] * x) + m[1] * y + m[2] * z; }

void matrix_move(s32 x, s32 y, s32 z) {
    Matrix v; view_get(&v);
    s16 lx = (s16)x, ly = (s16)y, lz = (s16)z;                             /* in two parts, so that far distances fit */
    s16 hx = (s16)((x - lx) >> 16), hy = (s16)((y - ly) >> 16), hz = (s16)((z - lz) >> 16);
    for (int i = 0; i < 3; i++) v.at[i] = (s32)(v.at[i] + (turned(&v, i, lx, ly, lz) >> 12) + turned(&v, i, hx, hy, hz) * 16);
    view_set(&v);
}

/* Where a point is, as seen from here */
void matrix_apply(Corner *to, const Vertex *p) {
    Matrix v; view_get(&v);
    to->x = (s32)(v.at[0] + (turned(&v, 0, p->x, p->y, p->z) >> 12)); to->y = (s32)(v.at[1] + (turned(&v, 1, p->x, p->y, p->z) >> 12)); to->z = (s32)(v.at[2] + (turned(&v, 2, p->x, p->y, p->z) >> 12));
}

/* Turns two of the three axes toward each other */
static void turn(s32 a, int from, int to) {
    if (!(a & 4095)) return;
    Matrix v; view_get(&v);
    s32 s = SIN(a), c = COS(a);
    for (int i = 0; i < 3; i++) {
        s32 p = v.m[i][from], q = v.m[i][to];
        v.m[i][from] = (s16)((p * c + q * s) >> 12); v.m[i][to] = (s16)((q * c - p * s) >> 12);
    }
    view_set(&v);
}
void matrix_turn_x(s32 a) { turn(a, 1, 2); }
void matrix_turn_y(s32 a) { turn(a, 2, 0); }
void matrix_turn_z(s32 a) { turn(a, 0, 1); }

void matrix_scale(s32 x, s32 y, s32 z) {
    Matrix v; view_get(&v);
    for (int i = 0; i < 3; i++) {
        v.m[i][0] = (s16)(v.m[i][0] * (s16)x >> 12); v.m[i][1] = (s16)(v.m[i][1] * (s16)y >> 12); v.m[i][2] = (s16)(v.m[i][2] * (s16)z >> 12);
    }
    view_set(&v);
}

/* ---- the picture being drawn ---- */
/* What is drawn next goes into the slot for this depth */
void matrix_use(s32 depth) {
    fixed_depth = depth;
    draw_slot = depth < near_limit ? depth_slots : far_limit < depth ? depth_last : depth_slots + (depth >> depth_shift);
}

/* The number of the form 1, 3, 7, 15 ... nearest to a size */
static s32 all_bits(s32 size) { s32 v = 1; while (v < size && 2 * v - size + 1 < size - v) v = 2 * v + 1; return v; }

void area_size_set(DrawArea *a, s32 x, s32 y, s32 w, s32 h) {
    s32 bits_x = all_bits(w), bits_y = all_bits(h);
    a->x = (s16)x; a->y = (s16)y; a->w = (s16)w; a->h = (s16)h;
    a->centre_x = w >> 1; a->centre_y = h >> 1;
    a->outside = (u32)~bits_y << 16 | (~bits_x & 0xffff);
    a->size[0] = a->size[1] = 0; a->size[2] = (s16)(w < bits_x ? bits_x : w); a->size[3] = (s16)(h < bits_y ? bits_y : h);
}
void area_depth_set(DrawArea *a, s32 depth) { a->depth = depth; }
void area_split_set(DrawArea *a, s32 area, s32 depth, s32 far_depth) {
    if (area > 0) a->split_size = area;
    if (depth > 0) a->split_from = (u16)depth;
    if (far_depth > 0) a->split_to = (u16)far_depth;
}
u32 area_mode(void) { return draw_area->mode; }

/* The commands that limit drawing to the part of video memory now being drawn */
void area_place(DrawArea *a, const s16 *at, const s16 *box) {
    u32 x = (u32)(at[0] + box[0]), y = (u32)(at[1] + box[1]), *p = a->start;
    p[5] = 0xe3000000u | y << 10 | x;
    p[7] = 0xe4000000u | (y + (u32)box[3] - 1) << 10 | (x + (u32)box[2] - 1);
    p[9] = 0xe5000000u | y << 11 | x;
}

/* Makes this the picture that is drawn into */
/* How often to halve a depth so that the farthest one falls in the last slot */
static s32 depth_halvings(s32 slots, s32 farthest) {
    s32 n = 0;
    if (!slots) return 31;
    for (; (u32)farthest >= (u32)slots; farthest >>= 1) n++;
    return n;
}
/* distance: from the eye to the screen; nearest: 0 for half of that */
void area_lens_set(DrawArea *a, s32 distance, s32 nearest, s32 farthest) {
    a->distance = distance; a->farthest = farthest;
    a->nearest = nearest > 0 ? nearest : distance / 2;
    a->edge_scale = a->nearest ? distance * 4096 / a->nearest : -1;
    a->depth_bits = depth_halvings(a->slot_count, farthest);
}
/* box: x, y, width, height. slots: a list of packets kept elsewhere, or 0 for a new one each picture */
void area_start(DrawArea *a, s32 slot_count, u32 *slots, const s16 *box) {
    a->next = a->before = 0;
    if (slots) { a->own_slots = 0; a->slots = slots; } else a->own_slots = 1;
    a->slot_count = slot_count;
    if (box) area_size_set(a, box[0], box[1], box[2], box[3]);
    a->depth = 0; a->depth_bits = 0; a->mode = 0xe1000200; a->window = 0xe20ffc00;
    a->view = view_plain;
    a->split_size = 2304; a->split_from = 32; a->split_to = 32767;
}
void view_plain_use(void) { view_set(&view_plain); }
/* lens: smaller sees more; tall: 4096, more or less for a stretched picture */
void area_screen(DrawArea *a, s32 lens, s32 tall, s32 nearest, s32 farthest) {
    area_lens_set(a, a->w * 450 / lens, nearest, farthest);
    matrix_push(); view_plain_use(); matrix_scale(ONE, (ONE << 12) / tall, ONE); view_get(&a->view); matrix_pop();
}
void area_use(DrawArea *a) {
    draw_area = a;
    view_set(&a->view); views_clear();
    depth_slots = a->slots; depth_last = a->slots + a->slot_count - 1;
    depth_shift = (u16)a->depth_bits; screen_distance = (u16)a->distance;
    screen_centre[0] = a->centre_x; screen_centre[1] = a->centre_y;
    near_limit = a->nearest; far_limit = a->farthest; outside_bits = a->outside;
    for (int i = 0; i < 4; i++) picture_box[i] = a->size[i];
    near_scale = a->edge_scale; split_area = -a->split_size; split_near = a->split_from; split_depth = a->split_to;
    view_distance(a->distance); view_centre(a->centre_x, a->centre_y);
    matrix_use(a->depth);
}

/* ---- models ---- */
#define PLACE(p, by) ((void *)((u8 *)(p) + (by)))
/* A file's pointers are right for one place in memory; this makes them right for where it is now. Returns 0 when it is no model. */
Model *model_prepare(Model *m) {
    if (m->magic != 0x306f7067) return 0;                                  /* "gpo0" */
    s32 by = (s32)((u8 *)m - (u8 *)m->self);
    m->self = m; m->vertices = PLACE(m->vertices, by); m->normals = PLACE(m->normals, by);
    for (u32 i = 0; i < m->count; i++) m->parts[i] = PLACE(m->parts[i], by);
    return m;
}
Shapes *shapes_prepare(Shapes *s) {
    if (s->magic != 0x30647067) return 0;                                  /* "gpd0" */
    s32 by = (s32)((u8 *)s - (u8 *)s->self);
    s->self = s; s->vertices = PLACE(s->vertices, by); s->normals = PLACE(s->normals, by);
    for (u32 i = 0; i < s->count; i++) { s->shapes[i].vertices = PLACE(s->shapes[i].vertices, by); s->shapes[i].normals = PLACE(s->shapes[i].normals, by); }
    return s;
}

void vertices_copy(Vertex *to, const Vertex *from, s32 n) { while (n--) *to++ = *from++; }

/* Adds a part of the way toward another shape. The list says which vertices move, and how far. */
void vertices_bend(Vertex *v, const s16 *list, s32 part) {
    v += (u16)list[0];
    u32 n = (u16)list[1];
    for (list += 2; n--; list += 4) {
        s32 d[3];
        for (int i = 0; i < 3; i++) { d[i] = list[i] * (s16)part >> 12; d[i] = d[i] < -32768 ? -32768 : d[i] > 32767 ? 32767 : d[i]; }
        v->x = (s16)(v->x + d[0]); v->y = (s16)(v->y + d[1]); v->z = (s16)(v->z + d[2]);
        v += (u16)list[3];
    }
}
void model_unbend(Model *m, const Shapes *s) {
    if (s->vertex_count) vertices_copy(m->vertices, s->vertices, s->vertex_count);
    if (s->normal_count) vertices_copy(m->normals, s->normals, s->normal_count);
}
void model_bend(Model *m, const Shapes *s, s32 shape, s32 part) {
    if (!part) return;
    if (s->vertex_count) vertices_bend(m->vertices, s->shapes[shape].vertices, part);
    if (s->normal_count) vertices_bend(m->normals, s->shapes[shape].normals, part);
}

#define CUT(kind) const s32 *polygons_cut_##kind(const s32 *p, s32 n, const Vertex *v) { return polygons_cut(kind, p, n, v); }
CUT(10) CUT(12) CUT(14) CUT(16) CUT(18) CUT(20) CUT(22) CUT(24) CUT(26) CUT(27)
typedef const s32 *Polygons(const s32 *p, s32 n, const Vertex *v);
/* By kind: corners, then whether each has a colour and whether there is a texture. The second set cuts polygons at the picture's edges. */
static Polygons *const plain[28] = { [10] = polygons_10, [12] = polygons_12, [14] = polygons_14, [16] = polygons_16, [18] = polygons_18,
    [20] = polygons_20, [22] = polygons_22, [24] = polygons_24, [26] = polygons_26, [27] = polygons_27 };
static Polygons *const cutting[28] = { [10] = polygons_cut_10, [12] = polygons_cut_12, [14] = polygons_cut_14, [16] = polygons_cut_16, [18] = polygons_cut_18,
    [20] = polygons_cut_20, [22] = polygons_cut_22, [24] = polygons_cut_24, [26] = polygons_cut_26, [27] = polygons_cut_27 };

/* A part is a list of commands: draw polygons, turn, move, draw another part */
static void walk(const Model *m, s32 part, PartOther other, Polygons *const *draw) {
    const s32 *p = m->parts[part];
    for (u32 c; (c = (u32)*p++) != 0; ) {
        u32 kind = c >> 24, n = c & 0xffff;
        switch (kind) {
        case 1: walk(m, *p++, other, draw); break;
        case 2: if (other) call_back(other, *p); p++; break;
        case 3: matrix_push(); break;
        case 4: matrix_pop(); break;
        case 5: matrix_turn_x(*p++); break;
        case 6: matrix_turn_y(*p++); break;
        case 7: matrix_turn_z(*p++); break;
        case 8: matrix_move(p[0], p[1], p[2]); p += 3; break;
        case 9: matrix_scale(p[0], p[1], p[2]); p += 3; break;
        default: p = kind < 28 && draw[kind] ? draw[kind](p, (s32)n, m->vertices) : PLACE(p, (c >> 16 & 255) * n); break;
        }
    }
}
/* part: which, or -1 for all */
static void walk_all(const Model *m, s32 part, PartOther other, Polygons *const *draw) {
    if (part >= 0) walk(m, part, other, draw); else for (s32 i = 0; i < (s32)m->count; i++) walk(m, i, other, draw);
}
s32 model_part_draw(const Model *m, s32 part, PartOther other) { walk(m, part, other, plain); return 0; }
s32 model_part_draw_cut(const Model *m, s32 part, PartOther other) { walk(m, part, other, cutting); return 0; }
s32 model_draw(const Model *m, s32 part, PartOther other) { walk_all(m, part, other, plain); return 0; }
s32 model_draw_cut(const Model *m, s32 part, PartOther other) { walk_all(m, part, other, cutting); return 0; }
