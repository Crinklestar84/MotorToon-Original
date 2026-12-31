/* PC, bonus games: the disc, the sound, the memory card and the controllers as their library has them, done by the main game's. */
#include "psx.h"
#include "pc.h"
/* the main game has functions of these names */
#define sounds_start game_sounds_start
#define voice_stop game_voice_stop
#define card_load game_card_load
#define card_format game_card_format
#define disc_search game_disc_search
#include "game.h"
#undef sounds_start
#undef voice_stop
#undef card_load
#undef card_format
#undef disc_search
#include "chip.h"
#include <stdio.h>
enum { DISC_FILES = 8 };
void host_fatal(const char *text);
u16 note_pitch(u16 sample_note, u16 note);

/* ---- the disc ---- */
typedef struct { u8 minute, second, sector, track; } DiscPlace;
s32 disc_do(s32 what, const u8 *value, u8 *answer); s32 disc_command(s32 what, const u8 *value, u8 *answer); s32 disc_answer(s32 how, u8 *answer);
s32 disc_sectors_read(s32 n, void *to, s32 mode); s32 disc_sectors_left(s32 how, u8 *answer); s32 disc_sector_take(void *to, s32 words);
void *disc_ready_call(void *f); void *disc_search(void *to, const char *path); s32 disc_start(void);
void bonus_disc_start(void) { disc_start(); }
s32 bonus_disc_ask(s32 what, const void *with, u8 *answer) { return disc_do(what, with, answer); }
s32 disc_order(s32 what, const void *with, u8 *answer) { return disc_command(what, with, answer); }
s32 disc_answer_wait(s32 how, u8 *answer) { return disc_answer(how, answer); }
s32 bonus_disc_read(s32 sectors, void *to, s32 how) { return disc_sectors_read(sectors, to, how); }
s32 disc_read_wait(s32 how, u8 *answer) { return disc_sectors_left(how, answer); }
void disc_get(void *to, s32 words) { disc_sector_take(to, words); }
void disc_when_ready(void *f) { disc_ready_call(f); }
void *disc_file_find(void *f, const char *name) { return disc_search(f, name); }
void disc_messages(s32 how) { (void)how; }
static int from_digits(u8 v) { return (v >> 4) * 10 + (v & 15); }
/* where each track begins; the first place tells where the disc ends. Returns the number of the last track */
s32 disc_contents(s32 which, DiscPlace *table) {
    u8 ask = 1, says[8]; int first, last; (void)which;
    if (!disc_do(0x13, 0, says)) return 0;
    first = from_digits(says[1]); last = from_digits(says[2]);
    for (int i = 0, track = 0; ; i++) {
        ask = (u8)(track / 10 << 4 | track % 10);
        if (!disc_do(0x14, &ask, says)) return 0;
        table[i].minute = says[1]; table[i].second = says[2]; table[i].sector = 0;
        track = track ? track + 1 : first;
        if (track > last) return i;
    }
}

