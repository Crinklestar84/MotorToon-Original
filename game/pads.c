/* Controller settings: which button does what, the analog controller's feel, and the code that describes a new kind of controller. */
#include "game.h"
#include "callback.h"
enum { GONE_FOR = 5, ROWS = 80, LINE = 16, NEGCON = 0x23, CODE_LETTERS = 64, KEYS = 16 };
static u32 wave(void) { return colour_wave(menu_colours.wave_a, menu_colours.wave_b); }
static u32 shade_of(int chosen) { return chosen ? wave() : menu_colours.normal; }
/* While a controller is changed it answers nothing for a moment. 0: another kind is there now, or none for too long */
static int still_there(s32 *missing, s32 kind, s32 note) {
    s32 now = pad_kind(menu_port);
    if (now == PAD_CHANGING) return ++*missing < GONE_FOR;
    *missing = now == kind ? 0 : note;
    return now == kind;
}

/* ---- the buttons ---- */
#define GREEN "\x1b\0\xff\0"
#define CYAN "\x1b\0\xff\xff"
#define PINK "\x1b\xff\0\xff"
#define RED "\x1b\xff\0\0"
static const char *digital_name(u32 button) {
    return button == 0x80 ? PINK "\x13" : button == 0x40 ? CYAN "\x11" : button == 0x20 ? RED "\x10" : button == 0x10 ? GREEN "\x12"
        : button == 8 ? "R1" : button == 4 ? "L1" : button == 2 ? "R2" : button == 1 ? "L2" : "";
}
static const char *analog_name(u32 button) {
    int is_negcon = pad_maker_now == NEGCON;
    return button == 0x80 ? PINK "\x83" : button == 0x40 ? CYAN "\x81" : button == 0x20 ? RED "\x80" : button == 0x10 ? GREEN "\x82"
        : button == 8 ? is_negcon ? "R" : "R1" : button == 4 ? is_negcon ? "L" : "L1" : button == 2 ? "R2" : button == 1 ? "L2" : "";
}
typedef struct { const char *title, *line[7]; u8 slot[7]; s32 lines; } ButtonTexts;      /* line i sets button[slot[i]] */
#ifdef GP_R                                 /* no button for items */
static const ButtonTexts digital = { "DIGITAL CONTROLLER\nSETTINGS", { "Accel. :", "Brake :", "Reverse :", "Camera Up :", "Camera Down :", "Back Monitor :", 0 }, { 0, 1, 2, 3, 4, 5, 0 }, 6 };
static const ButtonTexts analog = { "BUTTON SETTINGS", { "Accel. :", "Brake :", "Reverse :", "Camera Change :", "Back Monitor :", 0, 0 }, { 0, 1, 2, 3, 4, 0, 0 }, 5 };
#else
static const ButtonTexts digital = { "DIGITAL CONTROLLER\nSETTINGS", { "Accel. :", "Brake :", "Item :", "Reverse :", "Camera Up :", "Camera Down :", "Back Monitor :" }, { 0, 1, 6, 2, 3, 4, 5 }, 7 };
static const ButtonTexts analog = { "BUTTON SETTINGS", { "Accel. :", "Brake :", "Item :", "Reverse :", "Camera Change :", "Back Monitor :", 0 }, { 0, 1, 5, 2, 3, 4, 0 }, 6 };
#endif

static void buttons_show(const PadButtons *b, const ButtonTexts *t) {
    s32 i, y = ROWS;
    text_style(16); set_shade(menu_colours.title); text_centred(160, 40, t->title);
    set_shade(shade_of(b->chosen == 0)); text_centred(160, y, "Back to default");
    for (i = 0; i < t->lines; i++) {
        y += LINE; set_shade(shade_of(b->chosen == i + 1)); text_right(160, y, t->line[i]);
        set_shade(menu_colours.normal);
        if (t == &digital) text_at(168, y, digital_name(b->button[t->slot[i]])); else text_centred(172, y, analog_name(b->button[t->slot[i]]));
    }
    set_shade(shade_of(b->chosen == t->lines + 1)); text_style(18); text_centred(160, 216, "EXIT");
    menu_back_still();
}
void pad_digital_draw(PadButtons *b) { buttons_show(b, &digital); }
void pad_analog_draw(PadButtons *b) { buttons_show(b, &analog); }

