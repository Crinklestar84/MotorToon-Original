/* PC, bonus games: Sony's way to draw a model. Each group of its polygons begins with how many there are and their kind; every polygon
   becomes a packet in the list sorted by distance. Near ones are cut into smaller pieces, so that their pictures keep their shape. */
#include "bonus_pc.h"
enum { LIT_NOT = 1, MIX = 2, TEXTURED = 4, FOUR = 8, SMOOTH = 0x10, POLYGON = 0x20, CORNERS = 4, DEEPEST = 7 };
typedef struct { const Vertex *vertices; u32 vertices_n; const Vertex *normals; u32 normals_n; const u8 *polygons; u32 count; s32 scale; } ModelPart;      /* as in the file; model_ready made addresses of the three */
typedef struct { Vertex v; u32 uv, colour, xy; s32 depth; } Corner;
typedef struct { int corners, textured, smooth; u32 code, colours, page, *slot; int depth; } Kind_;
static u32 *packet_at; static int mixes;
void packet_room_set(void *at) { packet_at = at; }

static void place_in(u32 *slot, u32 *packet, u32 words) { *packet = words << 24 | (*slot & 0xffffff); *slot = (*slot & 0xff000000) | ((u32)(size_t)packet & 0xffffff); }
static void packet_make(const Kind_ *k, Corner *const c[CORNERS]) {
    u32 *p = packet_at + 1;
    for (int i = 0; i < k->corners; i++) {
        if (!i) *p++ = (c[0]->colour & 0xffffff) | k->code << 24; else if (k->smooth) *p++ = c[i]->colour;
        *p++ = c[i]->xy;
        if (k->textured) *p++ = (c[i]->uv & 0xffff) | (i == 0 ? k->colours << 16 : i == 1 ? k->page << 16 : 0);
    }
    place_in(k->slot, packet_at, (u32)(p - packet_at) - 1); packet_at = p;
}