/* ---- sound ---- */
enum { VOICES = 24, NO_SAMPLE = 0, NOISE = 255, ECHO = 4, FULL = 16383 };
s32 bank_open(const u8 *head, s16 bank); s32 bank_send(const u8 *samples, s16 bank); s32 bank_volume(s16 bank); s32 bank_sample_at(s16 bank, s16 sample);
const BankTone *bank_tone_at(s16 bank, s16 program, s16 tone); const BankProgram *bank_program_at(s16 bank, s16 program); void bank_library_start(void);
s16 bonus_bank_open(const u8 *head, s16 bank) { return (s16)bank_open(head, bank); }
s16 bonus_bank_send(const u8 *samples, s16 bank) { return (s16)bank_send(samples, bank); }
void sounds_start(void) { bank_library_start(); }
void sounds_finish(void) {}
void sounds_go(void) {}                                                       /* the music that would need these is never used: theirs comes from the disc */
void sounds_echo_kind(s32 how) { (void)how; }
void sounds_rate(s32 how) { EchoSettings e = {0}; int clear = (how & 0x8000) != 0; if (clear) how = -how; how &= 0xffff; if (how < 10) { e.changed = 1; e.kind = how | (clear ? 0x100 : 0); chip_echo_kind(&e); } }
void volume_main(s16 left, s16 right) { SoundLevels s = {0}; s.what = 3; s.left = (s16)(left * 129); s.right = (s16)(right * 129); sound_levels_set(&s); }
static s16 disc_level(s16 v) { return (s16)((v > 127 ? 127 : v) * 0x7fff / 127); }
void volume_disc(s8 from, s16 left, s16 right) {
    SoundLevels s = {0};
    if (from == 0) { s.what = 0xc0; s.cd_left = disc_level(left); s.cd_right = disc_level(right); }
    else if (from == 1) { s.what = 0xc00; s.plug_left = disc_level(left); s.plug_right = disc_level(right); }
    if (s.what) sound_levels_set(&s);
}
void disc_sound(s8 from, s8 what, s8 on) {
    SoundLevels s = {0};
    if (from == 0) { s.what = what ? 0x100 : 0x200; s.cd_mix = s.cd_reverb = (u8)on; } else if (from == 1) { s.what = what ? 0x1000 : 0x2000; s.plug_mix = s.plug_reverb = (u8)on; }
    if (s.what) sound_levels_set(&s);
}
/* 64: the middle; less: the right one is quieter, more: the left one */
static void panned(u32 *left, u32 *right, u32 pan) { if (pan < 64) *right = *right * pan / 63; else *left = *left * (127 - pan) / 63; }
void voice_play(s16 voice, s16 bank, s16 program, s16 tone, s16 note, s16 fine, s16 left, s16 right) {
    const BankProgram *p = bank_program_at(bank, program); const BankTone *t = bank_tone_at(bank, program, tone); VoiceSettings s; u32 l, r, volume, pan;
    if (voice < 0 || voice >= VOICES || !p || !t || t->sample == NO_SAMPLE || t->sample == NOISE) return;
    if (left == right) { volume = (u8)left; pan = 64; } else if (right < left) { volume = (u8)left; pan = (u8)((right << 6) / left); } else { volume = (u8)right; pan = (u8)(127 - (left << 6) / right); }
    l = r = (u32)((s32)(volume * (u32)bank_volume(bank) * 0x3fff) / 16129) * p->volume * t->volume / 16129;
    panned(&l, &r, t->pan); panned(&l, &r, p->pan); panned(&l, &r, pan);
    memset(&s, 0, sizeof s);
    s.which = 1u << voice; s.changed = 0x60093; s.at = (u32)bank_sample_at(bank, t->sample); s.envelope_1 = t->envelope_1; s.envelope_2 = t->envelope_2;
    s.pitch = note_pitch((u16)(t->middle << 8 | t->fine), (u16)((note & 255) << 8 | (fine & 255))); s.left = (s16)(l * l / FULL); s.right = (s16)(r * r / FULL);
    chip_voice_set(&s); chip_echo_voices((t->mode & ECHO) != 0, s.which); chip_keys(1, s.which);
}
void voice_stop(s16 voice) { if (voice >= 0 && voice < VOICES) chip_keys(0, 1u << voice); }

/* ---- controllers and memory cards: src/bios.c ---- */
static u32 *const pads_held = (u32 *)0x8000e000u;                                 /* in the part of the memory that is the system's */
void pad_start(s32 how) { (void)how; *pads_held = ~0u; interrupts_start(); system_call(0xb0, 0x15, 0x20000001, (u32)(size_t)pads_held, 0, 0); }
u32 pad_read(s32 which) { (void)which; system_call(0xb0, 0x16, 0, 0, 0, 0); return ~*pads_held; }
void pad_stop(void) { system_call(0xb0, 0x14, 0, 0, 0, 0); }
void pad_change_clear(s32 on) { (void)on; }
s32 card_info(s32 slot) { return card_ask(slot); }
s32 card_load(s32 slot) { return card_read_head(slot); }
s32 card_format(const char *name) { return device_format(name); }

/* ---- the program ---- */
void program_begin(void) {}
void system_get(s32 *events, s32 *tasks, s32 *stack) { *events = *tasks = *stack = 0; }
void system_set(s32 events, s32 tasks, s32 stack) { (void)events; (void)tasks; (void)stack; }
void program_go(const char *name, s32 count, const char **words) { (void)count; (void)words; game_go(name); }
s32 random_number(void) { return noise(); }
char *text_add(char *to, const char *more) { return strcat(to, more); }
char *text_copy(char *to, const char *from) { return strcpy(to, from); }
s32 text_length(const char *t) { return (s32)strlen(t); }
void model_strange(u32 kind) { char text[80]; snprintf(text, sizeof text, "A model has a kind of polygon nobody has seen: %x", (unsigned)kind); host_fatal(text); }
