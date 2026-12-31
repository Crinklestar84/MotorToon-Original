#ifndef GAME_H
#define GAME_H
#include "types.h"
#include "geometry.h"
typedef struct Node { struct Node *prev, *next; } Node;
typedef void (*Hook)(void);
typedef s32 (*Asked)(s32);                                            /* a question to a part of the game chosen at run time */
/* Fixed point: 4096 is 1.0. Angles: 4096 is a full turn. */
#define ONE 4096
#define NO_GROUND 0x7fffffff

typedef struct { s32 x, y; } Point;
typedef struct { s32 x, y, z; } Corner;

/* ---- maths ---- */
s32 fixed_mul(s32 a, s32 b);
s32 fixed_div(s32 a, s32 b);
s32 wrap_angle(s32 a);
s32 square_root_whole(s32 a);
s32 square_root(s32 a);
s32 arctan2(s32 y, s32 x);
u32 random16(void);
s32 line_x_at(s32 x0, s32 y0, s32 x1, s32 y1, s32 y);
s32 cross_product(const Point *a, const Point *b, const Point *c);
void rotation_axes(s32 *right, s32 *forward, s32 *up, s32 roll, s32 pitch, s32 yaw);
void *mem_fill(void *to, s32 value, s32 size);
void *memory_copy(void *to, const void *from, s32 size);

/* ---- the two games ----
   Grand Prix R (GP_R) is a second program on the disc, made from the same source: its own cars, 60 steps a second instead of 30, and no weapons */
#ifdef GP_R
enum { PER_SECOND = 60, SCREENS_EACH = 1, CAR_TYPES = 11 };
#else
enum { PER_SECOND = 30, SCREENS_EACH = 2, CAR_TYPES = 9 };
#endif
#define TIME(n) ((n) * PER_SECOND / 30)                               /* thirtieths of a second, in steps */
#ifdef GP_R
enum { storm_time = 0, storm_owner = -1, quake_time = 0 };             /* no items, so no storms or earthquakes */
#endif
enum { STEP_TIME = 4096 / PER_SECOND };                               /* one step; 4096 is a second */

/* ---- cars and the ground ---- */
enum { GROUND_WALL = 9, GROUND_BRIDGE = 10, GROUND_PIT = 13 };       /* low 4 bits of a ground kind */
typedef struct { s32 kind; s16 state, x, z, drop; s32 height, travel, push; } Wheel;   /* x, z, drop: from the car's middle; state: 0 touching, 1 in the air, -1 at the stop */
typedef struct { s32 rate, drag, damping, limit; } SpringType;
typedef struct { s32 at, speed, pull; } Spring;
typedef struct { s16 count; u8 open_low, open_high; const s32 *at, *value; } Curve;    /* open: goes on past its first or last point */
typedef struct {
    s32 front, rear, width, height, middle_height, mass, lean_limit, steer_force, turn_rate, nose_rate, bank_rate, lowest;
    s32 spring_rest, spring_max, spring_rate, spring_damping;
    s32 ride_height, cornering, top_speed, grip_loss, grip_gain, slides, slide_drag, slide_show, steer_drag;
    Curve engine_curve; s32 top_revs;
    union { u8 gears; s32 gear_speed[6]; } box;                       /* gear_speed[1] and up; its first byte is the number of gears */
    s32 gear_ratio[7], gear_force[7], wheel_size, engine_mass, engine_drag, unkd0, gear_mass[7], brake_force, air_drag, top_force, resized_force;
    SpringType lean_spring, nod_spring;
    s32 balance_speed_drag, balance_steer, balance_push, balance_back, balance_drag, turn_drag, lean_to_steer;
#ifdef GP_R
    s32 tyre_front, tyre_rear, wing_front, wing_rear;
#endif
} CarType;
enum { PEDAL_GO, PEDAL_SLOW, PEDAL_SLIDE, PEDAL_BRAKE, PEDAL_BRAKE_HARD = 4 };
typedef struct Car {
    s8 number, player, engine_type, colours, type, chased, path, rescue_path, astray, camera_view, pedal, can_brake, steer_next, finished; u8 rank; s8 lap;   /* player: 0 or 1 */
/*010*/ s32 lap_time; u8 off_road, off_track, past_half; s8 loose_heading; s32 pace, size; s32 slowed;
/*024*/ s32 draw_x, draw_z, draw_y, draw_nose, draw_bank, drift, shadow_x, shadow_z, ground_y, shadow_nose, shadow_bank, shadow_heading;
/*054*/ s32 x, z, y, nose, bank, heading, forward_x, forward_z, pitch, right_x, right_z, roll, up_x, up_z;
/*08c*/ s32 up_y; s32 wanted_steer, catch_up, speed, slide_speed, speed_x, speed_z, fall_speed, travel_angle, steer, throttle, brake;
/*0bc*/ s32 screech, wheelspin, skid; u8 gear, landing; s16 hit_time; s16 front_turn, dial_speed, dial_revs, dial_power; s32 shown_steer, lean, side_lean, nod, landing_force, across;
/*0ec*/ s32 distance, distance_before; s32 track_part, rescue_distance, power, cornering, item_wait, corner_speed_now, corner_speed, brake_force; s8 by_computer; u8 item_count; s16 next_guide; s32 slipstream, less_drag;
/*120*/ Wheel wheel[4]; Spring lean_spring, nod_spring; s32 grip, revs; u8 holding, trick; u16 trick_time; s16 front_spin, rear_spin; s32 boost, nose_speed, bank_speed; s8 on_coin, on_dash, on_jump; u8 coins;
/*1b8*/ u16 stuck_time; u8 stuck_how; s8 item; u16 item_time, item_soon; u16 dash_time, dizzy_time, shield_time, resized, star_time, heavy_time, boosting, frozen_time; u8 behind, missile_view; u16 still_time; s8 steer_before[TIME(6)];
#ifndef GP_R
    u8 unk1da[2];
#endif
   
} Car;
typedef struct { s32 x, z, y, heading, body_height, wheel[4]; } Place;
typedef struct { s32 steer, throttle, brake; s8 reverse, engine_on; } Controls;
typedef struct { u8 kind; s8 steer; u8 gas, reverse, brake, unk5, look, item, behind, start, over; } Buttons;   /* what a player does; over: the recording has ended; kind: 0 nothing, 1 buttons, 2 a stick; look: see camera.c */
const Buttons *buttons_of(s32 player);
const Buttons *buttons_nothing(void);
void buttons_clear(s32 player);
u32 buttons_pack(s32 player, s32 is_short);                           /* for a recorded race */
void buttons_unpack(s32 player, u32 v);
typedef struct {                                                      /* the moving body of the car being worked out */
    s32 forward_x, forward_z, pitch, right_x, right_z, roll, up_x, up_z, up_y, pace, shown_lean, shown_nod, corner[4];
#ifdef GP_R
    s32 gain, side_gain, front_slides, rear_slides, unk50, unk54, front_load, rear_load;      /* game/r/wheels.c */
#endif
/*040*/ s32 pull_1, pull_2, pull_3, force_front, force_rear, drag, drive_front, drive_rear, brake_front, brake_rear;
/*068*/ s32 push; s32 old_x, old_z, old_y, body_height; Place free;          /* the last place where it hit nothing */
/*0a0*/ s32 step_x, step_z, step_y, step_heading, step_body, speed_x, speed_z, speed_y; s32 unkc0, wheel_hold, wheel_speed, wheel_slip; Controls controls; s32 air, turn_speed; s8 hit, slow_wheels; s16 rolled;
} Body;
void car_push_along(Car *car, s32 direction);
void car_guided(Car *car);
void car_dash(Car *car);
void car_put_back(Car *car, s32 guide);
void car_rescue(Car *car);
void physics_setup(void);
void corner_clear(Corner *c);
void car_step(Car *car);
s32 car_try_step(Car *car);
void car_follow_guides(Car *car, s32 set_target);
void car_lean(Car *car);
void car_show(Car *car);
void car_drive(Car *car);
void car_forces(Car *car, s32 mode);
void guide_choose(Car *car);
void car_bounce(Car *car, s32 wheels);
void car_stuck(Car *car, s32 how);
void car_slide_show(Car *car);
s32 car_trick(Car *car);
void trick_knocked(Car *car);
void trick_spin(Car *car);
void trick_blown(Car *car);
void controls_read(Car *car, const Buttons *b, Controls *out);
void controls_use(Car *car);
void car_start_guides(Car *car);
s32 jump_speed(const Car *car, s32 height);
void car_jump(Car *car);
void car_blow_up(Car *car, s32 time, s32 side, s32 front, s32 height);
void car_spin(Car *car, s32 time);
void contacts_expire(Car *car);
void contacts_use(Car *car);
void timers_step(Car *car);
void shadow_from_wheels(Car *car);
void body_start(Car *car);
void slide_show_start(Car *car);
void car_show_now(Car *car);
void catch_up(Car *ahead, Car *car);
/* ---- items ---- */
enum { ITEM_NONE = -1, ITEM_READY = -2, ITEM_BULLETS = 0, ITEM_DASH = 3, ITEM_JUMP, ITEM_SHIELD = 6, ITEM_GROW, ITEM_SHRINK, ITEM_TRAP, ITEM_QUAKE, ITEM_STAR = 12, ITEM_STEAL, ITEM_STORM, ITEM_BOOST = 16 };
typedef struct { s16 result, stopped; u16 steps, time, angle, turn, stop_angle, offset, speed, fall, bounces; s16 x, y, z; u16 state, count; const s8 *items, *showing; } Reel;
void storms_clear(void);
void storms_step(void);
s32 storm_start(s32 car);
s32 quake_start(s32 car);
void coin_take(Car *car);
s32 item_reel(Car *car);
void item_say(s32 item, s32 car);
void item_drop(Car *car);
void item_use(Car *car);
void item_fire_step(Car *car);
void items_player(Car *car, const Buttons *b);
s32 rival_near(Car *car);
void items_computer(Car *car);
s32 reel_is_idle(s32 player);
void reel_items(s32 player, const void *items, s32 count);
s32 reel_start(s32 player);
s32 reel_stop(s32 player);
s32 reel_result(s32 player);
s32 reel_drop(s32 player);
s32 reel_change(s32 player, s32 item);
void reel_clear(s32 player);
void reels_clear(void);
void reels_step(s32 unused);
void reel_draw(void);
s32 rival_find(const Car *car);
void play_sound_of(s32 n, s32 car);
s32 guide_ahead(const Car *car);
/* ---- weapons and effects ---- */
typedef struct { s32 x, z, y, nose, bank, heading; } Position;
/* a point of a path: x, z, y; the turns; and which way it goes on from there */
typedef struct { s32 at[3]; s16 nose, bank, heading, way[3]; } PathPoint;
void position_between(Position *out, const PathPoint *from, const PathPoint *to, s32 part);
#define CAR_DRAWN(car) ((const Position *)&(car)->draw_x)
#define CAR_SHADOW(car) ((const Position *)&(car)->shadow_x)
typedef struct Billboard {                                            /* a Node of the pool; step: what changes it, called by address */
    struct Billboard *prev, *next; s32 x, z, y; u32 step; s32 image; s16 size, frame; union { const s32 *images; struct { u8 left, frame, speed; } b; } u;
} Billboard;
void dust_step(Billboard *p);
void spark_step(Billboard *p);
void star_step(Billboard *p);
void smoke_step(Billboard *p);
void car_dust(const Car *car);
#define NO_MODEL 0xff
enum { EFFECT_COIN, EFFECT_MINE, EFFECT_SMOKE, EFFECT_PUFF, EFFECT_OIL, EFFECT_BLAST, EFFECT_SPLASH, EFFECT_CLOUD };
typedef struct {                                                      /* live: 1 cannot hit the car that made it yet, 2 can hit all */
    s8 kind, live; u8 model, shadow_model; Billboard *sprite; u16 time; s8 owner; u8 falls; s32 fall_speed, floor; Position at, shadow;
} Effect;
typedef struct { s32 height, reach; } EffectType;
enum { WEAPON_SHELL, WEAPON_MISSILE, WEAPON_DIZZY, WEAPON_BOMB, WEAPON_WEIGHT };
typedef struct {
    s8 kind, live; u8 model, shadow_model; Billboard *sprite; s32 dir_x, dir_z, dir_y, speed, speed_x, speed_z, speed_y, spin, turn;
    u16 time; s8 owner, target; Position at, shadow;
} Weapon;
s32 effect_new(s32 kind);
void effect_start(Effect *e, const Position *place, s32 owner);
void effect_size_set(s32 kind);
void effects_clear(void);
void effect_end(Effect *e);
void effect_to_blast(Effect *e);
void effect_to_puff(Effect *e);
void effect_step(Effect *e);
void effects_step(void);
void effect_draw(const Effect *e);
void effects_draw(void);
void weapon_size_set(s32 kind);
void weapons_clear(void);
void things_clear(void);
s32 car_touches(const Car *car, const Position *thing, s32 reach, s32 *where);
void things_hit_car(Car *car);
s32 target_find(s32 car, s32 dir_x, s32 dir_z);
void weapon_fire(Weapon *w, Car *car);
void weapon_end(Weapon *w);
void weapon_smoke(Weapon *w);
void weapon_blast(Weapon *w);
void weapon_puff(Weapon *w);
void weapon_steer(Weapon *w);
void weapon_step(Weapon *w);
void weapons_step(void);
void weapon_draw(const Weapon *w);
void weapons_draw(void);
void matrix_scale(s32 x, s32 y, s32 z);
void matrix_use(s32 n);
void text_style(s32 n);
void text_move(s32 x, s32 y);
void text_draw(const char *text);
void body_springs(Car *car);
void spring_step(const SpringType *t, Spring *s, s32 force);
s32 turn_toward(s32 from, s32 to, s32 amount);
s32 angle_difference(s32 a, s32 b);
s32 curve_at(const Curve *c, s32 at);
s32 engine_force(Car *car, s32 throttle);
s32 wheel_force(Car *car, s32 throttle);
void gear_choose(Car *car);
void tilt_wheels(Car *car);
void tilt_body(Car *car);
void wheels_by_heading(Car *car);
void wheels_by_drift(Car *car);
void wheel_ground(Car *car, Wheel *w, s32 y, s32 *ground, s32 *bridge);
s32 car_on_ground(Car *car, s32 body_y);
void car_move(Car *car, s32 heading);
void play_sound(s32 n);
s32 floor_below(s32 x, s32 z, s32 y, s32 *kind);
s32 road_height(s32 x, s32 z);
typedef struct { u16 corner[4]; s32 kind; } GroundPiece;             /* corner[3] is 0xffff for a triangle */
typedef struct { u8 unk0[0x14]; const Vertex *corners; u8 unk18[4]; const u32 *squares[32][32]; } GroundMap;
const GroundPiece *ground_piece_at(u32 at, const GroundPiece *from, const GroundPiece *end, const Vertex *corners);
s32 triangle_height(u32 at, const Vertex *a, const Vertex *b, const Vertex *c);
s32 quad_height(u32 at, const Vertex *a, const Vertex *b, const Vertex *c, const Vertex *d);
void quad_sample(s32 x, s32 z, s32 *value, s32 *across, const s32 *xs, const s32 *zs, const s32 *values, const s32 *across_range);
s32 ground_query(s32 x, s32 z, s32 y, s32 *kind);
s32 find_floor(s32 x, s32 z, s32 y, s32 *kind, s32 *bridge);
s32 is_rough(s32 kind);
void contact_expire(Wheel *w);
void contact_side(const Wheel *w, s32 *first, s32 *second, s32 *third);
void contact_update(Car *car, Wheel *w, s32 body_y, s32 ground, s32 y);
s32 suspension_force(Car *car, Wheel *w, s32 y);
void place_wheels(Car *car, s32 angle);