static void digital_default(PadButtons *b) { u16 *a = b->button; a[0] = 0x40; a[1] = 0x80; a[6] = 0x20; a[2] = 0x10; a[3] = 2; a[4] = 1; a[5] = 4; }
static void analog_default(PadButtons *b) { u16 *a = b->button; a[0] = 0x40; a[1] = 0x80; a[5] = 0x20; a[2] = 0x10; a[3] = 8; a[4] = 4; }
/* A button that did something else already changes places */
static void button_set(PadButtons *b, s32 count, s32 slot, u32 button) {
    for (s32 i = 0; i < count; i++) if (b->button[i] == button) { b->button[i] = b->button[slot]; break; }
    b->button[slot] = (u16)button;
}
static s32 buttons_change(PadButtons *b, u32 pressed, const ButtonTexts *t) {
    static const u8 order[8] = { 0x10, 0x40, 0x80, 0x20, 8, 4, 2, 1 };
    s32 leave = t->lines + 1;
    if (pressed & PAD_CANCEL && (b->chosen == 0 || b->chosen == leave)) { play_sound(SOUND_CANCEL); return 0; }
    if (pressed & PAD_OK) {
        if (b->chosen == 0) { if (t == &digital) digital_default(b); else { analog_default(b); play_sound(SOUND_OK); } }
        else if (b->chosen == leave) { b->done = 1; play_sound(SOUND_OK); return 0; }
    }
    if (pressed & PAD_UP) { if (--b->chosen < 0) b->chosen = leave; play_sound(SOUND_MOVE); }
    if (pressed & PAD_DOWN) { if (++b->chosen > leave) b->chosen = 0; play_sound(SOUND_MOVE); }
    if (b->chosen > 0 && b->chosen < leave) for (int i = 0; i < 8; i++) if (pressed & order[i]) { button_set(b, t->lines, t->slot[b->chosen - 1], order[i]); play_sound(SOUND_MOVE); }
    return 1;
}
s32 pad_digital_step(PadButtons *b, u32 first, u32 second) { return still_there(&b->missing, 1, 0) ? buttons_change(b, first | second, &digital) : 0; }
s32 pad_analog_step(PadButtons *b, u32 first, u32 second) { return still_there(&b->missing, 2, 1) ? buttons_change(b, first | second, &analog) : 0; }

static void buttons_edit(PadButtons *b, u16 *set, const ButtonTexts *t, MenuStep step, MenuDraw draw) {
    b->done = b->chosen = b->missing = 0;
    for (s32 i = 0; i < t->lines; i++) b->button[t->slot[i]] = set[i];
    menu_loop(MENU_ONE, b, step, draw);
    for (s32 i = 0; i < t->lines; i++) set[i] = b->button[t->slot[i]];
}
void pads_buttons(void) { PadButtons b; music_play(MUSIC_RACE_MENU); buttons_edit(&b, pad_settings, &digital, (MenuStep)pad_digital_step, (MenuDraw)pad_digital_draw); }
/* The next ones return 0 when the controller is gone */
s32 pad_analog_buttons(void) { PadButtons b; buttons_edit(&b, pad_settings + 7, &analog, (MenuStep)pad_analog_step, (MenuDraw)pad_analog_draw); return b.missing == 0; }

