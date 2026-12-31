/* Drawing the cars, the ground and what stands on it */
#include "game.h"
#include "callback.h"

/* ---- cars ---- */
static void unbend(int type, int level) { model_unbend(car_models[type][level], car_shapes[type][level]); }
void car_unbend(s32 type, s32 level) {
    if (level >= 2) return;                                   /* the plainest model never bends */
    unbend(type, level); model_unbend(shadow_models[type], shadow_shapes[type]);
}
#ifdef GP_R
void cars_unbend(void) { }
#else
void cars_unbend(void) { for (int i = 0; i < 9; i++) { unbend(i, 0); unbend(i, 1); model_unbend(shadow_models[i], shadow_shapes[i]); } }
#endif

static void bend(int type, int level, int down, int up, s32 part) {
    int shape = part < 0 ? down : up;
    if (part < 0) part = -part;
    model_bend(car_models[type][level], car_shapes[type][level], shape, part);
    model_bend(shadow_models[type], shadow_shapes[type], shape, part);
}
void car_bend(const Car *car, s32 level) {
    if (level >= 2) return;
    if (car->nod) bend(car->type, level, 0, 1, car->nod);
    bend(car->type, level, 3, 2, car->side_lean);
    bend(car->type, level, 4, 5, car->front_turn);
}

static void go_to(const Car *car, const Position *p) {
    matrix_move(p->x, p->z, p->y);
    matrix_turn_z(p->heading + car->lean); matrix_turn_y(p->bank); matrix_turn_x(p->nose);
}

/* How detailed the car needs to be: 0 near to 2 far; -1 when it is behind the eye. Writes the place in the race over it. */
static int choose_level(const Car *car, s32 size) {
    static const Vertex middle = { 0, 0, 0, 0 };
    matrix_push(); matrix_move(car->draw_x, car->draw_z, car->draw_y);
    s32 shown = project_sized(&middle, size), depth = projected_depth(2) >> 2 << 2; u32 xy = projected_xy(2); int behind = project_flags() >> 31;
    matrix_pop();
    if (behind) return -1;
    int level = shown < 200 ? 2 : shown < 500 ? 1 : 0;
    if (level && show_places && (car->player == 1 || car->player == -1)) {
        s32 x = (s16)xy - 6, y = ((s32)xy >> 16) - (shown >> 4) - (shown >> 8);
        matrix_use(depth);
        text_move(x, y); set_shade(255); text_style(0); text_draw(place_mark);
        text_move(x, y - 8);
        if (show_places >= 2) { text_style(1); text_draw(place_names[car->rank]); }
    }
    return level;
}

