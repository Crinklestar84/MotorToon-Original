/* The two bonus games, Tank Combat and Submarine-X: what they share. Both were made with Sony's own 3D library instead of the main game's. */
#ifndef BONUS_H
#define BONUS_H
#include "types.h"
typedef void (*Hook)(void);
#include "geometry.h"
#include "callback.h"
#include "moment.h"
typedef struct { s16 x, y, w, h; } Box;                                  /* a rectangle of the picture memory */
typedef struct { s32 x, y, z, w; } Place;
typedef struct { Place scale; Vertex turn; Place place; } FrameParts;
/* a place and direction in the world, relative to another one */
typedef struct Frame { u32 done; Matrix m, world; FrameParts *parts; struct Frame *above, *below; } Frame;
typedef struct { u32 how; Frame *frame; const u32 *model; u32 id; } Thing;                                      /* a model in the world */
typedef struct { u32 how; s16 x, y; u16 w, h, page; u8 u, v; s16 colours_x, colours_y; u8 r, g, b; s16 middle_x, middle_y, scale_x, scale_y; s32 turn; } Sprite;
typedef struct { u32 how; s16 x, y; u16 w, h; u8 r, g, b; } Rectangle;
typedef struct { u32 how; s16 x0, y0, x1, y1; u8 r, g, b; } Line;
typedef struct { s32 bits; u32 *slots; u32 from, depth; u32 *first; } Order;                                    /* what is drawn, sorted by distance */
typedef struct { s32 from[3], to[3], turn; Frame *in; } View;
typedef struct { u32 mode; s16 x, y; u16 w, h; u32 *dots; s16 colours_x, colours_y; u16 colours_w, colours_h; u32 *colours; } Image;
typedef struct { Box shown, area; u8 interlaced, colours_24, pad[2]; } ScreenShown;                             /* what the television shows */
typedef struct { Box limits; s16 x, y; Box texture_window; u16 page; u8 dither, to_shown, clear, r, g, b; u32 list[16]; } ScreenDrawn;   /* where is drawn */
typedef struct { ScreenShown shown; ScreenDrawn drawn; u32 spare[16]; } Screen;
typedef struct { s16 u, v, page, colours, w, h; } Picture;                                                      /* a part of a loaded picture page */
typedef struct { u8 minute, second, sector, track; } DiscPlace;
typedef struct { s32 size; Box at; u32 dots[1]; } ImagePart;
typedef struct { u32 mark, how; ImagePart first; } ImageFile;                                                   /* how: 1 256 colours, 2 no table; 8 the colours come first */
typedef struct { DiscPlace at; u32 size; char name[16]; } DiscFile;
typedef struct { char name[20]; s32 kind, size; void *next; s32 head; char pad[4]; } CardFile;
/* one of a game's moving things, in a list */
typedef struct { const char *file; s32 length; s16 track, loop; } Music;

