/* Letters: three fonts, with colours, shadows and pairs of letters that move closer together */
#include "game.h"
enum { NEW_LINE = 10, COLOUR = 27 };        /* COLOUR is followed by red, green and blue */
#define BLANK 9                             /* as wide as a digit */

/* ---- one letter ---- */
/* How much closer a letter goes to the one before it */
static s32 pair_at(int start, s32 c, s32 before, int count, const u8 (*pairs)[2]) {
    u32 i = (u32)(start + c);
    return i < (u32)count && pairs[i][0] == before ? pairs[i][1] : 0;
}
s32 pair_big(s32 c, s32 before) { return pair_at(pairs_big_at[before], c, before, 456, pairs_big); }
s32 pair_small(s32 c, s32 before) { return pair_at(pairs_small_at[before], c, before, 135, pairs_small); }
s32 pair_title(s32 c, s32 before) { return pair_at(pairs_title_at[before], c, before, 132, pairs_title); }
static s32 pair_closer(const Font *f, s32 c, s32 before) {
    return !before ? 0 : f == font_list[0] ? pair_big(c, before) : f == font_list[1] ? pair_small(c, before) : pair_title(c, before);
}
/* Codes from 128 on are pictures of buttons; which ones depends on the controller */
static s32 real_letter(s32 c) { return c & 128 ? button_letters[writer.buttons][c & 3] : c; }
static u32 letter_page(const Font *f, int n) { return (u32)((f->palette_y + n) << 6 | f->palette_x >> 4) << 16; }

static void text_put(u32 *packet) { ot_link(text_slot, packet); text_slot = packet; }
static void letter_put(u32 colour, s32 x, s32 y, u32 look, u32 size) {
    u32 *p = packet_alloc(5);
    p[0] = 0x04000000; p[1] = colour; p[2] = (u32)y << 16 | (x & 0xffff); p[3] = look; p[4] = size;
    text_put(p);
}
void letter_draw(s32 code) {
    s32 c = real_letter(code & 255); const Letter *l = &writer.font->letters[c];
    writer.x -= pair_closer(writer.font, c, writer.before);
    if (l->w) {
        s32 x = l->dx + writer.x, y = l->dy + writer.y; u32 look = (l->uv & 0xfffe) | writer.page[l->page], size = (u32)l->h << 16 | l->w;
        if (writer.shadow) letter_put(0x64000000, x + 1, y + 1, look, size);
        letter_put(writer.colour, x, y, look, size);
    }
    writer.x += l->advance + writer.space; writer.before = c;
}
s32 letter_width(s32 c) { return writer.font->letters[c & 255].advance; }

/* ---- texts ---- */
void text_page(void) {
    u32 *p = packet_alloc(2);
    p[0] = 0x01000000; p[1] = (area_mode() & ~0x19fu) | writer.font->mode;
    text_put(p);
}
void text_begin(void) { text_slot = slot_now(); text_page(); }
void text_place(s32 x, s32 y) { writer.x = writer.left = x; writer.y = y; writer.before = 0; }
void text_move(s32 x, s32 y) { text_place(x, y); text_begin(); }
void text_buttons(s32 set) { writer.buttons = (s8)set; }
/* n: the font, + 16 with a shadow, + 32 in its second colour */
void text_style(s32 n) {
    const Font *f = writer.font = font_list[n & 15]; int look = n & 32 ? 2 : 0;
    writer.shadow = n & 16 ? 1 : 0; writer.before = 0;
    writer.page[0] = letter_page(f, look); writer.page[1] = letter_page(f, look + 1);
}
static const u8 *colour_code(const u8 *s) { set_shade((u32)(s[1] | s[3] << 16 | s[2] << 8)); return s + 4; }