/* ---- one step of the race, and the camera ---- */
#define ANGLE(y, x) (arctan2(y, x) * 83442 >> 19)                     /* radians to 4096 in a turn */
void cars_clear(void);
void catch_up_clear(void);
void hits_clear(void);
void hit_clear(Car *car);
void cars_hit(Car *a, Car *b);
void car_motion_wheels(Car *car);
void car_motion_hover(Car *car);
void car_motion_leaning(Car *car);
void car_places(Car *car);
void car_reset(Car *car);
void hit_note(s32 strength, s32 side, s32 front);
s32 rough_distance(s32 dx, s32 dz, s32 dy);
void car_update(Car *car, const Buttons *b);
void car_items(Car *car, const Buttons *b);
void race_run(void);
typedef struct { s32 want[5], speed[5], now[5]; } CameraMove;
void look_at(Position *out, const Position *from, const Position *to);
void camera_start(Position *c, const Car *car);
s32 camera_is_outside(const Car *car);
void camera_follow(Position *c, Car *car, const Buttons *b);
void camera_follow_weapon(Position *c, const Weapon *w, const Buttons *b);

/* ---- laps ---- */
typedef struct { s32 x, z, right_x, right_z, left_x, left_z, along_x, along_z, end, left_value, right_value; } TrackPart;   /* end: distance from the start line */
typedef struct { s32 count, half_way; TrackPart part[1]; } TrackPath;
typedef struct { s32 pedal, x, z, y, across, distance, bend, nose, bank, heading; } Guide;     /* where opponents aim */
typedef struct { s32 count; Guide point[1]; } GuideList;
typedef struct { s32 count; GuideList *path[1]; } Guides;
s32 path_find(const TrackPath *path, s32 from, s32 x, s32 z, s32 *value, s32 *distance);
s32 path_direction(const TrackPath *path, s32 unused, s32 at, s32 *angle, s32 *bend);
s32 point_in_quad(u32 at, u32 a, u32 b, u32 c, u32 d);
void time_text(char *to, s32 t);
char *text_copy(char *to, const char *from);
s32 time_text_signed(char *to, s32 t);
s32 lap_update(Car *car, s32 keep_laps);
s32 path_point(const TrackPath *path, s32 side, s32 at, s32 *x, s32 *z, s32 *angle);
s32 ground_slope(s32 *height, s32 *nose, s32 *bank, s32 x, s32 z, s32 heading);
s32 start_height(void);
void guides_prepare(void);
s32 guides_split(void);
s32 guide_other_path(s32 path);
void guide_find(Car *car);
void times_clear(void);
s32 lap_is_best(s32 car, s32 lap);
s32 single_lap_is_best(s32 car, s32 lap);
s32 race_is_best(s32 car);
void cars_locate(s32 keep_laps);
void order_sort(s32 lap, s32 split);
void order_update(s32 lap, s32 split);
void gap_to_record(s32 car, s32 lap, s32 split);
void gap_to_leader(s32 car, s32 lap, s32 split);
void gap_to_rival(s32 car, s32 lap, s32 split);
void race_step(void);
void ranks_update(void);
s32 cars_compare(s32 a, s32 b);
void cars_lead(const Car *a, const Car *b, s32 *laps, s32 *distance);

/* ---- messages ---- */
typedef struct { s32 time; s16 x, y; s32 style; u32 colour; char text[16]; } Message;
void message_show(s32 time, s32 x, s32 y, s32 unk, u32 colour, const char *text);
void message_gap(s32 t);
void message_leader(void);
void message_your_point(void);
void message_rival_point(void);
void message_your_match(void);
void message_rival_match(void);
void message_deuce(void);
void message_advantage(void);
void message_behind(void);
void message_sudden_death(void);