/* ---- Sony's library ---- */
s32 event_close(s32 event);
void interrupts_off(void);
void interrupts_on(void);
void interrupts_start(void);
void interrupts_stop(void);
s32 event_open(u32 of, u32 what, u32 how, void *f);
s32 event_on(s32 event);
s32 event_off(s32 event);
s32 event_test(s32 event);
void program_begin(void);
void system_get(s32 *events, s32 *tasks, s32 *stack);
void system_set(s32 events, s32 tasks, s32 stack);
void program_go(const char *name, s32 count, const char **words);
s32 ticks_low(u32 timer);
s32 file_open(const char *name, u32 how);
s32 file_read(s32 file, void *to, s32 size);
s32 file_write(s32 file, const void *data, s32 size);
s32 file_close(s32 file);
void *file_first(const char *name, void *to);
void *file_next(void *to);
s32 card_format(const char *name);
s32 card_info(s32 slot);
s32 card_load(s32 slot);
s32 card_clear(s32 slot);
s32 serial_do(s32 what, s32 a, s32 b);
void serial_add(void);
void serial_remove(void);
s32 random_number(void);
char *text_add(char *to, const char *more);
char *text_copy(char *to, const char *from);
s32 text_length(const char *t);
void image_send(const Box *to, const void *data);
void area_clear(const Box *area, s32 r, s32 g, s32 b);
s32 chip_wait(s32 how);
s32 chip_reset(s32 how);
void display_mask(s32 shown);
s32 frame_wait(s32 how);
s32 lines_passed(void);
void lines_restart(void);
s32 messages_open(s32 x, s32 y, s32 w, s32 h, s32 clear, s32 most);
void model_ready(u32 *model);                            /* turns the offsets in a loaded model into addresses */
void model_link(const u32 *model, Thing *t, s32 which);
void frame_start(Frame *above, Frame *f);
void model_draw(Thing *t, Order *o, s32 shift, void *work);
void models_start(void);
void models_near(s32 depth);
void geometry_start(void);
void matrix_push(void);
void matrix_pop(void);
void matrix_turn(const Vertex *turn, Matrix *to);
void lights_colours(const Matrix *m);
void light_back(s32 r, s32 g, s32 b);
void fog_colour(s32 r, s32 g, s32 b);
void fog_near(s32 near, s32 screen);
void fog_far(s32 far_, s32 screen);
s32 sine(s32 angle);
s32 cosine(s32 angle);
void screens_start(s32 w, s32 h, s32 interlaced, s32 dither, s32 colours_24);
void screens_at(s32 x0, s32 y0, s32 x1, s32 y1);
void screens_limits(const Box *b);
void screen_shown_make(ScreenShown *s, s32 x, s32 y, s32 w, s32 h);
void screen_drawn_make(ScreenDrawn *s, s32 x, s32 y, s32 w, s32 h);

s32 screen_drawn(void);                                  /* which of the two screens is not shown now */
void screen_swap(void);
void lines_start(void);
void screen_show(const ScreenShown *s);
void screen_draw_on(const ScreenDrawn *s);
void packets_go(const u32 *first);
void points_mix(Vertex *to, const Vertex *by, s32 count, s32 how_much);          /* to += by * how_much / 4096 */
void order_clear_from(s32 from, s32 depth, Order *o);
void order_draw(Order *o);
void packet_room_set(void *at);
void disc_start(void);
void disc_stop(void);
void disc_messages(s32 how);
s32 disc_answer_wait(s32 how, u8 *answer);
void *disc_file_find(DiscFile *f, const char *name);
s32 disc_order(s32 what, const void *with, u8 *answer);
s32 disc_ask(s32 what, const void *with, u8 *answer);
s32 disc_read(s32 sectors, void *to, s32 how);
s32 disc_read_wait(s32 how, u8 *answer);
void disc_get(void *to, s32 words);
void disc_when_ready(void *f);
s32 disc_contents(s32 which, u8 *table);
void pad_start(s32 how);
u32 pad_read(s32 which);
void pad_stop(void);
void sounds_start(void);
void sounds_finish(void);
void sounds_rate(s32 how);
void sounds_echo_kind(s32 how);
void sounds_go(void);
s16 bank_open(const u8 *head, s16 bank);
s16 bank_send(const u8 *samples, s16 bank);
s16 bank_sent(s16 how);
void voice_play(s16 voice, s16 bank, s16 program, s16 tone, s16 note, s16 fine, s16 left, s16 right);
void voice_stop(s16 voice);
void volume_main(s16 left, s16 right);
void volume_disc(s8 from, s16 left, s16 right);
void disc_sound(s8 from, s8 what, s8 on);
void pad_change_clear(s32 on);
/* what a set of games shares, in place of game.h */
#define LINK_PATIENCE 301
#define XY(x, y) ((u32)(x) + ((u32)(y) << 16))                                                                    /* two half-words of a packet, as the original adds them: a negative x borrows from y */
#ifndef M2CTX
#include "globals_at.h"
#endif
#endif