void text_draw(const char *t) {
    const u8 *s = (const u8 *)t; u32 colour = writer.colour;
    while (*s) {
        if (*s == NEW_LINE) { writer.x = writer.left; writer.y += writer.font->line + writer.line_space; writer.before = 0; s++; }
        else if (*s == COLOUR) s = colour_code(s);
        else letter_draw(*s++);
    }
    writer.colour = colour;
}
void text_at(s32 x, s32 y, const char *t) { text_move(x, y); text_draw(t); }

/* The width up to the end of the line; *end: where that is */
static s32 line_width(const u8 *s, const u8 **end) {
    s32 width = 0, before = 0;
    while (*s && *s != NEW_LINE) {
        if (*s == COLOUR) { s += 4; continue; }
        s32 c = real_letter(*s++);
        width += writer.font->letters[c].advance + writer.space - pair_closer(writer.font, c, before);
        before = c & 255;
    }
    *end = s; return width;
}
static void text_lines(s32 x, s32 y, const char *t, int centred) {
    const u8 *s = (const u8 *)t, *end; u32 colour = writer.colour;
    text_begin(); writer.y = y;
    for (;;) {
        s32 width = line_width(s, &end);
        writer.x = writer.left = x - (centred ? width >> 1 : width); writer.before = 0;
        while (s < end) { if (*s == COLOUR) s = colour_code(s); else letter_draw(*s++); }
        writer.y += writer.font->line + writer.line_space;
        if (!*end) break;
        s = end + 1;
    }
    writer.colour = colour;
}
void text_centred(s32 x, s32 y, const char *t) { text_lines(x, y, t, 1); }
void text_right(s32 x, s32 y, const char *t) { text_lines(x, y, t, 0); }
s32 text_width(const char *t) {
    const u8 *s = (const u8 *)t, *end; s32 most = 0;
    for (;;) { s32 w = line_width(s, &end); if (w > most) most = w; if (!*end) return most; s = end + 1; }
}
s32 text_height(const char *t) {
    s32 h = writer.font->line;
    for (; *t; t++) if (*t == NEW_LINE) h += writer.font->line + writer.line_space;
    return h;
}

/* Small letters without the pairs, faster: for the times during a race */
void text_quick(s32 x, s32 y, u32 colour, const char *t) {
    const Font *f = &font_small; u32 page[2] = { letter_page(f, 0), letter_page(f, 1) }, half = ((colour >> 1 & 0x7f7f7f) + 0x10101) | 0x64000000, *p;
    for (; *t; t++) {
        const Letter *l = &letters_small[(u8)*t];
        if (l->w) {
            p = packet_alloc(5);
            p[0] = 0x04000000; p[1] = half; p[2] = (u32)(l->dy + y) << 16 | (u32)(x + l->dx); p[3] = l->uv | page[l->page]; p[4] = (u32)l->h << 16 | l->w;
            ot_link(draw_slot, p);
        }
        x += l->advance;
    }
    p = packet_alloc(2); p[0] = 0x01000000; p[1] = (draw_area->mode & ~0x19fu) | f->mode;
    ot_link(draw_slot, p);
}

/* ---- numbers ---- */
static s32 take(s32 *n, s32 unit) { s32 d = 0; while (*n >= unit) { *n -= unit; d++; } return d; }
static void digit_or_blank(s32 d) { letter_draw(d ? d + '0' : BLANK); }
void number_1(s32 n) { n += '0'; letter_draw(n > '9' ? n + 7 : n); }                /* ten and more: A, B, C ... */
void number_2_zero(s32 n) { take(&n, 100); letter_draw(take(&n, 10) + '0'); letter_draw(n + '0'); }
void number_2(s32 n) { take(&n, 100); digit_or_blank(take(&n, 10)); letter_draw(n + '0'); }
void number_3(s32 n) {
    take(&n, 1000);
    s32 hundreds = take(&n, 100), tens = take(&n, 10);
    digit_or_blank(hundreds); if (hundreds) letter_draw(tens + '0'); else digit_or_blank(tens);
    letter_draw(n + '0');
}