#ifdef GP_R
/* The formula cars: a body and four wheels that turn, two plainer sets of them for far away, and a shadow, all in one model file */
typedef struct { s16 front_side, front_ahead, front_up, back_side, back_behind, back_up; } WheelPlaces;
enum { SHADOW, BODY, WHEELS = 3, NEXT_SET = 6, PLAIN_BODY = 13 };
static void wheel_draw(const Car *car, const WheelPlaces *p, int n, int part) {
    int front = n < 2; s32 side = front ? p->front_side : p->back_side, up = (front ? p->front_up : p->back_up) - fixed_mul(car->wheel[n].travel, 100);
    matrix_push();
    matrix_move(n & 1 ? side : -side, front ? p->front_ahead : -p->back_behind, up);
    if (front) matrix_turn_z(car->wanted_steer);
    matrix_turn_x(front ? -car->front_spin : -car->rear_spin);
    model_draw(car_models[car->type == 9 ? 9 : 10][0], part, 0);
    matrix_pop();
}
void car_draw(const Car *car, s32 far) {
    static const WheelPlaces places[2] = { { 93, 145, 33, 89, 145, 36 }, { 85, 147, 37, 99, 146, 37 } };
    const WheelPlaces *p = &places[car->type != 9]; Model *m = car_models[car->type == 9 ? 9 : 10][0]; int level = 0;
    (void)far;
    if (detail_by_distance) { level = choose_level(car, 200); if (level < 0) return; }
    matrix_push();
    go_to(car, CAR_DRAWN(car));
    if (level == 2) model_draw(m, car->colours + PLAIN_BODY, 0);
    else {
        int first = level * NEXT_SET;
        model_draw(m, car->colours + BODY + first, 0);
        wheel_draw(car, p, 1, WHEELS + first); wheel_draw(car, p, 0, WHEELS + 1 + first); wheel_draw(car, p, 3, WHEELS + 2 + first); wheel_draw(car, p, 2, WHEELS + 3 + first);
    }
    matrix_pop();
    matrix_push(); go_to(car, CAR_SHADOW(car)); model_draw(m, SHADOW, 0); matrix_pop();
}
#else
void car_draw(const Car *car, s32 far) {
    (void)far;
    int sized = car->resized > 0 && !(car->resized < 30 && !(car->resized & 1)), level = 0, heavy = 0, dizzy = 0;
    s32 wide = sized ? car->size : ONE, high = wide, colours = car->colours;
    if (detail_by_distance) {
        level = choose_level(car, sized ? wide * 200 >> 12 : 200);
        if (level < 0) return;
    }
    if (car->star_time) colours = (colours + (car->star_time < 90 ? car->star_time / 4 + 1 : car->star_time)) % 2;
    if (car->heavy_time > 0) {
        s32 t = car->heavy_time; heavy = !(t < 30 && t % 2);
        s32 flat = t >= 294 && t < 300 ? 300 - t : t >= 289 && t < 294 ? t - 288 : 0;     /* squeezed as the weight comes down on it */
        if (flat) { flat = fixed_div(flat, 30) * 2; sized = 1; high = fixed_mul(ONE - flat, high); wide = fixed_mul(ONE + flat, wide); }
    }
    if (car->dizzy_time > 0) dizzy = !(car->dizzy_time < 30 && car->dizzy_time % 2);
    if (lean_enabled) { car_unbend(car->type, level); car_bend(car, level); }

    matrix_push();
    go_to(car, CAR_DRAWN(car));
    if (sized) matrix_scale(wide, wide, high);
    polygons_drawn += model_draw(car_models[car->type][level], colours, 0);
    matrix_pop();

    if (heavy || dizzy) {                                     /* on the roof */
        s32 up = car_types[car->type].height, side = lean_enabled == 1 ? -car->side_lean : 0;
        if (sized) { up = up * high >> 12; side = side * wide >> 12; }
        up = fixed_mul(up, 100); side = fixed_mul(side, 100);
        matrix_push();
        go_to(car, CAR_DRAWN(car)); matrix_move(side, 0, up);
        if (heavy) polygons_drawn += model_draw(models, 0x15, 0);
        if (dizzy) for (s32 i = 0, angle = (birds_turn << 12) / 30 + 1024; i < 4; i++, angle += 1024) {
            matrix_push();
            matrix_move(sine[angle & 4095] * 100 / 4096, sine[(angle + 1024) & 4095] * 100 / 4096, 50);
            matrix_scale(2048, 2048, 2048);
            polygons_drawn += model_draw(models, 0x16, 0);
            matrix_pop();
            birds_turn++;
        }
        matrix_pop();
    }
    if (car->type != 9 && car->type != 10 && car->stuck_time <= 30) {
        matrix_push();
        go_to(car, CAR_SHADOW(car));
        if (sized) matrix_scale(wide, wide, high);
        polygons_drawn += model_draw(shadow_models[car->type], 0, 0);
        matrix_pop();
    }
}
#endif

void cars_draw(void) {
    for (int i = 0; i < car_count; i++) {
        const Car *car = &cars[i];
        if (car->engine_type < 0 || (car->player == 2 && car->by_computer == 1)) continue;
        s32 far = rough_distance(car->draw_x - camera.x, car->draw_z - camera.z, car->draw_y - camera.y);
        if (far >= 0x8000 || (i == camera_car && far < 200)) continue;
        if (car->shield_time > 0) { if (car->player || car->shield_time % 3) continue; }        /* others cannot see it */
        else if (!(car->stuck_time > TIME(30) && car->stuck_how == 2) && car->stuck_time % 3) continue;
        if (in_view(car->draw_x, car->draw_z)) car_draw(car, far);
    }
}