/* ---- steering ---- */
static s32 steer(s32 v, s32 centre, s32 curve) {
    static const s32 full[7] = { 3413, 3072, 2730, 2048, 1365, 1024, 682 };      /* how far to turn for all of it, dull to sharp */
    v = (v - centre) * 4096 / full[curve];
    return v < -128 ? -128 : v > 127 ? 127 : v;
}
s32 stick_steer(s32 v) { return steer(v, pad_dead_zone, pad_curve); }
static void pad_model_load(void) { u8 *room = (u8 *)video_room; file_load(room, "config/data"); pad_model = model_prepare((Model *)(room + 4)); }
/* The picture of the controller: one half turns */
static void pad_model_draw(s32 turn) {
    static const u8 fixed[4] = { 1, 5, 0, 4 }, turning[2] = { 3, 2 };
    matrix_push(); matrix_move(0, 90, -900); matrix_turn_x(-512);
    for (int i = 0; i < 4; i++) model_draw(pad_model, fixed[i], 0);
    matrix_turn_z(turn);
    for (int i = 0; i < 2; i++) model_draw(pad_model, turning[i], 0);
    matrix_pop();
}
static void shaded_half(s32 x, s32 y, s32 right, s32 bottom, u32 a, u32 b) {
    u32 *p = packet_alloc(9);
    p[0] = 0x08000000; p[1] = a | 0x38000000; p[2] = (u32)y << 16 | (x & 0xffff); p[3] = a; p[4] = (u32)bottom << 16 | (x & 0xffff);
    p[5] = b; p[6] = (u32)y << 16 | (right & 0xffff); p[7] = b; p[8] = (u32)bottom << 16 | (right & 0xffff);
    packet_put_here(p);
}
/* A bar that goes from colour a over b to c, with a shadow */
void colour_bar_draw(s32 x, s32 y, s32 w, s32 h, u32 a, u32 b, u32 c) {
    a &= 0xffffff; b &= 0xffffff; c &= 0xffffff;
    shaded_half(x, y, x + w / 2, y + h - 1, a, b); shaded_half(x + w / 2, y, x + w - 1, y + h - 1, b, c);
    shade_draw(0x28000000, (x + 1) & 0xffff, y + 1, (x + w) & 0xffff, y + h);
}
s32 pad_feel_step(PadFeel *f, u32 first, u32 second) {
    u32 pressed = first | second;
    if (!still_there(&f->missing, 2, 1)) return 0;
    if (pressed & PAD_CANCEL) { play_sound(SOUND_CANCEL); return 0; }
    if (pressed & PAD_OK) { f->done = 1; play_sound(SOUND_OK); return 0; }
    if (pressed & PAD_RIGHT) { if (++f->curve > 6) f->curve = 6; play_sound(SOUND_MOVE); }
    if (pressed & PAD_LEFT) { if (--f->curve < 0) f->curve = 0; play_sound(SOUND_MOVE); }
    f->turn = -(steer(pad_axis(menu_port, 0), pad_dead_zone, f->curve) * 2048) / 128;
    return 1;
}
void pad_feel_draw(PadFeel *f) {
    text_style(16); set_shade(menu_colours.title); text_centred(160, 40, "SENSITIVITY");
    set_shade(wave()); text_centred(52, 173, "Dull"); text_centred(268, 173, "Sharp");
    text_move(f->curve * 216 / 6 + 47, 187); letter_draw(21);
    colour_bar_draw(50, 176, 220, 8, 0xff, 0xff00ff, 0xff8020);
    set_shade(wave()); text_style(1); text_centred(160, 208, ok_cancel_keys);
    pad_model_draw(f->turn); menu_back_still();
}
s32 pad_feel_run(void) {
    PadFeel f; f.done = f.missing = f.turn = 0; f.curve = pad_curve;
#ifdef TRACK_FILES                          /* the PC version: here a modern controller's stick turns the wheel and does not move the mark */
    extern int stick_only_steers; stick_only_steers = 1;
#endif
    menu_loop(MENU_ONE, &f, (MenuStep)pad_feel_step, (MenuDraw)pad_feel_draw);
#ifdef TRACK_FILES
    stick_only_steers = 0;
#endif
    pad_curve = (u8)f.curve; return f.missing == 0;
}
/* Where is the middle? The player holds the controller straight and presses a button */
s32 pad_middle_step(PadMiddle *m, u32 first, u32 second) {
    u32 pressed = first | second;
    if (!still_there(&m->missing, 2, 1)) return -1;
    m->turn = -(steer(pad_axis(menu_port, 0), m->middle, pad_curve) * 2048) / 128;
    if (m->asking) {
        if (pressed & PAD_CANCEL) { m->asking = 0; m->middle = m->before; play_sound(SOUND_CANCEL); }
        if (pressed & PAD_OK) { m->asking = 0; play_sound(SOUND_OK); }
        return 1;
    }
    if (pressed & PAD_CANCEL) { play_sound(SOUND_CANCEL); return 0; }
    if (pressed & PAD_OK) {
        if (m->chosen == 1) { m->done = 1; play_sound(SOUND_OK); return 0; }
        m->asking = 1; m->before = m->middle; m->middle = pad_axis(menu_port, 0); play_sound(SOUND_OK);
        return 1;
    }
    if (pressed & PAD_UP) { if (++m->chosen > 1) m->chosen = 0; play_sound(SOUND_MOVE); }
    if (pressed & PAD_DOWN) { if (--m->chosen < 0) m->chosen = 1; play_sound(SOUND_MOVE); }
    return 1;
}
void pad_middle_draw(PadMiddle *m) {
    text_style(16); set_shade(menu_colours.title); text_centred(160, 40, "STEERING CALIBRATION");
    if (m->asking) { set_shade(wave()); text_centred(160, 200, ok_cancel_keys); }
    else { set_shade(shade_of(m->chosen == 0)); text_centred(160, 192, "CALIBRATE"); set_shade(shade_of(m->chosen == 1)); text_centred(160, 208, "EXIT"); }
    pad_model_draw(m->turn); menu_back_still();
}
s32 pad_middle_run(void) {
    PadMiddle m; m.done = 0; m.chosen = 0; m.asking = 0; m.before = m.turn = m.missing = 0; m.middle = pad_dead_zone;
    if (menu_loop(MENU_ONE, &m, (MenuStep)pad_middle_step, (MenuDraw)pad_middle_draw) == 0) pad_dead_zone = (u8)m.middle;
    return m.missing == 0;
}