/* ---- drawing ---- */
typedef struct { s16 x, y; u16 uv, depth; } SplitPoint;
typedef struct { s32 x, y; u32 colour; u16 uv, depth; } ClipPoint;
typedef struct { s32 at[3]; u32 colour; u16 uv, unk12; u32 xy, flags, unk1c; } ViewPoint;      /* as seen from the eye; xy and flags: what the quick projection made of it */
typedef struct { s16 left, top, right, bottom; } Box;
typedef struct { u16 palette, page; s16 u, v, w, h; } Picture;
typedef struct DrawArea {
    struct DrawArea *next, *before; u8 own_slots, unk9[3]; s16 x, y, w, h; u32 mode, window; s32 depth, slot_count; u32 *start, *slots, *end; Matrix view;
    s32 depth_bits, distance, centre_x, centre_y, nearest, farthest; u32 outside; s16 size[4]; s32 edge_scale, split_size; u16 split_from, split_to;
} DrawArea;
typedef void (*PartOther)(s32);
typedef struct { Hook start, step; PartOther part; Hook draw; u32 unk10[22]; Asked echo; } TrackHooks;            /* what a track's own code does; the rest is what it may call */
typedef struct Model { u32 magic; struct Model *self; s32 vertex_count, normal_count; u32 count; Vertex *vertices, *normals; s32 *parts[1]; } Model;
typedef struct Shapes { u32 magic; struct Shapes *self; s32 vertex_count, normal_count; u32 count; Vertex *vertices, *normals; struct { s16 *vertices, *normals; } shapes[1]; } Shapes;
void views_clear(void);
void view_reset(void);
void area_size_set(DrawArea *a, s32 x, s32 y, s32 w, s32 h);
void area_depth_set(DrawArea *a, s32 depth);
void area_split_set(DrawArea *a, s32 area, s32 depth, s32 far_depth);
u32 area_mode(void);
void area_place(DrawArea *a, const s16 *at, const s16 *box);
void area_use(DrawArea *a);
void area_lens_set(DrawArea *a, s32 distance, s32 nearest, s32 farthest);
Model *model_prepare(Model *m);
Shapes *shapes_prepare(Shapes *s);
void vertices_copy(Vertex *to, const Vertex *from, s32 n);
void vertices_bend(Vertex *v, const s16 *list, s32 part);
void model_unbend(Model *m, const Shapes *s);
void model_bend(Model *m, const Shapes *s, s32 shape, s32 part);
s32 model_draw_cut(const Model *m, s32 n, PartOther other);
s32 model_part_draw_cut(const Model *m, s32 part, PartOther other);
const s32 *polygons_cut(int kind, const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_cut_10(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_cut_12(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_cut_14(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_cut_16(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_cut_18(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_cut_20(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_cut_22(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_cut_24(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_cut_26(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_cut_27(const s32 *p, s32 n, const Vertex *v);
void quad_flat(const Point *a, const Point *b, const Point *c, const Point *d, u32 colour);
void quad_smooth(const Point *a, const Point *b, const Point *c, const Point *d, u32 ca, u32 cb, u32 cc, u32 cd);
u32 *slot_now(void);
void packet_put(s32 depth, u32 *packet);
void packet_put_here(u32 *packet);
void packet_put_last(u32 *packet);
void packet_put_first(u32 *packet);
void chain_put(u32 *slot, const u32 *first, u32 *last);
void display_set(const s16 *at);
void area_clear(u32 colour);
void area_clear_rgb(s32 r, s32 g, s32 b);
void picture_place(const u32 *file, Picture *to);
typedef struct Linked { struct Linked *next, *before; } Linked;
void list_append(Linked *list, Linked *item);
s32 model_draw(const Model *m, s32 n, PartOther other);
s32 model_part_draw(const Model *m, s32 part, PartOther other);
const s32 *polygons_10(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_12(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_14(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_16(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_18(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_20(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_22(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_24(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_26(const s32 *p, s32 n, const Vertex *v);
const s32 *polygons_27(const s32 *p, s32 n, const Vertex *v);

typedef struct { s16 max, min; s8 left[32], right[32]; } Extent;
/* Rows beyond the map run over into the neighbouring part, as in the original; the order of these parts matters */
typedef struct { Extent total, one; Point outline[4]; } ViewWork;
typedef struct { s32 x, y, z, turn_x, turn_y, turn_z; } View;
void view_update(const View *v);                                      /* works out which squares of the map can be seen */
s32 in_view(s32 x, s32 z);
void extent_merge(Extent *to, const Extent *e);
void extent_clip(Extent *e);
void view_add_3(Extent *to, s32 a, s32 b, s32 c);
void view_add_4(Extent *to, s32 a, s32 b, s32 c, s32 d);
void matrix_push(void);
void matrix_pop(void);
void matrix_clear(void);
void matrix_move(s32 x, s32 y, s32 z);
void matrix_turn_x(s32 a);
void matrix_turn_y(s32 a);
void matrix_turn_z(s32 a);
void matrix_apply(Corner *to, const Vertex *from);
void ot_link(u32 *slot, u32 *packet);
u32 *packet_alloc(s32 words);
void draw_picture(s32 x, s32 y, const Picture *pic, u32 colour);
void set_shade(u32 colour);
void extent_clear(Extent *e);
void extent_of(Extent *e, const Point *p, s32 count);
void edge_cross(s32 ya, s32 yb, s32 xa, s32 xb, s32 ca, s32 cb);

/* ---- what is on the track ---- */
typedef struct { s16 x, y, z; u16 kind; } Tree;
typedef struct { u16 height, width; u8 unk4[2]; u8 small_below, unk7; u32 large[3], small[3]; } TreeKind;     /* pictures: palette, place and page */
typedef struct { s32 count; Tree tree[1]; } TreeList;
typedef struct { u8 unk0[0x10]; const TreeKind *kinds; const TreeList *square[32 * 32]; } Trees;
typedef struct { s32 count; Vertex at[1]; } FlareList;
typedef struct { u8 unk0[8]; const FlareList *square[32][32]; } Flares;
typedef struct { u8 unk0[8]; const u32 *square[32][32]; } PartMap;    /* which parts of the model can be seen from a square */
void car_unbend(s32 type, s32 level);
void cars_unbend(void);
void car_bend(const Car *car, s32 level);
void car_draw(const Car *car, s32 far);
void cars_draw(void);
void trees_draw(const Trees *t, s32 square);
void flares_draw(const FlareList *list);
void ground_draw(void);
void ground_part_turn(s32 part);
s32 crossing_height(void);

/* ---- a race from start to end ---- */
typedef struct { u8 stage, text_time, sign_time, sign, number, unk5; u16 time, sign_step, unk10; const char *text; } RaceState;
typedef struct { s16 distance[2], height[2], angle[2], look_height[2]; } Sweep;                 /* two places for the camera, seen from the car */
typedef struct { s16 x; s8 y; u8 letter; } BigLetter;
void sweep_from_camera(s32 end);
void sweep_camera(s32 step, s32 steps);
void big_letter_draw(s32 letter);
void big_word_draw(s32 x, s32 y, s32 z, s32 word);
void count_draw(s32 number);
void signs_draw(s32 track);
void race_state_start(s32 track);
void race_state_step(s32 track);
s32 race_winner(void);
void track_things_start(void);
void track_things_step(void);
void track_things_draw(void);
s32 track_echo_at(s32 distance);
void echo_start(void);
void echo_step(void);
void music_play(s32 n);
void music_fade(s32 n, s32 how);
s32 is_music_playing(void);
void sounds_stop(void);
typedef struct { u32 palette, page; u16 uv_2, uv_3; } Look;                 /* page: the highest bit: half transparent; both words also hold a corner of the picture */
typedef struct { u8 kind, small; u16 width; Look look[2]; } BillboardImage;  /* look 1: up to the size "small" */
typedef union { Node node; u8 space[36]; } PoolPlace;
void billboards_clear(void);
void billboards_step(void);
void billboards_draw(const Billboard *b, s32 x, s32 z, s32 y);
void billboards_show(void);

/* ---- the sky ---- */
typedef struct { s32 flags; const Model *hills; s32 u, v, width, height, palette_x, palette_y, bottom; u32 colours[4]; s32 move_x, move_z, move_y; } Sky;
typedef struct { u32 unk0[2]; const Sky *sky; } GroundPlaces;
#define POINT_XY(p) ((u32)(p).y << 16 | ((p).x & 0xffff))
void sky_draw(const Position *c);

/* ---- the cameras when a race is shown again ---- */
typedef struct { s32 x, z; } Place2;
typedef struct Gate { Place2 left, right; Position place; s32 shot; struct Gate *next, *before; s32 distance; } Gate;
typedef struct { u8 kind, least; u16 zoom, most, steps; s32 move_x, move_z, move_y; u32 unk14[3]; Sweep path; } Shot;
typedef struct { u32 magic, self; s32 count; u32 unkc; Gate *gates; Shot *shots; } ReplayCameras;        /* self: the address it was made for */
typedef struct { Place2 at; ReplayCameras *file; Gate *gates, *now; const Shot *shot; s32 step, started; } Replay;
s32 lines_cross(const Place2 *a, const Place2 *b, const Place2 *c, const Place2 *d, Place2 *where);
void gates_measure(ReplayCameras *f, const TrackPath *path);
void replay_cameras_load(ReplayCameras *f, const TrackPath *path);
void replay_start(const Car *car);
s32 shot_zoom(const Position *a, const Position *b, s32 size, s32 least, s32 most);
u16 replay_camera(Position *out, const Car *car);
u8 replay_shot_kind(void);
void sweep_look(Position *out, const Sweep *s, const Car *car, s32 part);
void weapon_hits_things(Weapon *w);
void blast_hits_things(const Effect *blast);
void things_step(void);

/* ---- texts, and what is shown during a race ---- */
typedef struct { u8 page, advance; s8 dx, dy; u16 uv; u8 w, h; } Letter;
typedef struct { s16 palette_x, palette_y; u16 mode; s16 line; const Letter *letters; u32 pair; } Font;       /* pair: the original address of the function for pairs of letters */
typedef struct { const Font *font; u32 colour; s32 space, line_space, shadow, before; s8 buttons; s32 x, y, left; u32 page[2]; } TextState;
s32 pair_big(s32 c, s32 before);
s32 pair_small(s32 c, s32 before);
s32 pair_title(s32 c, s32 before);
void letter_draw(s32 code);
s32 letter_width(s32 c);
void text_page(void);
void text_begin(void);
void text_place(s32 x, s32 y);
void text_buttons(s32 set);
void text_at(s32 x, s32 y, const char *t);
void text_centred(s32 x, s32 y, const char *t);
void text_right(s32 x, s32 y, const char *t);
s32 text_width(const char *t);
s32 text_height(const char *t);
void text_quick(s32 x, s32 y, u32 colour, const char *t);
void number_1(s32 n);
void number_2_zero(s32 n);
void number_2(s32 n);
void number_3(s32 n);
void kept_clear(void);
void kept_start(void);
void kept_stop(void);
void kept_show(void);
void kept_put(void);
u32 *kept_alloc(s32 words);
void kept_link(u32 *packet);
void box_draw(s32 x, s32 y, s32 w, s32 h, u32 colour, s32 is_clear);
void line_draw(s32 x0, s32 y0, s32 x1, s32 y1, u32 colour);
void picture_draw(s32 x, s32 y, const Picture *p);
void slipstream_frame(const Car *car);
void slipstream_draw(const Car *car);
void dial_set(Model *m);
void dial_draw(const Car *car);
void laps_draw(const Car *car, s32 coloured);
void place_draw(const Car *car);
void points_draw(s32 coloured);
void standing_draw(const Car *car);
void tries_draw(s32 type, s32 tries);
void face_draw(s32 x, s32 y, s32 type);
void coins_draw(const Car *car);
void map_draw(s32 mine);
void total_draw(const Car *car, s32 laps, s32 with_record);
void lap_times_draw(const Car *car, s32 laps, s32 with_record);
void long_total_draw(const Car *car, s32 laps);
void long_lap_times_draw(const Car *car, s32 laps);
void single_laps_draw(const Car *car, s32 laps, s32 with_record);
void times_draw(const Car *car);
void message_clear(void);
void message_draw(void);
void blink_clear(void);
void blink_step(void);
u32 colour_wave(u32 a, u32 b);
void warning_draw(const char *t, u32 a, u32 b);
void warnings_draw(const Car *car);
void panel_start(void);
void panel_draw(s32 n);
void replay_draw(void);
s32 frames_shown(void);
s32 is_demo(void);

/* ---- lists, controllers ---- */
Node *pool_take(void);
void pool_release(Node *n);
typedef struct { u8 b[44]; } PadType;
typedef struct { u8 b[36]; } PadData;
const PadType *pad_type(s32 port, u8 **data);
s32 mode_below_3(void);
s32 mode_is_3(void);
s32 mode_from_4(void);
s32 is_replay(void);

/* ---- controllers, memory card, pictures on the screen: the platform's side ---- */
enum { PAD_START = 0x800, PAD_L2 = 1, PAD_R2 = 2, PAD_L1 = 4, PAD_R1 = 8, PAD_CANCEL = 0x90, PAD_OK = 0x60, PAD_UP = 0x1000, PAD_RIGHT = 0x2000, PAD_DOWN = 0x4000, PAD_LEFT = 0x8000 };
enum { PAD_CHANGING = 255 };                                         /* the kind of a pad just put in or taken out */
u32 pad_held(s32 port);
s32 pad_kind(s32 port);
s32 pad_maker(s32 port);
void pads_secret(void);
void pads_analog(void);
void pads_buttons(void);
void pads_custom_start(void);
enum { LINK_ON = 1, LINK_LOST = -3, LINK_FAILED = -4 };                                 /* a second console on a cable */
s32 link_state(void);
void link_step(void);
void link_restart(void);
void link_send(u32 v);
u32 link_receive(void);
s32 link_meet(const char *word);
enum { CARD_CHANGED = 1, CARD_NONE, CARD_ILLEGAL, CARD_UNFORMATTED, CARD_FULL, CARD_FAILED, CARD_DAMAGED = -3, CARD_DAMAGED_2 = -2, CARD_NO_VIDEO_ROOM = -4 };
typedef struct { s32 port, state; } CardWatch;
s32 card_ask(s32 port);
s32 card_answer(void);
s32 card_wait(void);
void card_watch(CardWatch *w, s32 port);
s32 card_is_there(CardWatch *w);
s32 card_state(s32 port);
s32 card_format(s32 port);
s32 card_files_delete(s32 port);
s32 save_is_missing(void);
s32 save_create(void);
s32 save_write(void);
s32 save_read(void);
void settings_reset(s32 all);
s32 is_screen_fine(void);
void screen_timing(s32 pictures, s32 how);
void screen_swap(void);
void screen_finish(void);
void screen_darken(s32 speed);
void wait_picture(void);
void drawing_wait(void);
void area_send(DrawArea *a);
void order_clear(u32 *slots, s32 n);
void car_by_player(Car *c);
void music_step(s32 pictures);
void loading_show(void);
void loading_hide(void);
s32 file_load(void *to, const char *name);
void picture_load(const u32 *file);
void packets_start(u32 *room);
void area_order_start(DrawArea *a);
void area_start(DrawArea *a, s32 slot_count, u32 *slots, const s16 *box);
void area_screen(DrawArea *a, s32 lens, s32 tall, s32 nearest, s32 farthest);
void view_plain_use(void);

/* ---- menus ---- */
enum { SOUND_MOVE = 3, SOUND_OK = 0x48, SOUND_CANCEL = 0x58, MUSIC_MENU = 19, MUSIC_RACE_MENU, MUSIC_TITLE = 25 };
typedef struct { u32 fresh, held; u8 left[4], kind, maker; } MenuPad;                 /* left: time until a direction held down counts again */
typedef struct { MenuPad first, second, mine; } MenuPads;
enum { MENU_ONE, MENU_BOTH, MENU_LINKED };                            /* who uses a menu */
typedef struct { u32 title, second, normal, off, wave_a, wave_b; } MenuColours;
typedef struct { s8 result, enabled; u8 style, align; s16 x, y; const char *text; } MenuItem;    /* align: 0 left, 1 right, 2 middle */
enum { MENU_CANCELLED = -1, MENU_CHOSEN, MENU_OPEN };
enum { BACK_COLOUR = 1, BACK_PICTURE = 3, BACK_DRAWN };
typedef struct {
    s32 chosen; u8 can_cancel, goes_round, keeps_waving, silent; s32 back; union { u32 colour; const Picture *image; Hook draw; } back_look;
    const MenuColours *colours; MenuItem *items; s16 count, state; s32 card_asked;
} Menu;
typedef s32 (*MenuStep)(void *state, u32 first, u32 second);           /* returns 1 to go on, 0 when done, -1 when cancelled */
typedef void (*MenuDraw)(void *state);
typedef struct { const char *title, *text; s32 time; u16 text_y, chosen; s16 when_card_gone; CardWatch card; u16 count; struct { const char *text; s16 x, width; } answers[3]; } Dialog;
typedef struct { s8 track, enabled; } TrackChoice;                    /* enabled: -1 not shown */
typedef struct { s32 chosen, scroll, want, count, with_pictures, is_open; u8 line[12]; const char *title; } TrackList;
enum { OPTION_RESET = 1, OPTION_PADS, OPTION_SAVE, OPTION_LOAD };
typedef struct { s8 result, enabled; const char *text; s16 least, most; s8 step, shown, unke, size; void *value; const char *const *names; } Option;   /* shown: what the value is multiplied by, or divided by when negative */
#ifdef GP_R
enum { OPTIONS = 16 };
#else
enum { OPTIONS = 31 };
#endif
typedef struct { s32 chosen, changing, scroll, want, count; const u8 *line; s32 card_asked, before, paper, colour_set, music; } OptionList;
typedef struct { s32 time; char name[4]; u8 vehicle, level, unka[2]; } Record;
typedef struct { Record total[5], lap; s32 splits[5][2]; } TrackRecords;
typedef struct { s8 track, kind; } RecordsPage;
typedef struct { s32 unk0, unk4, time; } TitleState;
void menu_pad_step(MenuPad *p, s32 port)
;
void wallpaper_draw(void)
;
void menu_things_draw(void)
;
void screen_shaded(u32 a, u32 b, u32 c, u32 d)
;
void rainbow_draw(void)
;
void menu_shade_draw(void)
;
void screen_tint(u32 colour)
;
void menu_paper_draw(void)
;
void menu_paper_load(void)
;
void menu_back_still(void)
;
void menu_back_draw(void)
;
void menu_colours_choose(void)
;
s32 menu_down(Menu *m)
;
s32 menu_up(Menu *m)
;
s16 menu_step(Menu *m, u32 first, u32 second)
;
void menu_draw(Menu *m)
;
void dialog_draw(Dialog *d)
;
s32 dialog_step(Dialog *d, u32 first, u32 second)
;
void vehicle_menu_draw(Menu *m)
;
void vehicles_enable(void)
;
s32 vehicle_menu_step_2(Menu *m, u32 first, u32 second)
;
void track_list_draw(TrackList *l)
;
void track_list_lines(TrackList *l)
;
s32 track_list_step(TrackList *l, u32 first, u32 second)
;
void options_enable_card(s32 on)
;
s32 option_get(s32 n)
;
void option_set(s32 n, s32 v)
;
void options_draw(OptionList *l)
;
void options_lines(OptionList *l)
;
s32 options_step(OptionList *l, u32 first, u32 second)
;
void record_draw(const Record *r, s32 place, s32 y, s32 kind)
;
void records_draw(RecordsPage *p)
;
s32 records_step(RecordsPage *p, u32 first, u32 second)
;
void title_draw(void *unused)
;
s32 title_step(TitleState *t, u32 first, u32 second)
;
void menu_pads_start(MenuPads *p, s32 who)
;
void menu_pads_step(MenuPads *p, s32 who)
;
void menu_part_set(MenuDraw draw, s32 x, s32 y, s32 w, s32 h)
;
void menu_lens_set(s32 v)
;
void menu_farthest_set(s32 v)
;
void menu_ok_set(u32 buttons)
;
s32 menu_loop(s32 who, void *state, MenuStep step, MenuDraw draw)
;
s32 menu_run(s32 who, Menu *m, MenuStep step, MenuDraw draw)
;
void screen_fill(u32 colour)
;
s32 dialog_run(const char *title, const char *text, const char *const *answers, s32 count, s32 first, s32 when_card_gone, s32 time)
;
void dialog_show(const char *title, const char *text, s32 time)
;
void dialog_1(const char *title, const char *text, const char *a, s32 time)
;
void dialog_1_card(const char *title, const char *text, const char *a, s32 time)
;
s32 dialog_2(const char *title, const char *text, const char *a, const char *b, s32 first, s32 time)
;
s32 dialog_2_card(const char *title, const char *text, const char *a, const char *b, s32 first, s32 when_card_gone, s32 time)
;
s32 dialog_3(const char *title, const char *text, const char *a, const char *b, const char *c, s32 first, s32 time)
;
s32 dialog_3_card(const char *title, const char *text, const char *a, const char *b, const char *c, s32 first, s32 when_card_gone, s32 time)
;
void card_problem(s32 what, s32 port)
;
s32 card_ask_format(void)
;
void card_tell_format(void)
;
s32 vehicle_choose(const char *title)
;
s32 vehicle_choose_linked(const char *title)
;
s8 track_list_run(s32 who, const char *title, s32 with_pictures)
;
s8 track_choose_linked(s32 leads, const char *title, s32 with_pictures)
;
s8 track_choose(const char *title)
;
s8 track_choose_plain(const char *title)
;
s8 track_choose_both(s32 leads, const char *title)
;
s8 track_choose_both_plain(s32 leads, const char *title)
;
void records_run(s32 track, s32 kind)
;
void menu_files_load(void)
;
void title_load(void)
;
s32 title_run(void)
;
s32 card_save(s32 by_itself, s32 something_new)
;
void card_load(void)
;
void options_run(void)
;
s32 main_menu_step(Menu *m, u32 first, u32 second)
;
s32 main_menu_run(void)
;

/* ---- the races ---- */
enum { RACE_CUP, RACE_SINGLE, RACE_TIME, RACE_FREE, RACE_BATTLE };                       /* kinds of race */
enum { RUN_RACE, RUN_LINKED, RUN_REPLAY, RUN_REPLAY_LINKED };
enum { RAN_TO_THE_END, RAN_AGAIN, RAN_AWAY };                         /* how a race ended: Retry or Quit in the pause menu */
enum { LEVEL_EASY, LEVEL_NORMAL, LEVEL_HARD, LEVEL_PROFESSIONAL, LEVEL_EXPERT, KIND_TIME = -1, KIND_FREE = -2 };       /* for records and videos */
typedef struct { u8 near[5], far[5], most[5], how_many, gap[5], power[5], cornering[5], item_wait[5], linked[2][3], rival_near, item_far; } LevelSettings;
typedef struct { u8 items, boost, by_points, laps, points; } BattleSettings;
typedef struct { u32 magic, sum; s32 pieces; s8 track, vehicle, kind, flags; s32 time, frames, size; char name[16]; s32 splits[5][2]; } Video;       /* followed by the recording. flags: 2 secret vehicles, 4 missile view; time: -1 none */
typedef struct { s32 step, first; } Connecting;
s32 car_put(Car *car, s32 across, s32 distance, s32 y);
void item_sets_reset(void);
void cars_tune(void);
void car_start(Car *car, s32 across, s32 distance, s32 engine_type, s32 type, s32 chased, s32 may_split, s32 missile_view);
void goodies_message_draw(void *unused);
s32 goodies_message_step(s32 *time, u32 first, u32 second);
void goodies_open(void);
s32 points_place(s32 vehicle, const u8 *points);
void championship_run(void);
s32 race_menu_step(Menu *m, u32 first, u32 second);
s32 single_menu_run(s32 track, s32 vehicle);
void race_line_up(s32 vehicle);
void single_replay(s32 vehicle, s32 track);
void single_race_menu(s32 track, s32 vehicle);
void single_race_run(void);
s32 time_menu_step(Menu *m, u32 first, u32 second);
s32 time_menu_run(s32 track, s32 vehicle);
void time_line_up(s32 vehicle, s32 ghost);
void time_replay(s32 vehicle, s32 track);
void time_attack_menu(s32 track, s32 vehicle);
void time_attack_run(void);
s32 free_menu_step(Menu *m, u32 first, u32 second);
s32 free_menu_run(s32 track, s32 vehicle);
void free_line_up(s32 vehicle);
void free_replay(s32 vehicle, s32 track);
void free_run_menu(s32 track, s32 vehicle);
void free_run_run(void);
void battle_option_get(Menu *m);
void battle_option_set(Menu *m);
void battle_option_less(Menu *m);
void battle_option_more(Menu *m);
void battle_options_draw(Menu *m);
s32 battle_options_step(Menu *m, u32 first, u32 second);
void battle_options_run(void);
s32 words_equal(const u8 *a, const u8 *b);
s32 connect_step(Connecting *c, u32 first, u32 second);
void connect_draw(Connecting *c);
s32 battle_connect(void);
s32 battle_menu_run(s32 track, s32 mine, s32 theirs);
void battle_line_up(s32 leads, s32 mine, s32 theirs, const BattleSettings *b, s32 their_view);
void battle_replay(s32 leads, s32 track, s32 mine, s32 theirs, const BattleSettings *b, s32 their_view);
void battle_menu(s32 leads, s32 track, s32 mine, s32 their_view);
s32 battle_run(void);
/* not converted yet */
void *track_load(const char *file, s32 track, s32 kind);                /* returns the first free place after it */
void vehicle_load(s32 vehicle);
#ifdef GP_R
void screens_clear(void);
void car_images_load(void);
void brake_light_set(s32 colours, s32 on);
void brake_lights_off(void);
void whole_car_draw(s32 type, s32 colours);
void letters_8(s32 x, s32 y, u32 colour, const char *t);
void letters_12(s32 x, s32 y, u32 colour, const char *t);
void triangle_draw(u32 a, u32 b, u32 c, u32 colour, s32 is_clear);
#endif
void cup_files_load(void);
s32 race_loop(s32 kind, s32 how, s32 track);
void race_results(s32 track, s32 vehicle, s32 kind, s32 *something_new, s32 again);
s32 race_place(s32 car);
void race_points(u8 *points);
void place_show(s32 vehicle, s32 place);
void standings_show(s32 vehicle, s32 place, const u8 *now, const u8 *before);
void cup_track_show(s32 track);
void cup_won(const u8 *points, s32 vehicle);
void cup_lost(const u8 *points, s32 place, s32 vehicle);
void cup_over(s32 vehicle);
void credits_run(void);
void video_note(s32 who, s32 track, s32 vehicle, s32 kind, s32 time);
void ghost_keep(void);
void video_use(Video *v, s32 who);
void video_save_run(void);
s32 video_load_run(Video *v, s32 track, s32 from_disc);
void car_tune(s32 type);
s32 link_say(const char *word);
s32 link_hear(u8 *word);
u32 link_swap(u32 v);
s32 link_draw_lots(void);
void program_start(const char *file);

/* ---- memory cards ---- */
typedef struct { char name[20]; s32 attribute, size, next, head; char system[4]; } CardEntry;
typedef struct { char name[21], title[65]; u8 blocks; Picture image; } CardFile;
typedef struct { CardFile file[15]; s32 chosen, count, used, free, scroll, want; CardWatch card; } CardFiles;
#define CONSOLE_LETTER_NONE ((const u8 *)(size_t)-1)
s32 file_open(const char *name, u32 how);
s32 file_seek(s32 file, s32 at, s32 from);
s32 file_read(s32 file, void *to, s32 size);
s32 file_write(s32 file, const void *data, s32 size);
s32 file_close(s32 file);
s32 file_erase(const char *name);
CardEntry *file_first(const char *name, CardEntry *e);
CardEntry *file_next(CardEntry *e);
s32 device_format(const char *device);
const u8 *console_letter(u32 shift_jis);
void image_send(s16 x, s16 y, s16 w, s16 h, const void *data);
u8 screen_both_draw(void);
void packets_send(const u32 *packet);

/* ---- videos ---- */
typedef struct { u32 magic; s32 free, used, blocks, pieces; u8 owner[1000]; u32 sum; } VideoFolder;
typedef struct { s32 pieces; s8 track, vehicle, kind, flags; s32 time, frames, size; char name[16]; } VideoEntry;       /* pieces: 0 none, -1 damaged */
typedef struct { s32 blocks, free, used, count; VideoEntry entry[100]; } VideoList;
#define VIDEO_PIECES(v) (((v)->size + 214) >> 7)
typedef struct { s16 chosen, most; CardWatch card; } BlocksQuestion;
enum { CHOOSE_SHOW, CHOOSE_PLACE, CHOOSE_LOAD, CHOOSE_COPY, CHOOSE_DELETE, CHOOSE_NAME };
typedef struct { s32 what_for, chosen; VideoList *list; const char *title; u8 line[100]; s32 count, scroll, want; CardWatch card; } VideoPicker;
typedef struct { s32 at, key; char name[16]; CardWatch card; } NameEditor;
Video *video_get(s32 who);
typedef s32 (*VideoTest)(const VideoEntry *e);
typedef void (*Progress)(s32 left, s32 all);
s32 text_length(const char *text);
u32 check_sum(const u8 *p, s32 size);
s32 save_file_read(void *to, s32 from, s32 size);
s32 save_file_write(const void *data, s32 to, s32 size);
s32 folder_room_read(void *to, s32 from, s32 size);
s32 folder_read(VideoFolder *f);
s32 folder_count(const VideoFolder *f);
s32 folder_write(VideoFolder *f);
s32 piece_read(void *to, s32 n);
s32 piece_write(const void *data, s32 n);
void folder_forget(VideoFolder *f, s32 video);
s32 folder_file_create(s32 blocks);
void folder_start(VideoFolder *f, s32 blocks);
s32 folder_is_missing(void);
s32 folder_create(s32 blocks);
s32 folder_delete(void);
s32 folder_resize(u8 *room, s32 blocks, Progress progress);
s32 video_list_read(VideoList *l);
s32 video_read(Video *v, s32 n);
s32 video_write(Video *v, s32 n);
s32 video_erase(s32 n);
void blocks_draw(BlocksQuestion *q);
s32 blocks_step(BlocksQuestion *q, u32 first, u32 second);
s32 blocks_ask(s32 first, s32 in_use, s32 *blocks);
s32 any_place(const VideoEntry *e);
s32 any_video(const VideoEntry *e);
s32 ghost_video(const VideoEntry *e);
s32 race_video(const VideoEntry *e);
s32 folder_make(s32 ask);
s32 videos_delete(void);
void folder_progress(s32 left, s32 all);
s32 folder_enlarge(void);
void video_tell_saving(void);
void video_tell_loading(void);
void video_tell_no_folder(void);
s32 video_show(s32 n);
void theater_enable(s32 result, s32 on);
void theater_disable_all(void);
void theater_look(void);
s32 theater_step(Menu *m, u32 first, u32 second);
void theater_run(void);
void video_list_draw(VideoPicker *p);
void video_list_lines(VideoPicker *p);
s32 video_list_step(VideoPicker *p, u32 first, u32 second);
s32 video_choose(s32 what_for, VideoList *l, VideoTest fits);
void key_frame_draw(s32 x, s32 y);
void name_draw(NameEditor *e);
s32 name_step(NameEditor *e, u32 first, u32 second);
s32 name_edit(char *name);
char *card_device(char *to, s32 port);
char *card_file_name(char *to, s32 port, const char *name);
s32 card_head_make(u8 *to, s32 icon, s32 blocks, const char *title, const u8 *colours, const u8 *pictures);
s32 card_file_create(void *room, s32 port, const char *name, s32 icon, s32 blocks, const char *title, const u8 *colours, const u8 *pictures);
s32 card_file_missing(s32 port, const char *name);
s32 card_file_delete(s32 port, const char *name);
s32 card_file_read(s32 port, const char *name, void *to, s32 from, s32 size);
s32 card_file_write(s32 port, const char *name, const void *data, s32 to, s32 size);
s32 card_file_title(s32 port, const char *name, const char *title);
s32 card_blocks_free(s32 port);
s32 other_file_head(s32 port, const char *name, void *to);
s32 other_file_delete(s32 port, const char *name);
u32 letter_shifted(u32 jis);
void card_title_draw(CardFile *f, s32 n);
s32 is_own_file(const char *name);
s32 card_files_read(s32 port, CardFiles *l);
void card_files_draw(CardFiles *l);
void card_files_lines(CardFiles *l);
s32 card_files_step(CardFiles *l, u32 first, u32 second);

/* ---- the race, recordings ---- */
typedef struct { Video *video; u8 *end, *at; u8 used, byte, bits; s32 times; u32 what; s32 left; } Recording;      /* see record.c */
s32 pad_axis_kind(s32 port, s32 n);
s32 pad_axis(s32 port, s32 n);
s32 stick_steer(s32 v);
void car_sounds_clear(void);
void car_sounds_step(const Position *from, s32 x, s32 y, s32 car);
void engine_sound(const Car *car);
void engine_stop(void);
void sound_balance_set(s32 v);
void screen_copy(void);
void music_pause(void);
void music_go_on(void);
void bit_write(s32 who, s32 bit);
void bits_finish(s32 who);
void number_write(s32 who, u32 n);
void press_write(s32 who, u32 what);
void recording_finish(s32 who);
s32 bit_read(s32 who);
s32 number_read(s32 who);
s32 press_read(s32 who);
void record_step(s32 player);
void playback_step(s32 player, s32 who);
void recording_start(s32 who);
void playback_start(s32 who);
Video *recordings_place(u8 *room, u32 size, u32 race);
s32 pad_pressure(s32 port, u32 held, s32 button);
void player_read(s32 player, s32 port);
void players_start(s32 again);
void players_begin(s32 how);
void players_end(void);
void players_step(void);
void players_pause(void);
void players_go_on(void);
void player_look_set(s32 player, s32 look);
void nobody_clear(void);
void nobody_gas(s32 gas);
void view_shape_set(s32 lens, s32 lens_high, s32 near_side, s32 far_side);
s32 shot_kind(void);
void shade_draw(u32 colour, s32 left, s32 top, s32 right, s32 bottom);
s32 pause_run(s32 kind);

/* ---- controller settings, goodies, demo ---- */
typedef struct { s32 done, chosen, missing; u16 button[7]; } PadButtons;       /* see pads.c */
typedef struct { s32 done, curve, missing, turn; } PadFeel;
typedef struct { u8 done; s8 chosen; u8 asking; s32 middle, before, turn, missing; } PadMiddle;
typedef struct { s32 done, chosen, missing, roll, roll_speed, turn, turn_speed; } PadMenu;
typedef struct { s32 at, key; u8 letters[64]; } PadCode;
void run_unpack(u8 *to, const u8 *from);
u32 crc16(const u8 *p, s32 size);
void pad_digital_draw(PadButtons *b);
void pad_analog_draw(PadButtons *b);
s32 pad_digital_step(PadButtons *b, u32 first, u32 second);
s32 pad_analog_step(PadButtons *b, u32 first, u32 second);
s32 pad_analog_buttons(void);
void colour_bar_draw(s32 x, s32 y, s32 w, s32 h, u32 a, u32 b, u32 c);
s32 pad_feel_step(PadFeel *f, u32 first, u32 second);
void pad_feel_draw(PadFeel *f);
s32 pad_feel_run(void);
s32 pad_middle_step(PadMiddle *m, u32 first, u32 second);
void pad_middle_draw(PadMiddle *m);
s32 pad_middle_run(void);
s32 pad_menu_step(PadMenu *m, u32 first, u32 second);
void pad_menu_draw(PadMenu *m);
s32 pad_code_check(const u8 *code, s32 size);
void pad_code_draw(PadCode *c);
s32 pad_code_step(PadCode *c, u32 first, u32 second);
void pad_type_set(const PadType *t);
void goodies_draw(Menu *m);
s32 goodies_step(Menu *m, u32 first, u32 second);
void tracks_open_all(void);
void goodies_run(void);
s32 demo_show(s32 n);
s32 demo_run(void);

/* ---- stars, fireworks, the entry of a name ---- */
typedef struct Spark { struct Spark *next; } Spark;
typedef s32 (*SparkStep)(Spark *);                                    /* returns 0 when it has burnt out */
typedef void (*SparkDraw)(const Spark *);
typedef struct { Spark *used, *free; u32 left; SparkDraw draw; SparkStep step; const s8 *directions; } SparkPool;
typedef struct Star { struct Star *next; s32 time; u32 colour; s16 x, y, z, dx, dy, dz; u8 size; } Star;
typedef struct Firework { struct Firework *next; u32 colour; struct Firework *followers; s16 x, y, z, dx, dy, dz, time; u8 size; s8 stage; } Firework;      /* x, y, z: four to a unit */
typedef struct { u32 colour; u8 least, most; } FireworkStage;         /* how long it stays so */
void pool_start(SparkPool *p, void *room, u32 room_size, u32 size, SparkStep step, SparkDraw draw);
Spark *spark_take(SparkPool *p);
void pool_draw(SparkPool *p);
void pool_step(SparkPool *p);
s32 star_random(s32 a, s32 b);
s32 firework_random(s32 a, s32 b);
void night_star_draw(const Star *s);
s32 night_star_step(Star *s);
void night_star_begin(Star *s);
void stars_start(s32 with_letters);
void stars_step(void);
void stars_draw(void);
void corners_shade_draw(u32 kind, u32 a, u32 b, u32 c);
void firework_direction(s8 *to, s32 size);
void firework_directions(s8 *to, s32 count);
s32 firework_step(Firework *f);
void firework_draw(const Firework *f);
void fireworks_step(SparkPool *p);
void fireworks_draw(SparkPool *p);
void fireworks_start(SparkPool *p, s8 *room, s32 room_size);
typedef struct { s32 kind, at, want, turn, moves, count; char name[4]; s32 done, distance, speed, wave; } NameEntry;
void *name_letters_load(void);
void name_letters_drop(void);
void name_letter_draw(s32 letter, s32 quick);
void name_wheel_draw(s32 turn, s32 distance, s32 moving);
void name_letters_draw(const char *name, s32 count, s32 tilt);
void name_entry_clear(NameEntry *e);
void name_add(NameEntry *e, s32 letter);
void name_erase(NameEntry *e);
void name_go_to_end(NameEntry *e);
s32 name_turn_right(NameEntry *e, s32 speed);
s32 name_turn_left(NameEntry *e, s32 speed);
void name_entry_draw(NameEntry *e);
s32 name_entry_step(NameEntry *e, u32 first, u32 second);
void name_enter(char *to, s32 what);

/* ---- after a race ---- */
typedef struct { s8 track, vehicle, kind, place; s32 turn; } TimesPage;
typedef struct { s32 wait, angle, speed, pull, most; } Swing;
typedef struct {
    Model *model; s16 turn, height, speed, word_far, word_low; s8 vehicle, word, parts, had_music, with_fireworks, what, shown; s16 wait, cheer;
    const u8 *now, *before; const char *title;
} ResultStage;
typedef struct {
    Model *platform, *around; s32 time, left, had_music, goes_round; const Corner *path; s32 path_size, path_sizes[3]; const Corner *paths[3]; u8 order[8]; Position eye;
} Podium;
void points_sort(u8 *order, const u8 *points, s32 mine);
void times_draw_page(TimesPage *p);
s32 times_step(TimesPage *p, u32 first, u32 second);
void times_show(s32 track, s32 vehicle, s32 kind, s32 place);
void stage_load(s32 which);
void stage_drop(void);
void swing_start(s32 n, s32 angle, s32 wait);
void swings_step(void);
s32 stage_step(void *unused, u32 first, u32 second);
void stage_part_turn(s32 part);
void stage_draw(void *unused);
void stage_winner(s32 vehicle, s32 place);
void stage_loser(s32 vehicle, s32 place);
void podium_load(Podium *p);
void podium_camera(Podium *p);
s32 podium_step(Podium *p, u32 first, u32 second);
void podium_draw(Podium *p);
void podium_start(Podium *p, const u8 *points, s32 vehicle, s32 path, s32 time, s32 had_music);

/* ---- movies ---- */
typedef struct {
    const char *error; s32 w, h, strip_size; void *before; s32 fine, code; u32 *codes[2]; volatile s32 ready; s32 strip; u8 *strips[2]; s16 place[4]; s32 right;
} Movie;
void movie_strip(void);
void movie_strip_fine(void);
void movie_set(Movie *m, s32 w, s32 h, s32 fine);
s32 movie_rooms(Movie *m, u8 *room, s32 size);
void movie_start(Movie *m, void *ring, u32 ring_size, const u8 *time);
void movie_stop(void);
s32 movie_next(const s16 *at, s32 show);
void movie_wait(void);
void movie_sound_on(void);
void movie_sound_off(void);
void still_show(const u32 *data);
/* the disc, the picture chip and the screen, from the platform */
void picture_chip_reset(s32 how);
s32 codes_unpack(const u32 *data, u32 *codes);
void codes_send(const u32 *codes, s32 fine);
void strip_ask(void *to, u32 words);
s32 strip_wait(s32 how);
void *strip_call(void *f);
void stream_ring_set(void *room, u32 sectors);
void stream_ring_free(void);
void stream_set(u32 fine, u32 from, u32 to, s32 ready, s32 over);
s32 stream_next(u32 **data, u32 **head);
u32 stream_free(u32 *data);
void stream_clear(void);
s32 disc_command(s32 what, const u8 *value, u8 *answer);
s32 disc_do(s32 what, const u8 *value, u8 *answer);
s32 disc_read(s32 how);
void disc_go_on(void);
s32 disc_where(const char *name);                                          /* returns the sector where it begins */
void disc_seek(s32 sector);
u8 *disc_time(s32 sector, u8 *time);
void disc_sound_set(s32 source, s32 what, s32 on);
void disc_sound_volume(s32 source, s32 left, s32 right);
void image_put(const s16 *place, const void *data);
s32 file_load_plain(void *to, const char *name);                          /* returns its size */
void screen_timing_now(s32 pictures, s32 how);
const s16 *screen_hidden(void);                                           /* place of the half that is not shown */

/* ---- the opening ---- */
typedef struct { u8 what, order, shot, nearest, farthest, pictures; u16 lens; s32 distance; } OpeningScene;
typedef struct { s16 length, time, away[2], height[2], turn[2], aim[2]; Position eye; u8 still, how; } OpeningShot;
void opening_find(void);
s32 opening_run(void);
void opening_cars_place(s32 order, s32 distance, s32 how);
s32 opening_shot_move(void);
void opening_shot_begin(s32 which, s32 length, s32 how);
void opening_shot_step(void);
s32 opening_scene(s32 n);
s32 opening_scene_play(s32 pictures, s32 nearest, s32 farthest, s32 lens);
void opening_gas_start(void);
void opening_gas_step(void);

/* ---- the end of a championship ---- */
void cup_movies_find(void);
void ending_find(void);
void credits_fade_make(u8 *light, s32 n);
void credits_cover(s32 x, s32 y, s32 w, s32 h);
s32 credits_rights(DrawArea *a);
s32 credits_staff(DrawArea *a);

/* ---- the disc ---- */
typedef struct {
    s32 state, wait, doing; s16 channel, volume; u8 from[4], to[4], next, is_guest, guest_channel, guest_volume, guest_from[4], guest_to[4], back[4];
} MusicState;
typedef struct { u8 time[4]; u32 size; char name[16]; } DiscFile;
s32 disc_sector(const u8 *time);
s32 disc_time_compare(const u8 *a, const u8 *b);
void music_soften(void);
void disc_seek_wait(void);
void music_end(void);
void music_stop(void);
void music_begin(s32 sector, s32 channel, s32 length, s32 volume, s32 again);
void music_insert(s32 sector, s32 channel, s32 length, s32 volume, s32 go_back);
s32 disc_load(void *to, s32 sector, s32 sectors);
s32 name_compare(const char *a, const char *b, s32 n);
s32 file_find(const char *name, s32 *sector, s32 *size);
void file_list_load(const char *name);
s32 unpack_from_disc(void *to, const u8 *time, s32 sectors);
s32 frame_wait(s32 how);                                                  /* 0: the next picture, more: so many since the last call, -1: only tells how many there were */
s32 debug_print(const char *text);
s32 disc_ask(s32 what, const u8 *value);
s32 disc_answer(s32 how, u8 *answer);
s32 disc_sectors_read(s32 n, void *to, s32 mode);
s32 disc_sectors_left(s32 how, u8 *answer);
DiscFile *disc_search(DiscFile *file, const char *path);

/* ---- the screen ---- */
typedef struct { s16 place[4], window[4]; u8 two_fields, fine, pal, unk13; } Display;
typedef struct { u8 half, pictures, first, fine, swap_first; } ScreenState;
typedef struct { s32 w, h, two_fields; } ScreenKind;
typedef struct { s32 x, y[2], w, h; } ScreenPlaces;
void picture_copy(s32 x, s32 y, s32 w, s32 h, s32 to_x, s32 to_y);
void display_show(const s16 *display);
void display_fill(const s16 *display, s32 r, s32 g, s32 b);
void display_dark(s32 dark);
u32 ticks_now(void);
void wait_pictures(s32 pictures);
s32 display_make(Display *d, s32 kind, s32 x, s32 y);
void screens_make(s32 kind);
void screens_make_normal(void);
void screen_start(void);
s32 chip_wait(s32 how);
void chip_draw(const u32 *list);
const s16 *display_use(const s16 *display);
void display_mask(s32 shown);
s32 ticks_low(u32 clock);
void *picture_call(void *f);                                              /* f is called at every picture of the screen; returns the one before */

/* ---- loading ---- */
typedef struct { u16 step; u8 shown, unk3; void *before; u32 packet[6]; } LoadingState;
void *squares_prepare(u32 *p);
void *flares_prepare(u32 *p);
void *trees_prepare(u32 *p);
void *places_prepare(u32 *p);
void images_load(const u32 *file);
void car_models_prepare(u8 *at);
void big_letters_set(Model *m);
void common_load(void);
void levels_from_track(void);
void track_engine_load(const char *name);
void loading_set(s32 x, s32 y);
void loading_step(void);

/* ---- sound ---- */
typedef struct { s32 length; u8 again, is_music, volume, unk7; } MusicPiece;
/* ---- the sound player ---- */
typedef struct HeapPiece { struct HeapPiece *next, *before; s32 size, taken; } HeapPiece;
typedef struct { HeapPiece *first, *free; s32 size; } Heap;
typedef struct { u16 attack, decay, sustain, release, level; } Envelope;
/* what the sound chip is told of a voice; `changed` says which of it is new */
typedef struct {
    u32 which, changed; s16 left, right, left_how, right_how, left_now, right_now; u16 pitch, note, sample_note; s16 envelope_now;
    u32 at, again_at; s32 attack_how, sustain_how, release_how; Envelope envelope; u16 envelope_1, envelope_2;
} VoiceSettings;
typedef struct { s32 number; u16 at, unk6; s32 note, pitch; } SoundSample;
typedef struct Voice Voice;
typedef s32 (*VoiceStep)(Voice *v);
typedef void (*VoiceTold)(Voice *v, s32 what);
struct Voice {
    s16 number, importance; Voice *parent, *child; s32 time, who; VoiceStep step; VoiceTold told; s32 unk1c;
    const SoundSample *sample; u32 channel; s32 echo, note; s16 left, right; VoiceSettings set;
    s16 want_left, want_right, now_left, now_right; s32 unk7c, unk80;
    s32 wait; const u32 *script, *script_at; s32 script_bend, script_note;
};
typedef struct { SoundSample sample[256]; s16 samples; Voice *voice[24]; u32 *scripts; s32 script_count, more; } SoundPlayer;
typedef struct { u8 tones, volume, priority, mode, pan, unk5; s16 kind; s32 unk8[2]; } BankProgram;
typedef struct { u8 priority, mode, volume, pan, middle, fine, lowest, highest, unk8[8]; u16 envelope_1, envelope_2; s16 program, sample, unk18[4]; } BankTone;
void heap_free_add(Heap *h, HeapPiece *p);
void heap_free_remove(Heap *h, HeapPiece *p);
s32 heap_fits(const HeapPiece *p, u32 size);
void heap_start(Heap *h, u8 *room, s32 size);
void heap_join(Heap *h, HeapPiece *p);
void heap_cut(Heap *h, HeapPiece *p, s32 size);
void *heap_take(Heap *h, s32 size);
void heap_give(Heap *h, void *what);
void sound_memory_start(void *room, s32 size);
void *sound_take(s32 size);
void sound_give(void *what);
void keys_send(void);
void keys_look(void);
void echo_voices_none(void);
void echo_voices_same(void);
void echo_voices_send(void);
u32 echo_voice(s32 on, u32 voice);
s32 key_state(u32 voice);
void key_off(u32 voice);
void key_on(u32 voice);
void voice_begin(VoiceSettings *s);
u32 voice_free(void);
void voices_kinds_set(void);
void envelope_set(Envelope *e, s32 attack, s32 decay, s32 sustain, s32 release, s32 level);
Voice *voice_new(Voice *v);
void voice_clear(Voice *v);
s32 voice_off(Voice *v);
s32 voice_let_go(Voice *v);
s32 voice_stop(Voice *v);
s32 voice_begin_sample(Voice *v, const Envelope *e);
s32 voice_note(Voice *v, s32 up);
s32 voice_pitch(Voice *v, s32 pitch);
s32 voice_sides(Voice *v, s32 left, s32 right);
s32 voice_volumes(Voice *v, const s16 *both);
s32 voice_volume(Voice *v, s32 volume);
void voice_sample(Voice *v, const SoundSample *s);
void voice_echo(Voice *v, s32 on);
void voice_send(Voice *v);
void voice_level_changed(Voice *v);
s32 voice_over(const Voice *v);
u32 voice_channel(const Voice *v);
s32 voice_glide_to(Voice *v, const s16 *both);
s32 voice_glide_start(Voice *v, s32 volume);
s32 voice_glide(Voice *v);
s32 voice_end(Voice *v);
s32 voice_cut(Voice *v);
void voice_give(Voice *v, s32 number, VoiceStep step, s32 who, s32 importance);
void voice_give_child(Voice *v, s32 number, VoiceStep step, s32 who, s32 importance, Voice *parent);
void voice_told_by(Voice *v, VoiceTold told);
void voice_child(Voice *v, Voice *child);
s32 voice_number(const Voice *v);
s32 player_place(SoundPlayer *p, s32 importance);
void player_scripts(SoundPlayer *p, u32 *scripts);
void player_is(void *unused, SoundPlayer *p);
SoundPlayer *player_new(SoundPlayer *p);
void player_delete(SoundPlayer *p, s32 how);
s32 player_stop_who(SoundPlayer *p, s32 who);
s32 player_stop_all(SoundPlayer *p);
s32 player_begin(SoundPlayer *p, VoiceStep step, s32 who, s32 importance);
s32 player_begin_child(SoundPlayer *p, s32 parent, VoiceStep step, s32 who, s32 importance);
s32 player_begin_sample(SoundPlayer *p, const SoundSample *sample, VoiceStep step, const s16 *volumes, s32 who, s32 importance);
s32 player_tell(SoundPlayer *p, s32 who, s32 mask, s32 what);
void player_step(SoundPlayer *p);
void player_level_changed(SoundPlayer *p);
void samples_none(SoundPlayer *p);
s32 sample_add(SoundPlayer *p, const SoundSample *s);
SoundSample *sample_of(SoundPlayer *p, s32 n);
s32 note_speed(s32 note, s32 unused);
void samples_of_bank(SoundPlayer *p, s32 most, s32 bank);
typedef struct { s32 what, unk4, who, how, volume, count; const Car *car; s32 revs, unk20, skid, throttle, unk2c[5], left, right; } SoundOrder;
typedef struct { void *room; s32 size, unk8, unkc; void *samples; } SoundSetup;
typedef struct { s32 what, stop, volume, who, how; } SoundQueued;
typedef struct { SoundQueued order[16]; s32 count; } SoundQueue;
typedef struct { s32 number; u32 what; } SoundName;
typedef struct { const char *file; s32 first, size; } SoundSet;
typedef struct { SoundSetup setup; s32 unk14; SoundSet set[3]; s32 samples_before[3]; } SoundSets;
typedef struct { char name[4]; s32 size; } SoundChunk;
typedef struct { s32 at, size; } SoundPart;
typedef struct { u32 changed; s32 kind; s16 left, right; s32 delay, feedback; } EchoSettings;
typedef struct { s32 pitch, volume, side, echo; } Listener;              /* how the camera hears the player's vehicle: 4096 and 256 are normal */
typedef struct { s32 sample, revs; } LoopSound;                          /* revs: those at which the sample was made */
typedef struct { LoopSound low[3], main[3], noise[3]; s32 pitch, burst, unk50, unk54, skid_high, skid, road_left, road_right, wind_left, wind_right, burst_volume, unk74, unk78, gear, dash, unk84[3]; } EngineSounds;
typedef struct { s32 low[3], main[3], noise, pitch, burst_volume; } EngineTones;
typedef struct {
    const Car *car; s32 revs, unk8, skid, throttle, throttle_slow, throttle_before, revs_slow, gear, behind; const u32 *kind; s32 middle_from, high_from;
    s32 fade[2], main_sample[2], noise_sample[2], low_sample[2], turn, opened, shut, gear_wait;
} Engine;
typedef struct { s32 car; const SoundSample *sample; s16 left, right; s32 volume, scale, tone, doppler, echo, unk20, unk24, own, horn; } OtherEngine;
typedef struct { s32 sample, scale, volume; } OtherEngineType;
typedef struct { s32 slow, unk4[16]; s16 history[16]; } CarPower;
typedef struct { u32 what; s16 left, right, left_how, right_how, left_now, right_now, cd_left, cd_right; s32 cd_reverb, cd_mix; s16 plug_left, plug_right; s32 plug_reverb, plug_mix; } SoundLevels;
void vehicle_sounds_load(s32 vehicle, void *room);
void music_find(void);
void music_piece(s32 n, s32 *volume, s32 *sector, s32 *length, s32 *channel, s32 *again, s32 *is_music);
void sounds_start(s32 unused);
void sounds_finish(void);
void keep_between(s32 *v, s32 least, s32 most);
void main_volume_same(s16 v);
void main_volume_set(s32 right, s32 left);
/* the sound player */
void sound_transfer_set(s32 size);
void sound_levels_set(const SoundLevels *s);


/* ---- vehicles, from their short table ---- */
typedef struct {
    u8 gears, gear[7], last_gear, wheel_size, engine_mass, engine_drag, unkc, unkd, engine_force, points, at[16], force[16];
    u8 air, middle_height, mass, brakes, steer, cornering, grip_loss, grip_gain, holds, slide_drag, slide_show, steer_drag;
    u8 nod_rate, nod_drag, nod_damping, nod_limit, lean_rate, lean_drag, lean_damping, lean_limit, turn, nose, bank, lowest, hang, spring_damping, tyre_front, tyre_rear;
    u8 top_revs[5], balance_speed_drag, balance_steer, balance_push, balance_back, balance_drag, turn_drag, lean_to_steer, wing_front, wing_rear, unk5a[18];
} CarTuning;
void car_size(s32 type);

/* ---- the nearest cars ---- */
typedef struct { s32 distance, car; } NearCar;
typedef struct { Position from; s32 speed_x, speed_z; NearCar near[10]; } Hearing;
typedef struct { s32 car, distance, x, z, speed; } HeardCar;              /* x: to the side, z: in front, speed: how fast it goes away */
void near_sort(s32 n);
void near_find(s32 own);
void heard_place(HeardCar *h, s32 car);
s32 clamped(s32 v, s32 least, s32 most);
void voice_echo_told(Voice *v, s32 on);
s32 bump_second(Voice *v);
s32 bump_first(Voice *v);
s32 throttle_opens(Voice *v);
s32 throttle_shuts(Voice *v);
s32 horn(Voice *v);
s32 horn_stop(Voice *v);
s32 dash_start(Voice *v);
s32 dash(Voice *v);
s32 burst_low(Voice *v);
s32 burst(Voice *v);
s32 landing(Voice *v);
s32 landing_ring(Voice *v);
s32 crash(Voice *v);
s32 squeak(Voice *v);
s32 alarm_voice(Voice *v, s32 which);
s32 alarm_1(Voice *v);
s32 alarm_2(Voice *v);
s32 alarm_3(Voice *v);
s32 alarm_4(Voice *v);
s32 alarm(Voice *v);
s32 alarm_stop(Voice *v);
s32 start_beeps(Voice *v);
s32 skid_high(Voice *v);
s32 skid(Voice *v);
s32 road_left(Voice *v);
s32 road_right(Voice *v);
s32 wind_left(Voice *v);
s32 wind_right(Voice *v);
s32 revs_shake(void);
s32 engine_loop(Voice *v, s32 which);
s32 engine_loop_low(Voice *v, s32 which);
s32 engine_loop_noise(Voice *v, s32 which);
s32 engine_main(Voice *v);
s32 engine_main_2(Voice *v);
s32 engine_low_1(Voice *v);
s32 engine_low_2(Voice *v);
s32 engine_noise(Voice *v);
void engine_revs(Engine *e, s32 revs);
void engine_follow(Engine *e);
void engine_throttle(Engine *e, s32 throttle);
void engine_idle(Engine *e);
void engine_sounds_choose(void);
void engine_sounds_new(void);
void engine_sounds_delete(void);
void engine_set(const SoundOrder *o);
s32 engine_starter(Voice *v);
s32 engine_start(Voice *v);
void other_clear(OtherEngine *e);
void other_near(OtherEngine *e, const HeardCar *h, s32 x, s32 z);
void other_far(OtherEngine *e, const HeardCar *h, s32 x, s32 z);
void other_step(OtherEngine *e, const HeardCar *h);
void other_begin(OtherEngine *e, const HeardCar *h);
void others_new(void);
void others_begin(void);
void others_end(void);
void others_delete(void);
void others_look(void);
void others_step(void);
s32 other_horn(Voice *v);
s32 other_engine(Voice *v, OtherEngine *e);
s32 other_engine_1(Voice *v);
s32 other_engine_2(Voice *v);
s32 other_engine_3(Voice *v);
s32 other_engines_start(Voice *v);
s32 whistle(Voice *v);
s32 fired_1(Voice *v);
s32 fired_2(Voice *v);
void echo_set(s32 on);
void echo_kind(s32 kind);
void echo_begin(s32 unused);
void sound_player_start(SoundSetup *s);
void sound_steps_start(void);
void sound_steps_stop(void);
void sound_player_ready(void);
void sound_player_stop(void);
void sound_sets_of(const SoundSetup *s);
void sound_sets_load(const SoundSetup *s, s32 from);
void sounds_load(SoundSetup *s);
void sounds_of_vehicle(s32 vehicle, void *room);
void sound_order_send(SoundOrder *o);
s32 sample_step(Voice *v);
void sound_order_do(const SoundQueued *q);
void sound_step(void);
void sounds_quiet(void);
void script_begin(Voice *v, const u32 *script);
s32 script_step(Voice *v);
s32 script_play(Voice *v);

/* ---- start ---- */
void picture_show(const Picture *p);
void picture_file_show(const u32 *file);
void maker_show(void);
void polys_load(void);
void polys_show(void);
void save_start(void);
void game_run(void);
u8 *part_unpack(const u16 *from, u8 *to, const u8 *end);
void unpack_sector_ready(s32 what, u8 *answer);
void unpack_sector_in(void);
const void *unpack_sector_wait(void);
void unpack_sector_done(void);

/* ---- platform/ps1: made anew for each console ---- */
typedef struct { u32 start, globals, to, size, data, data_size, empty, empty_size, stack, stack_size, unk28[4]; } ProgramHead;
s32 program_head(ProgramHead *h, const u8 *file);
s32 program_load(ProgramHead *h, const char *name);
void link_write(u8 who_for, const u8 *word);
void link_greet(const char *word);
void link_received(void);
void link_failed(void);
void link_start(const char *name);
void link_stop(void);
void ticks_more(void);
void picture_start(void);
void picture_stop(void);
void pads_start(void);
void pads_stop(void);
void card_start(const char *prefix);
void card_stop(void);
void card_forget(void);
/* of the PS1 itself */
void interrupts_off(void);
void interrupts_on(void);
void interrupts_start(void);
void interrupts_stop(void);
void code_changed(void);
s32 event_open(u32 of, u32 what, u32 how, void *f);
s32 event_on(s32 event);
s32 event_off(s32 event);
s32 event_close(s32 event);
s32 event_test(s32 event);
s32 serial_do(s32 what, s32 a, s32 b);
void serial_add(void);
void serial_remove(void);
s32 clock_set(u32 clock, s32 most, s32 how);
s32 clock_start(u32 clock);
void geometry_start(void);
s32 chip_reset(s32 how);
void pads_room_set(void *a, s32 a_size, void *b, s32 b_size);
void pads_begin(void);
void pads_end(void);
void pads_clear_interrupt(s32 on);
void cards_begin(s32 with_pads);
void cards_go(void);
void cards_end(void);
void card_files_start(void);
void cards_by_themselves(s32 on);
s32 card_clear(s32 port);
s32 card_read_head(s32 port);
s32 disc_start(void);
void disc_stop(void);
s32 disc_sector_take(void *to, s32 words);
void *disc_ready_call(void *f);
void *disc_in_call(void *f);
void program_run(s32 count, const char *const *words, u32 start, u32 stack, u32 globals);

#include "globals_at.h"
/* The original data has these layouts */
#include <stddef.h>
#ifdef M2CTX
#define SAME(name, what) typedef int same_##name
#else
#define SAME(name, what) typedef char same_##name[(what) ? 1 : -1]
#endif
#ifdef GP_R
SAME(car, sizeof(Car) == 480); SAME(car_type_size, sizeof(CarType) == 332);
#else
SAME(car, sizeof(Car) == 476); SAME(car_type_size, sizeof(CarType) == 316);
#endif
SAME(car_type, 1 && offsetof(CarType, top_speed) == 0x48 && offsetof(CarType, resized_force) == 0xfc);
SAME(car_heading, offsetof(Car, heading) == 0x68); SAME(car_distance, offsetof(Car, distance) == 0xec); SAME(car_wheel, offsetof(Car, wheel) == 0x120);
#ifndef M2CTX
SAME(car_tuning, sizeof(CarTuning) == 0x6c && offsetof(CarTuning, turn) == 0x44 && offsetof(CarTuning, top_revs) == 0x4c); SAME(program_head, sizeof(ProgramHead) == 56); SAME(hearing, offsetof(Hearing, near) == 32);
SAME(music_state, sizeof(MusicState) == 0x28); SAME(display, sizeof(Display) == 20); SAME(loading, sizeof(void *) != 4 || sizeof(LoadingState) == 0x20); SAME(sound_order, sizeof(void *) != 4 || sizeof(SoundOrder) == 0x48); SAME(sound_levels, sizeof(SoundLevels) == 0x28 && offsetof(SoundLevels, cd_mix) == 0x18); SAME(levels, offsetof(LevelSettings, gap) == 16);
SAME(engine_size, sizeof(void *) != 4 || (sizeof(Engine) == 0x64 && offsetof(Engine, low_sample) == 0x4c)); SAME(other_engine, sizeof(void *) != 4 || sizeof(OtherEngine) == 0x30); SAME(engine_sounds_size, sizeof(EngineSounds) == 0x90 && sizeof(CarPower) == 0x64); SAME(sound_sets_size, sizeof(void *) != 4 || (sizeof(SoundSets) == 0x48 && sizeof(SoundQueue) == 0x144));
SAME(voice_size, sizeof(void *) != 4 || (sizeof(Voice) == 0x98 && offsetof(Voice, set) == 0x34 && offsetof(Voice, want_left) == 0x74)); SAME(player_size, sizeof(void *) != 4 || (sizeof(SoundPlayer) == 0x1070 && offsetof(SoundPlayer, voice) == 0x1004)); SAME(bank_tone_size, sizeof(BankTone) == 32 && sizeof(BankProgram) == 16);
SAME(movie_size, sizeof(void *) != 4 || sizeof(Movie) == 0x40); SAME(movie_ready, sizeof(void *) != 4 || offsetof(Movie, ready) == 0x24); SAME(scene_size, sizeof(OpeningScene) == 12); SAME(shot_eye, offsetof(OpeningShot, eye) == 0x14); SAME(shot_still, offsetof(OpeningShot, still) == 0x2c);
#endif
SAME(car_coins, offsetof(Car, coins) == 0x1b7); SAME(car_frozen, offsetof(Car, frozen_time) == 0x1ce); SAME(car_rank, offsetof(Car, rank) == 0xe); SAME(car_steer, offsetof(Car, steer_before) == 0x1d4);
#ifdef GP_R
#define BODY_MORE 0x20
#else
#define BODY_MORE 0
#endif
SAME(body_controls, offsetof(Body, controls) == 0xd0 + BODY_MORE); SAME(body_hit, offsetof(Body, hit) == 0xe8 + BODY_MORE); SAME(body_old, offsetof(Body, old_x) == 0x6c + BODY_MORE);
SAME(menu, sizeof(Menu) == 0x20 && sizeof(MenuItem) == 12 && sizeof(MenuPad) == 16); SAME(dialog, sizeof(Dialog) == 0x38); SAME(option, sizeof(Option) == 24 && sizeof(TrackList) == 0x28 && sizeof(TrackRecords) == 112);
SAME(sparks, sizeof(SparkPool) == 24 && sizeof(Star) == 28 && sizeof(Firework) == 28 && sizeof(FireworkStage) == 8 && sizeof(NameEntry) == 44);
SAME(results, sizeof(Swing) == 20 && offsetof(ResultStage, cheer) == 0x18 && offsetof(ResultStage, title) == 0x24 && offsetof(Podium, order) == 0x38 && sizeof(Podium) == 0x58);
SAME(levels, sizeof(LevelSettings) == 44 && sizeof(Video) == 0x54);
SAME(videos, sizeof(VideoFolder) == 1024 && sizeof(VideoEntry) == 36 && offsetof(VideoPicker, count) == 0x74 && sizeof(CardFile) == 100 && offsetof(CardFiles, chosen) == 0x5dc && sizeof(CardEntry) == 40);
SAME(weapon, sizeof(Weapon) == 0x60); SAME(effect, sizeof(Effect) == 0x44); SAME(reel, sizeof(Reel) == 0x28); SAME(guide, sizeof(Guide) == 0x28); SAME(track_part, sizeof(TrackPart) == 0x2c);
#endif