/* ---- cutting ---- */
static int outside(const Kind_ *k, Corner *const c[CORNERS]) {
    s32 x = screen_middle(0), y = screen_middle(1), w = screen_size(0) / 2, h = screen_size(1) / 2; int near_ = 0, left = 0, right = 0, up = 0, down = 0;
    for (int i = 0; i < k->corners; i++) {
        s32 at = (s16)c[i]->xy, line = (s16)(c[i]->xy >> 16);
        near_ += c[i]->depth < view_distance_now() / 2; right += at > x + w; left += at < x - w; down += line > y + h; up += line < y - h;
    }
    return near_ == k->corners || right == k->corners || left == k->corners || down == k->corners || up == k->corners;
}
static void between(const Kind_ *k, Corner *to, const Corner *a, const Corner *b) {
    to->v.x = (s16)((a->v.x + b->v.x) >> 1); to->v.y = (s16)((a->v.y + b->v.y) >> 1); to->v.z = (s16)((a->v.z + b->v.z) >> 1);
    if (k->textured) for (int i = 0; i < 16; i += 8) to->uv = (to->uv & ~(0xffu << i)) | ((a->uv >> i & 255) + (b->uv >> i & 255)) / 2 << i;
    if (k->smooth) for (int i = 0; i < 24; i += 8) to->colour = (to->colour & ~(0xffu << i)) | ((a->colour >> i & 255) + (b->colour >> i & 255)) / 2 << i;
    else to->colour = a->colour;
}
static void middle(const Kind_ *k, Corner *to, Corner *const c[CORNERS], const Corner *a, const Corner *b) {
    if (!k->smooth && !k->textured) { between(k, to, a, b); return; }
    to->v.x = (s16)((c[0]->v.x + c[1]->v.x + c[2]->v.x + c[3]->v.x) >> 2); to->v.y = (s16)((c[0]->v.y + c[1]->v.y + c[2]->v.y + c[3]->v.y) >> 2); to->v.z = (s16)((c[0]->v.z + c[1]->v.z + c[2]->v.z + c[3]->v.z) >> 2);
#define ALL(of, i) (((c[0]->of >> (i) & 255) + (c[1]->of >> (i) & 255) + (c[2]->of >> (i) & 255) + (c[3]->of >> (i) & 255)) / 4 << (i))
    to->uv = ALL(uv, 0) | ALL(uv, 8); to->colour = k->smooth ? ALL(colour, 0) | ALL(colour, 8) | ALL(colour, 16) : c[0]->colour;
}
static void project_3(Corner *a, Corner *b, Corner *c) {
    Corner *all[3]; all[0] = a; all[1] = b; all[2] = c;
    project_triangle(&a->v, &b->v, &c->v);
    for (int i = 0; i < 3; i++) { all[i]->xy = projected_xy(i); all[i]->depth = projected_depth(i); }
}
static void cut(const Kind_ *k, Corner *const c[CORNERS], int level) {
    Corner m[5]; Corner *n[5][CORNERS]; int pieces = 0;
    if (outside(k, c)) return;
#define PIECE(a, b, d, e) do { n[pieces][0] = (a); n[pieces][1] = (b); n[pieces][2] = (d); n[pieces][3] = (e); pieces++; } while (0)
    memset(m, 0, sizeof m);
    if (k->corners == 3) {
        between(k, &m[0], c[0], c[1]); between(k, &m[1], c[1], c[2]); between(k, &m[2], c[2], c[0]); project_3(&m[0], &m[1], &m[2]);
        if (level + 1 == k->depth) { PIECE(c[1], &m[1], &m[0], 0); PIECE(&m[0], &m[1], &m[2], 0); PIECE(c[0], &m[0], &m[2], 0); PIECE(c[2], &m[2], &m[1], 0); }
        else { PIECE(c[0], &m[0], &m[2], 0); PIECE(c[1], &m[1], &m[0], 0); PIECE(c[2], &m[2], &m[1], 0); PIECE(&m[0], &m[1], &m[2], 0); }
    } else {
        between(k, &m[0], c[0], c[1]); between(k, &m[1], c[0], c[2]); between(k, &m[2], c[3], c[1]); between(k, &m[3], c[3], c[2]); middle(k, &m[4], c, &m[0], &m[3]);
        project_3(&m[0], &m[1], &m[4]); project_3(&m[2], &m[3], &m[4]);
        PIECE(c[0], &m[0], &m[1], &m[4]); PIECE(c[1], &m[2], &m[0], &m[4]); PIECE(c[2], &m[1], &m[3], &m[4]); PIECE(c[3], &m[3], &m[2], &m[4]);
    }
    for (int i = 0; i < pieces; i++) if (level + 1 == k->depth) packet_make(k, n[i]); else cut(k, n[i], level + 1);
}

