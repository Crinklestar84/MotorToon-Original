/* Sharper copy of the picture, drawn beside the exact one and only ever shown on screen. */
typedef struct { s32 x, y, r, g, b, u, v; } V;
typedef struct { u8 kind, tex, raw, semi, mode, setmask, chkmask; s16 cx0, cy0, cx1, cy1; u16 page; u32 tw, clut, col; V v[3]; s32 w, h, fx, fy; } HiPrim;
enum { HI_TRI, HI_RECT, HI_FILL };
extern int hi_scale;                          /* 1 = off */
void hi_add(const HiPrim *p);
void hi_flush(void);
void hi_upload(int x, int y, int w, int h);   /* video memory was written directly */
void hi_copy(int xs, int ys, int xd, int yd, int w, int h);