/* ---- the analog controller's menu, before a swinging controller ---- */
static void swing(s32 *turn, s32 *speed, s32 most) {
    *speed -= *turn / 512; *turn += *speed;
    if (*turn > most) { *turn = most; *speed = 0; } else if (*turn < -most) { *turn = -most; *speed = 0; }
}
s32 pad_menu_step(PadMenu *m, u32 first, u32 second) {
    u32 pressed = first | second;
    if (!still_there(&m->missing, 2, 1)) return 0;
    if (pressed & PAD_OK) { if (m->chosen == 3) m->done = 1; play_sound(SOUND_OK); return 0; }
    if (pressed & PAD_CANCEL) { m->done = 0; m->chosen = 3; play_sound(SOUND_CANCEL); return 0; }
    if (pressed & PAD_UP) { if (--m->chosen < 0) m->chosen = 3; play_sound(SOUND_MOVE); }
    if (pressed & PAD_DOWN) { if (++m->chosen > 3) m->chosen = 0; play_sound(SOUND_MOVE); }
    swing(&m->roll, &m->roll_speed, 1024); swing(&m->turn, &m->turn_speed, 512);
    return 1;
}
void pad_menu_draw(PadMenu *m) {
    static const char *const line[3] = { "BUTTON CONFIGURATION...", "SENSITIVITY...", "CALIBRATION..." };
    text_style(16); set_shade(menu_colours.title); text_centred(160, 40, "ANALOG CONTROLLER\nSETTINGS");
    for (int i = 0; i < 3; i++) { set_shade(shade_of(m->chosen == i)); text_centred(160, 120 + i * LINE, line[i]); }
    set_shade(shade_of(m->chosen == 3)); text_style(18); text_centred(160, 184, "EXIT");
    matrix_push(); matrix_move(0, 0, -650); matrix_turn_y(m->turn); matrix_turn_x(-682); matrix_turn_z(m->roll); model_draw(pad_model, 2, 0); matrix_pop();
    menu_back_still();
}
void pads_analog(void) {
    PadMenu m; m.chosen = m.missing = m.roll_speed = m.turn_speed = 0; m.done = 0; m.roll = 1024; m.turn = 512;
    pad_model_load(); music_play(MUSIC_RACE_MENU); pad_maker_now = pad_maker(menu_port);
    for (;;) {
        menu_loop(MENU_ONE, &m, (MenuStep)pad_menu_step, (MenuDraw)pad_menu_draw);
        if (m.missing > 0 || m.chosen == 3) return;
        if (!(m.chosen == 0 ? pad_analog_buttons() : m.chosen == 1 ? pad_feel_run() : pad_middle_run())) return;
    }
}