/* ---- ground and trees ---- */
/* Trees and such: pictures that stand upright and turn toward the eye */
void trees_draw(const Trees *t, s32 square) {
    const TreeList *list = t->square[square];
    for (s32 i = 0; i < list->count; i++) {
        const Tree *tree = &list->tree[i]; const TreeKind *k = &t->kinds[tree->kind];
        Vertex foot = { tree->x, tree->y, tree->z, 0 }, top = foot;
        top.z = (s16)(top.z + k->height);
        project_triangle(&foot, &top, &top);
        s32 depth = projected_depth(0);
        if (project_flags() >> 31 || depth > far_limit) continue;
        u32 a = projected_xy(1), b = projected_xy(0);
        s32 tx = (s16)a, ty = (s32)a >> 16, fx = (s16)b, fy = (s32)b >> 16, up = fy - ty, side = tx - fx, half = k->width >> 1;
        s32 mx = half * (s16)up >> 12, my = half * (s16)side >> 12, h = up < 0 ? -up : up, w = side < 0 ? -side : side;
        const u32 *uv = h + w - ((h < w ? h : w) >> 1) < k->small_below ? k->small : k->large;
        s32 clear = (s32)uv[1] <= 0; u32 *o = packet_alloc(10);
        *o = 0x09000000; ot_link(&depth_slots[depth >> depth_shift], o);
        o[1] = clear ? 0x2f000000 : 0x2d000000;
        o[2] = (u32)(ty - my) << 16 | ((tx - mx) & 0xffff); o[3] = uv[0];
        o[4] = (u32)(fy - my) << 16 | ((fx - mx) & 0xffff); o[5] = clear ? uv[1] & 0x7fffffff : uv[1];
        o[6] = (u32)(ty + my) << 16 | ((tx + mx) & 0xffff); o[7] = uv[2] & 0xffff;
        o[8] = (u32)(fy + my) << 16 | ((fx + mx) & 0xffff); o[9] = uv[2] >> 16;
    }
}

/* Lights: eight-pointed stars, that turn as the eye turns */
void flares_draw(const FlareList *list) {
    const u32 edge = 0xff3232, middle = 0xffffff; u32 mode = (draw_area->mode & ~0x19fu) | 0x20;     /* added to what is behind */
    for (s32 i = 0; i < list->count; i++) {
        s32 shown = project_sized(&list->at[i], 200), depth = (projected_depth(2) >> 2 << 2) - 30;
        if (project_flags() >> 31 || depth > far_limit || depth < near_limit) continue;
        u32 xy = projected_xy(2); s32 x = (s16)xy, y = (s32)xy >> 16, dx = x - 160, dy = y - 120, off = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        s32 turn = off * off >> 4, size = (shown >> 4) + 8, small = (size >> 3) + 1;
        s32 px = sine[(turn + 0x200) & 4095] * size >> 12, py = -(sine[(turn + 0x600) & 4095] * size >> 12);       /* a point of the star */
        s32 ix = sine[(turn + 0x400) & 4095] * small >> 12, iy = -(sine[(turn + 0x800) & 4095] * small >> 12);     /* between two points */
        u32 *slot = &depth_slots[depth >> depth_shift];
        for (int k = 0; k < 4; k++) {
            u32 *o = packet_alloc(k == 3 ? 10 : 9), *p = o;
            *p++ = k == 3 ? 0x09000000 : 0x08000000;
            if (k == 3) *p++ = mode;
            p[0] = 0x3a003232; p[1] = (u32)(y + py) << 16 | ((x + px) & 0xffff);
            p[2] = edge; p[3] = (u32)(y + iy) << 16 | ((x + ix) & 0xffff);
            s32 t = px; px = py; py = -t; t = ix; ix = iy; iy = -t;                                                 /* a quarter turn */
            p[4] = edge; p[5] = (u32)(y + iy) << 16 | ((x + ix) & 0xffff);
            p[6] = middle; p[7] = xy;
            ot_link(slot, o);
        }
    }
}

/* Some parts of the ground turn or move: what does that differs by track */
void ground_part_turn(s32 part) { if (ground_part_mover) call_back(ground_part_mover, part); }

#define FIRST_PART 1024                                       /* the parts before it make up the sky and such */
/* Draws the squares of the map that can be seen (view_update found out which) */
void ground_draw(void) {
    u16 part[1024]; u8 listed[1024]; int count = 0;
    mem_fill(listed, 0, sizeof listed);
    for (int y = view_extent.min; y <= view_extent.max; y++) for (int x = view_extent.left[y]; x <= view_extent.right[y]; x++) {
        const u32 *list = ground_squares->square[y][x];
        if (list) for (u32 n = *list++ & 0xffff; n; n--, list++) if (!listed[(*list & 0xffff) - FIRST_PART]) { listed[(*list & 0xffff) - FIRST_PART] = 1; part[count++] = (u16)*list; }
    }
    for (int i = 0; i < count; i++) polygons_drawn += model_draw_cut((const Model *)ground_map, part[i], ground_part_turn);
    for (int y = view_extent.min; y <= view_extent.max; y++) for (int x = view_extent.left[y]; x <= view_extent.right[y]; x++) {
        if (!ground_trees->square[y * 32 + x]) continue;
        matrix_push(); matrix_move(x * 4096 - 63488, y * 4096 - 63488, 0);
        trees_draw(ground_trees, y * 32 + x);
        if (ground_flares && ground_flares->square[y][x]) flares_draw(ground_flares->square[y][x]);
        matrix_pop();
    }
}
