/* Check build: the 3D arithmetic is done by the emulated PS1 chip, which the old helper functions also read. */
#include "cpu.h"
#include "geometry.h"
static void corner(int n, const Vertex *v) { u32 xy; memcpy(&xy, v, 4); gte_write(n * 2, xy); gte_write(n * 2 + 1, (u32)(s32)v->z); }
void project_triangle(const Vertex *a, const Vertex *b, const Vertex *c) { corner(0, a); corner(1, b); corner(2, c); gte_cmd(0x4a280030); }
u32 project_flags(void) { return gte_readc(31); }
s32 projected_area(void) { gte_cmd(0x4b400006); return (s32)gte_read(24); }
u32 projected_xy(int n) { return gte_read(12 + n); }
s32 projected_depth(int n) { return (s32)gte_read(17 + n); }
void view_get(Matrix *v) { u32 c[8]; for (int i = 0; i < 8; i++) c[i] = gte_readc(i); memcpy(v, c, sizeof c); }
void view_set(const Matrix *v) { u32 c[8]; memcpy(c, v, sizeof c); for (int i = 0; i < 8; i++) gte_writec(i, c[i]); }
void view_centre(s32 x, s32 y) { gte_writec(24, (u32)x << 16); gte_writec(25, (u32)y << 16); }
void view_distance(s32 d) { gte_writec(26, (u32)d); }
void project_corner(const Vertex *d) { corner(0, d); gte_cmd(0x180001); }
s32 projected_average(int corners) { gte_cmd(corners == 3 ? 0x158002d : 0x168002e); return (s32)gte_read(7); }
void projected_from(s32 at[3]) { for (int i = 0; i < 3; i++) at[i] = (s32)gte_read(25 + i); }
s32 project_sized(const Vertex *v, s32 size) {
    u32 a = gte_readc(27), b = gte_readc(28); gte_writec(27, (u32)size); gte_writec(28, 0);
    project_corner(v); s32 shown = (s32)gte_read(8);
    gte_writec(27, a); gte_writec(28, b); return shown;
}
void average_scales(s32 of_3, s32 of_4) { gte_writec(29, (u32)of_3); gte_writec(30, (u32)of_4); }