/* ---- a code for controllers the game does not know: a packed PadType with its check, in hexadecimal ---- */
static u8 digit_letter(s32 n) { return (u8)(n < 10 ? '0' + n : 'A' + n - 10); }
static s32 letter_digit(s32 c) { return c >= ':' ? c - 'A' + 10 : c - '0'; }
static s32 code_read(u8 *to, const u8 *letters) {
    s32 n = 0;
    while (n < CODE_LETTERS / 2 && letters[n * 2] != ' ' && letters[n * 2 + 1] != ' ') { to[n] = (u8)(letter_digit(letters[n * 2]) << 4 | letter_digit(letters[n * 2 + 1])); n++; }
    return n;
}
/* 0 when the code is right: its check, and the size that comes first (written as in unpack.c) */
s32 pad_code_check(const u8 *code, s32 size) {
    s32 at = 0, bits = 0, n = 0;
    if (crc16(code, size) != 0) return -1;
#define BIT(i) (code[(i) >> 3] >> (7 - ((i) & 7)) & 1)
    do { bits++; at++; } while (BIT(at - 1));
    while (bits--) { n = n * 2 + BIT(at) + 1; at++; }
#undef BIT
    return n - 1 == (s32)sizeof(PadType) ? 0 : -1;
}
void pad_code_draw(PadCode *c) {
    s32 i, x;
    text_style(18); set_shade(menu_colours.title); text_centred(160, 40, "ENTER CODE");
    text_style(16); set_shade(menu_colours.normal); text_begin();
    for (i = 0; i < CODE_LETTERS + KEYS; i++) {
        int is_key = i >= CODE_LETTERS, k = i % KEYS, here = is_key ? c->key == k : c->at == i;
        s32 y = is_key ? 160 : ROWS + i / KEYS * LINE, letter = is_key ? digit_letter(k) : c->letters[i];
        x = is_key ? 22 + k * 18 : 24 + k / 2 * 36 + (k & 1) * 14;
        if (i == CODE_LETTERS) { text_style(16); set_shade(menu_colours.normal); text_begin(); }
        text_place(x - (letter_width(letter) >> 1), y);
        if (here) set_shade(wave());
        letter_draw(letter);
        if (here) { key_frame_draw(x - 8, y - 13); set_shade(menu_colours.normal); }
    }
    text_style(18); set_shade(shade_of(c->key >= KEYS)); text_centred(160, 200, "Enter");
    text_style(1); text_centred(160, 220, RED "\x80\x1b\xff\xff\xff/" CYAN "\x81\x1b\xff\xff\xff=Enter    " GREEN "\x82\x1b\xff\xff\xff/" PINK "\x83\x1b\xff\xff\xff=Back");
    menu_back_still();
}
s32 pad_code_step(PadCode *c, u32 first, u32 second) {
    u32 pressed = first | second; s32 was_at = c->at, was_key = c->key;
    if (pressed & PAD_R1 && c->at < CODE_LETTERS && c->letters[c->at] != ' ') c->at++;
    if (pressed & PAD_L1 && c->at) c->at--;
    if (pressed & PAD_LEFT) c->key = (c->key & 0xfff0) + ((c->key - 1) & 15);
    if (pressed & PAD_RIGHT) c->key = (c->key & 0xfff0) + ((c->key + 1) & 15);
    if (pressed & PAD_UP && c->key >> 4) c->key -= KEYS;
    if (pressed & PAD_DOWN && !(c->key >> 4)) c->key += KEYS;
    if (pressed & PAD_OK) {
        if (c->key >= KEYS) { play_sound(5); return 0; }
        if (c->at < CODE_LETTERS) c->letters[c->at++] = digit_letter(c->key);
    }
    if (pressed & PAD_CANCEL) {
        if (c->key >= KEYS) { play_sound(SOUND_CANCEL); return -1; }
        if (c->at) { int last = c->at == CODE_LETTERS || c->letters[c->at] == ' '; c->at--; if (last) c->letters[c->at] = ' '; }
    }
    if (was_at != c->at || was_key != c->key) play_sound(SOUND_MOVE);
    return 1;
}
void pads_secret(void) {
    PadCode c; u8 code[CODE_LETTERS / 2]; s32 size;
    mem_fill(c.letters, ' ', sizeof c.letters);
    for (s32 i = 0; i < pad_code_size; i++) { c.letters[i * 2] = digit_letter(pad_code[i] >> 4); c.letters[i * 2 + 1] = digit_letter(pad_code[i] & 15); }
    c.at = pad_code_size * 2; c.key = 0;
    for (;;) {
        if (menu_loop(MENU_ONE, &c, (MenuStep)pad_code_step, (MenuDraw)pad_code_draw) < 0) return;
        size = code_read(code, c.letters);
        if (pad_code_check(code, size) == 0) break;
        if (dialog_2("CONFIRM", "Code Denied.", "Edit", "Discard", 1, -1) != 0) return;
    }
    dialog_1("CONFIRM", "Accepted.", "Ok", -1);
    pad_code_size = size; memory_copy(pad_code, code, size); pads_custom_start();
}
void pad_type_set(const PadType *t) { memory_copy((void *)&pad_types[t->b[0] >> 4], t, sizeof *t); }
/* The built-in description of one more kind, then the one from the code */
void pads_custom_start(void) {
    u8 packed[64]; s32 size = pad_code_size; u8 *room = (u8 *)video_room;
    pad_type_set(&pad_type_extra);
    if (pad_code_check(pad_code, size) != 0) return;
    packed[0] = 'R'; packed[1] = 'U'; packed[2] = 'N'; packed[3] = '0'; memory_copy(packed + 4, pad_code, size);
    run_unpack(room, packed);
    if (room[0] >> 4 != 4) pad_type_set((const PadType *)room);       /* never the ordinary controller */
}