/* ---- one group of polygons ---- */
static u32 word_at(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
static u32 half_at(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8; }
static const u8 *group_draw(const ModelPart *m, const u8 *p, const Order *o, s32 shift, int depth) {
    u32 count = half_at(p), kind = p[3] & 0xfd; int lit = !(kind & LIT_NOT), corners = kind & FOUR ? 4 : 3, textured = (kind & TEXTURED) != 0, smooth = (kind & SMOOTH) != 0;
    if ((kind & 0xe0) != POLYGON) model_strange(kind);
    while (count--) {
        const u8 *at = p + 4; Corner c[CORNERS]; Corner *all[CORNERS]; const Vertex *normal[CORNERS]; Kind_ k; int colours = lit ? !textured : smooth ? corners : 1; s32 far_;
        memset(c, 0, sizeof c); memset(normal, 0, sizeof normal);
        k.corners = corners; k.textured = textured; k.smooth = smooth; k.depth = depth; k.code = kind | (u32)mixes << 1; k.colours = half_at(p + 6); k.page = half_at(p + 10);
        if (textured && !lit) k.code &= ~1u;                                   /* the last bit would draw the picture without its light */
        if (textured) for (int i = 0; i < corners; i++, at += 4) c[i].uv = word_at(at);
        for (int i = 0; i < corners; i++) c[i].colour = 0x808080;
        for (int i = 0; i < colours; i++, at += 4) c[i].colour = word_at(at);
        if (colours == 1) for (int i = 1; i < corners; i++) c[i].colour = c[0].colour;
        for (int i = 0; i < corners; i++) { if (lit && (smooth || !i)) { normal[i] = m->normals + half_at(at); at += 2; } c[i].v = m->vertices[half_at(at)]; at += 2; all[i] = &c[i]; }
        p = p + ((at - p + 3) & ~3);
        project_triangle(&c[0].v, &c[1].v, &c[2].v);
        if (!depth && (s32)project_flags() < 0) continue;
        if (projected_area() <= 0) continue;
        for (int i = 0; i < 3; i++) { c[i].xy = projected_xy(i); c[i].depth = projected_depth(i); }
        if (corners == 4) {
            project_corner(&c[3].v);
            if (!depth && (s32)project_flags() < 0) continue;
            c[3].xy = projected_xy(2); c[3].depth = projected_depth(2);
        }
        far_ = projected_average(corners);
        if (lit) for (int i = 0; i < (smooth ? corners : 1); i++) c[i].colour = light_on(normal[i], c[i].colour);
        k.slot = o->slots + (((u32)(far_ & 0xffff) - o->from) >> shift & 0xffff);
        if (depth) cut(&k, all, 0); else packet_make(&k, all);
    }
    return p;
}
void model_draw(Thing *t, Order *o, s32 shift, void *work) {
    const ModelPart *m; const u8 *p; u32 left; int depth;
    (void)work;
    if (t->how >> 31 || !t->model) return;                                     /* hidden; or none, as in Tank Combat's hidden editor: the PS1 finds nothing to draw at address 0 */
    m = (const ModelPart *)(const void *)t->model; depth = (int)(t->how >> 9 & DEEPEST); mixes = (int)(t->how >> 30 & 1); p = m->polygons;
    for (left = m->count; left; ) { left -= half_at(p); p = group_draw(m, p, o, shift, depth); }
}

/* ---- getting a loaded model ready ---- */
void model_ready(u32 *model) {
    u32 *part = model + 2;
    if (model[0] & 1) return;
    model[0] |= 1;
    for (s32 i = 0; i < (s32)model[1]; i++, part += 7) for (int k = 0; k < 6; k += 2) part[k] += (u32)(size_t)(model + 2);
}
/* neighbours of one kind become a group: the first gets their number */
static u32 record_size(const u8 *p) {
    u32 kind = p[3], corners = kind & FOUR ? 4 : 3, lit = !(kind & LIT_NOT), words = 1 + (kind & TEXTURED ? corners : 0);
    if (!lit) return (words + (kind & SMOOTH ? corners : 1) + (corners + 1) / 2) * 4;
    if (!(kind & TEXTURED)) words += p[2] & 4 && corners == 3 ? 3 : 1;                  /* one colour, or one for each corner */
    return (words + ((kind & SMOOTH ? 2 * corners : corners + 1) + 1) / 2) * 4;
}
void model_link(const u32 *model, Thing *t, s32 which) {
    const ModelPart *m; u8 *p, *first = 0; u32 same = 0;
    model += which * 7; t->model = model; m = (const ModelPart *)(const void *)model; p = (u8 *)(size_t)m->polygons;
    for (u32 i = 0; i < m->count; i++) {
        if (!first || first[3] != p[3]) { if (first) { first[0] = (u8)same; first[1] = (u8)(same >> 8); } first = p; same = 0; }
        same++; p += record_size(p);
    }
    if (first) { first[0] = (u8)same; first[1] = (u8)(same >> 8); }
}
