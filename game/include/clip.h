/* Polygons with 3 to 9 corners, cut where they leave the picture or come too close to the eye */
#ifndef CLIP_H
#define CLIP_H
#include "game.h"
enum { COLOURS = 1, TEXTURE = 2, SPLIT = 4 };        /* a colour at each corner; a texture; to be cut up into small pieces */
enum { CUT_LEFT = 1, CUT_RIGHT = 2, CUT_TOP = 4, CUT_BOTTOM = 8 };
typedef struct { s32 depth; u32 command, uv0, uv1; int how; } Paint;    /* in the upper halves of uv0 and uv1: palette and texture page */

/* Two corners being mixed: ordinary numbers, and packed ones (a colour and a texture place) */
typedef struct { s32 v[2]; u32 packed[2]; } Mix;
void mix_middle(Mix *to, const Mix *a, const Mix *b);
u32 colour_spread(u32 c);                            /* room between the parts, so that all can be averaged at once */
u32 colour_packed(u32 c);
u32 uv_spread(u32 uv);
u32 uv_packed(u32 uv);

typedef struct { s32 left, top, right, bottom; } Bounds;
void bounds_start(Bounds *b);
void bounds_add(Bounds *b, s32 x, s32 y);
s32 bounds_edges(const Bounds *b);                   /* the edges to cut at; -1 when all is outside the picture */

void corner_copy(ClipPoint *to, const ClipPoint *from, int how);
void corner_place(ClipPoint *to, const Vertex *v);   /* on the screen, exact even when the quick projection is out of its range */
void corner_view(ViewPoint *to, const Vertex *v);
s32 near_cut(s32 n, int how);                        /* view_points to clip_points; returns the corners left */
s32 polygon_area(s32 n);                             /* of clip_points; 0 or more when seen from behind */
void polygon_cut(s32 n, const Paint *paint, s32 edges);  /* draws clip_points */
void polygon_draw(s32 n, const Paint *paint);        /* finds the edges to cut at itself */
void split_draw(s32 n, const Paint *paint);          /* draws split_points */
#endif
