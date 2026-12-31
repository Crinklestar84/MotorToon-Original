/* 3D arithmetic each system provides in its fastest form (on PS1: the 3D chip). */
#ifndef GEOMETRY_H
#define GEOMETRY_H
#include "types.h"
typedef struct { s16 x, y, z, pad; } Vertex;
void project_triangle(const Vertex *a, const Vertex *b, const Vertex *c);   /* to the screen, with the current view */
u32 project_flags(void);             /* bit 31: a limit was exceeded; bits 22-30: which, other than nearness */
s32 projected_area(void);            /* twice the triangle's area on screen; 0 or more when seen from behind */
u32 projected_xy(int corner);        /* y in the upper half, x in the lower */
s32 projected_depth(int corner);
void project_corner(const Vertex *d);        /* one more corner: it becomes corner 2, and the others move down one place */
void projected_from(s32 at[3]);              /* right after project_corner: where that corner is as seen from the eye */
s32 project_sized(const Vertex *v, s32 size);  /* as project_corner; returns how large something of this size is there, 4096 at most */
void average_scales(s32 of_3, s32 of_4);      /* what the sum of the depths is multiplied by, in 4096ths */
s32 projected_average(int corners);          /* the depth used for sorting: that of 3 or 4 corners together */

/* The current view: where things are seen from, and which way they are turned. Every project_... uses it. */
typedef struct { s16 m[3][3], spare; s32 at[3]; } Matrix;              /* m: 4096 = 1 */
void view_get(Matrix *v);
void view_set(const Matrix *v);
void view_centre(s32 x, s32 y);      /* the middle of the picture */
void view_distance(s32 d);           /* from the eye to the screen: how wide the view is */
#endif
