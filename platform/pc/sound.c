/* PC: the sound chip (src/spu.c) as the game's sound player wants it, and the banks of samples in its memory. */
#include "psx.h"
#include "pc.h"
#include "game.h"
#include "chip.h"
#include <math.h>
enum { CHIP = 0x1f801c00, LEVEL_LEFT = 0x180, LEVEL_RIGHT = 0x182, ECHO_LEFT = 0x184, ECHO_RIGHT = 0x186, KEYS_ON = 0x188, KEYS_OFF = 0x18c, BENDS = 0x190, NOISES = 0x194,
       ECHOES = 0x198, ECHO_AT = 0x1a2, SEND_AT = 0x1a6, CONTROL = 0x1aa, SEND_HOW = 0x1ac, DISC_LEFT = 0x1b0, DISC_RIGHT = 0x1b2, PLUG_LEFT = 0x1b4, PLUG_RIGHT = 0x1b6, ECHO_FIRST = 0x1c0,
       VOICES = 24, SEND = 4, MEMORY_FROM = 0x1010, MEMORY = 0x80000, CONTROL_ON = 0xc000, ECHO_ON = 0x80, SENDS = 0x20, HOWS = 0x30 };
static u16 get(u32 at) { return (u16)spu_read(CHIP + at); }
static void put(u32 at, s32 v) { spu_write(CHIP + at, (u16)v); }
static void put_all(u32 at, u32 voices) { put(at, (s32)voices); put(at + 2, (s32)(voices >> 16)); }
static u32 get_all(u32 at) { return get(at) | (u32)(get(at + 2) & 0xff) << 16; }
static void control(u32 bit, int on) { put(CONTROL, on ? get(CONTROL) | (s32)bit : get(CONTROL) & ~(s32)bit); }
static u32 keys_down; static u16 note_kept[VOICES];

/* ---- levels: a number, or a slide up or down, in eight ways ---- */
static s32 level(s32 v, s32 how) {
    if (how < 1 || how > 7) return v & 0x7fff;
    return (v > 127 ? 127 : v < 0 ? 0 : v) | (0x7000 + how * 0x1000);
}
void sound_levels_set(const SoundLevels *s) {
    u32 w = s->what ? s->what : ~0u;
    if (w & 1) put(LEVEL_LEFT, level(s->left, w & 4 ? s->left_how : 0));
    if (w & 2) put(LEVEL_RIGHT, level(s->right, w & 8 ? s->right_how : 0));
    if (w & 0x40) put(DISC_LEFT, s->cd_left);
    if (w & 0x80) put(DISC_RIGHT, s->cd_right);
    if (w & 0x100) control(4, s->cd_reverb);
    if (w & 0x200) control(1, s->cd_mix);
    if (w & 0x400) put(PLUG_LEFT, s->plug_left);
    if (w & 0x800) put(PLUG_RIGHT, s->plug_right);
    if (w & 0x1000) control(8, s->plug_reverb);
    if (w & 0x2000) control(2, s->plug_mix);
}

/* ---- voices ---- */
void chip_keys(s32 on, u32 voices) { if (on) { put_all(KEYS_ON, voices & 0xffffff); keys_down |= voices; } else { put_all(KEYS_OFF, voices & 0xffffff); keys_down &= ~voices; } }
void chip_key_states(u8 *states) { for (u32 i = 0; i < VOICES; i++) { int still = get(i * 16 + 12) != 0; states[i] = keys_down >> i & 1 ? still ? 1 : 3 : still ? 2 : 0; } }
s32 chip_echo_voices(s32 on, u32 voices) { u32 now = get_all(ECHOES); now = on ? now | voices : now & ~voices; put_all(ECHOES, now & 0xffffff); return (s32)get_all(ECHOES); }
/* notes: the upper byte is a half tone, the lower one 128ths of it. 4096: as the sample was made */
u16 note_pitch(u16 sample_note, u16 note) {
    s32 part = ((note & 0xff) + (sample_note & 0xff)) >> 3, half = (note >> 8) - (sample_note >> 8) + 60 + (part >> 4), eighth = half / 12 - 5;
    s32 v = (s32)(4096 * pow(2, (half % 12 * 16 + (part & 15)) / 192.0));
    return (u16)(eighth > 0 ? v << eighth : v >> -eighth);
}
static s32 most(s32 v, s32 limit) { return v >= limit ? limit - 1 : v; }
static void bits_put(u32 at, u32 keep, s32 v) { put(at, (s32)((get(at) & keep) | (u32)v)); }
void chip_voice_set(VoiceSettings *s) {
    u32 w = s->changed ? s->changed : ~0u;
    for (u32 i = 0; i < VOICES; i++) {
        u32 at = i * 16;
        if (!(s->which >> i & 1)) continue;
        if (w & 0x10) put(at + 4, s->pitch);
        if (w & 0x40) note_kept[i] = s->sample_note;
        if (w & 0x20) put(at + 4, note_pitch(note_kept[i], s->note));
        if (w & 0x80) put(at + 6, (s32)((s->at + 7) >> 3));
        if (w & 0x800) bits_put(at + 8, 0xff, (most(s->envelope.attack, 128) | (w & 0x100 && s->attack_how == 5 ? 128 : 0)) << 8);
        if (w & 0x1000) bits_put(at + 8, 0xff0f, most(s->envelope.decay, 16) << 4);
        if (w & 0x8000) bits_put(at + 8, 0xfff0, most(s->envelope.level, 16));
        if (w & 0x2000) {
            s32 how = !(w & 0x200) || s->sustain_how == 1 ? 0 : s->sustain_how == 5 ? 0x200 : s->sustain_how == 7 ? 0x300 : 0x100;
            bits_put(at + 10, 0x3f, (most(s->envelope.sustain, 128) | how) << 6);
        }
        if (w & 0x4000) bits_put(at + 10, 0xffc0, most(s->envelope.release, 32) | (w & 0x400 && s->release_how == 7 ? 32 : 0));
        if (w & 0x20000) put(at + 8, s->envelope_1);
        if (w & 0x40000) put(at + 10, s->envelope_2);
        if (w & 0x10000) put(at + 14, (s32)((s->again_at + 7) >> 3));
        if (w & 1) put(at, level(s->left, w & 4 ? s->left_how : 0));
        if (w & 2) put(at + 2, level(s->right, w & 8 ? s->right_how : 0));
    }
}

/* ---- the chip's memory: parts_used in order, each used or not. The last one reaches up to where the echo begins ---- */
enum { PIECES = 34 };
static struct { u32 at, size; int used; } part_of[PIECES]; static int parts_used;
static int echo_kept; static u32 echo_from = 0xfffe;                             /* in eights */
static void memory_reset(void) { parts_used = 1; part_of[0].at = MEMORY_FROM; part_of[0].size = MEMORY - MEMORY_FROM; part_of[0].used = 0; }
static void piece_remove(int i) { memmove(&part_of[i], &part_of[i + 1], sizeof *part_of * (size_t)(--parts_used - i)); }
static s32 memory_take(u32 size) {
    u32 kept = echo_kept ? (0x10000 - echo_from) * 8 : 0;
    size = (size + 7) & ~7u;
    for (int i = 0; i < parts_used; i++) {
        u32 has = part_of[i].size - (i == parts_used - 1 ? kept : 0);
        if (part_of[i].used || has > MEMORY || has < size) continue;
        if (part_of[i].size > size && parts_used < PIECES) {
            memmove(&part_of[i + 1], &part_of[i], sizeof *part_of * (size_t)(parts_used++ - i));
            part_of[i + 1].at += size; part_of[i + 1].size -= size; part_of[i].size = size;
        }
        part_of[i].used = 1;
        return (s32)part_of[i].at;
    }
    return -1;
}
static void memory_give(u32 at) {
    for (int i = 0; i < parts_used; i++) if (part_of[i].at == at && part_of[i].used) {
        part_of[i].used = 0;
        if (i + 1 < parts_used && !part_of[i + 1].used) { part_of[i].size += part_of[i + 1].size; piece_remove(i + 1); }
        if (i && !part_of[i - 1].used) { part_of[i - 1].size += part_of[i].size; piece_remove(i); }
        return;
    }
}
static int memory_used_from(u32 at) { for (int i = 0; i < parts_used; i++) if (part_of[i].used && part_of[i].at + part_of[i].size > at) return 1; return 0; }

/* ---- the echo: ten kinds, each a room that has its own 32 numbers. They come with the game: found in its program by how they begin ---- */
enum { KINDS = 10, ONE_ECHO = 7, DELAY = 8 };
static struct { u32 which; u16 v[32]; } echo_rooms[KINDS]; static u16 echo_places[KINDS]; static s32 echo_sort, echo_l, echo_r;
static void echo_find(void) {
    static const u32 first[4] = {0xfffe, 0xfb28, 0xfc18, 0xf6f8};
    for (u32 a = 0x80010000u; a < 0x80120000u; a += 4) if (!memcmp((void *)a, first, sizeof first)) {
        for (int i = 0; i < KINDS; i++) echo_places[i] = (u16)rd32(a + (u32)i * 4);
        memcpy(echo_rooms, (void *)(a + 0x50), sizeof echo_rooms); return;
    }
}
static void echo_write(int kind) { for (u32 i = 0; i < 32; i++) put(ECHO_FIRST + i * 2, echo_rooms[kind].v[i]); }
void chip_echo_kind(EchoSettings *e) {
    u32 w = e->changed ? e->changed : ~0u; int is_new = 0, was_on;
    if (w & 1) {
        s32 kind = e->kind & ~0x100;
        if (kind < 0 || kind >= KINDS || memory_used_from(echo_places[kind] * 8u)) return;
        echo_sort = kind; echo_from = echo_places[kind]; is_new = 1;
    }
    if ((echo_sort == ONE_ECHO || echo_sort == DELAY) && w & 0x18) {
        u16 *v = echo_rooms[echo_sort].v; static u16 kept[32]; memcpy(kept, v, sizeof kept);
        if (w & 8) { s32 far_ = (e->delay << 12) / 127; v[10] = (u16)((e->delay << 13) / 127 - v[0]); v[11] = (u16)(far_ - v[1]); v[12] = (u16)(far_ + v[13]); v[16] = (u16)(far_ + v[17]); v[26] = (u16)(far_ + v[28]); v[27] = (u16)(far_ + v[29]); }
        if (w & 0x10) v[7] = (u16)(e->feedback * 0x8100 / 127);
        echo_write(echo_sort); memcpy(v, kept, sizeof kept);
    } else if (is_new) echo_write(echo_sort);
    if (is_new) {
        was_on = get(CONTROL) & ECHO_ON; control(ECHO_ON, 0);
        echo_l = echo_r = 0; put(ECHO_LEFT, 0); put(ECHO_RIGHT, 0);
        if (e->kind & 0x100 && w & 1) { put(SEND_AT, (s32)echo_from); for (u32 i = echo_from * 4; i < MEMORY / 2; i++) spu_write(CHIP + 0x1a8, 0); }
        put(ECHO_AT, (s32)echo_from); if (was_on) control(ECHO_ON, 1);
    } else chip_echo_depth(e);
}
void chip_echo_depth(EchoSettings *e) {
    u32 w = e->changed ? e->changed : ~0u;
    if (w & 2) { echo_l = e->left; put(ECHO_LEFT, e->left); }
    if (w & 4) { echo_r = e->right; put(ECHO_RIGHT, e->right); }
}
/* keeps the room the echo needs free of samples */
s32 chip_echo(s32 on) { echo_kept = on && !memory_used_from(echo_from * 8); return echo_kept; }
/* whether the echo is heard. The name is the original's: it said so only of transfers */
s32 chip_transfer_wait(s32 how) {
    static s32 on;
    if (how == 0 || how == 1) { on = how == 1 && (echo_kept || !memory_used_from(echo_from * 8)); control(ECHO_ON, on); }
    return on;
}

/* ---- banks: a head with programs, each of up to 16 tones, and the sizes of the samples; and the samples ---- */
enum { BANKS = 16, CLOSED = 0, OPEN = 1, WAITS = 2, PROGRAMS = 128, TONES = 16, SAMPLES = 256 };
typedef struct { u32 mark, version, number, size; u16 unk10, programs, tones, samples; u8 volume, pan, unk1a, unk1b; u32 unk1c; } BankHead;
static struct { u8 state; BankHead *head; BankProgram *program; BankTone *tone; u32 at, size; } banks[BANKS];
s32 bank_open_at(const u8 *head, s16 bank, s32 at, int place_given) {
    BankHead *h = (BankHead *)head; u32 sizes[SAMPLES], size = 0, n = 0; const u16 *table; u16 *places;
    if (bank == -1) { bank = 0; while (bank < BANKS && banks[bank].state) bank++; }
    if (bank < 0 || bank >= BANKS || banks[bank].state || h->mark >> 8 != 0x564142 || h->programs > PROGRAMS) return -1;
    banks[bank].head = h; banks[bank].program = (BankProgram *)(h + 1); banks[bank].tone = (BankTone *)(banks[bank].program + PROGRAMS);
    for (int i = 0; i < PROGRAMS; i++) { banks[bank].program[i].unk8[0] = (s32)n; if (banks[bank].program[i].tones) n++; }
    table = (const u16 *)(banks[bank].tone + h->programs * TONES);
    for (u32 i = 0; i < SAMPLES; i++) { sizes[i] = i <= h->samples ? table[i] * (h->version < 5 ? 4u : 8u) : 0; size += sizes[i]; }
    if (!place_given) at = memory_take(size);
    if (at < 0 || (u32)at + size > MEMORY) return -1;
    banks[bank].at = (u32)at; banks[bank].size = size; banks[bank].state = WAITS;
    places = 0; n = (u32)at;                                      /* where each sample is, in eights: two in each program */
    for (u32 i = 0; i <= h->samples; i++) { n += sizes[i]; places = (u16 *)&banks[bank].program[i / 2].unk8[1]; places[i & 1] = (u16)(n >> 3); }
    return bank;
}
s32 bank_open(const u8 *head, s16 bank) { return bank_open_at(head, bank, 0, 0); }
s32 bank_send(const u8 *samples, s16 bank) {
    if (bank < 0 || bank >= BANKS || banks[bank].state != WAITS) return -1;
    while (transfer_runs(SEND)) pass(100);
    put(SEND_AT, (s32)(banks[bank].at >> 3)); put(CONTROL, (get(CONTROL) & ~HOWS) | SENDS);
    transfer_start(SEND, samples, (banks[bank].size + 63) / 64 << 16 | 16, 0x01000201);
    banks[bank].state = OPEN;
    return bank;
}
s16 bank_sent(s16 how) { while (how == 1 && transfer_runs(SEND)) pass(1000); return !transfer_runs(SEND); }
void bank_close(s16 bank) { if (bank >= 0 && bank < BANKS && banks[bank].state == OPEN) { memory_give(banks[bank].at); banks[bank].state = CLOSED; } }
static int bank_has(s16 bank, s16 program) { return bank >= 0 && bank < BANKS && banks[bank].state == OPEN && program >= 0 && program < PROGRAMS; }
s32 bank_program(s16 bank, s16 program, BankProgram *to) {
    if (!bank_has(bank, program)) return -1;
    const BankProgram *p = &banks[bank].program[program];
    to->tones = p->tones; to->volume = p->volume; to->priority = p->priority; to->mode = p->mode; to->pan = p->pan; to->kind = p->kind;
    return 0;
}
const BankTone *bank_tone_at(s16 bank, s16 program, s16 tone) { return bank_has(bank, program) ? &banks[bank].tone[(u8)banks[bank].program[program].unk8[0] * TONES + tone] : 0; }
const BankProgram *bank_program_at(s16 bank, s16 program) { return bank_has(bank, program) ? &banks[bank].program[program] : 0; }
s32 bank_volume(s16 bank) { return banks[bank].head->volume; }
s32 bank_tone(s16 bank, s16 program, s16 tone, BankTone *to) {
    const BankTone *t = bank_tone_at(bank, program, tone);
    if (!t) return -1;
    memcpy(to, t, 8); to->envelope_1 = t->envelope_1; to->envelope_2 = t->envelope_2; to->program = t->program; to->sample = t->sample;
    return 0;
}
s32 bank_sample_at(s16 bank, s16 sample) {
    if (!bank_has(bank, 0)) return -1;
    const u16 *places = (const u16 *)&banks[bank].program[(sample - 1) / 2].unk8[1];
    return places[sample & 1 ? 0 : 1] * 8;
}

/* ---- start and end ---- */
void bank_library_start(void) {
    interrupts_start(); echo_find();
    put(CONTROL, 0); put(SEND_HOW, 4);
    for (u32 a = LEVEL_LEFT; a <= ECHO_RIGHT; a += 2) put(a, 0);
    put_all(KEYS_OFF, ~0u); put_all(ECHOES, 0); put_all(BENDS, 0); put_all(NOISES, 0);
    for (u32 a = DISC_LEFT; a <= PLUG_RIGHT; a += 2) put(a, 0);
    put(CONTROL, CONTROL_ON);
    for (u32 i = 0; i < VOICES; i++) { put(i * 16, 0); put(i * 16 + 2, 0); put(i * 16 + 4, 0x1000); put(i * 16 + 6, 0x200); put(i * 16 + 8, 0x80ff); put(i * 16 + 10, 0x4000); put(i * 16 + 12, 0); }
    put(LEVEL_LEFT, 0x3fff); put(LEVEL_RIGHT, 0x3fff);
    memset(banks, 0, sizeof banks); memory_reset(); keys_down = 0; echo_from = 0xfffe; echo_kept = 0;
    put(ECHO_AT, (s32)echo_from);
}
/* the original's library could play music by itself: no use is made of that */
void sound_transfer_set(s32 size) { (void)size; }
void bank_library_begin(void) {}
void bank_library_quiet(void) { transfer_call(SEND, 0); }
void bank_library_end(void) {}
u16 sample_none_at(void) { return 0; }
void picture_time_note(void) {}
void sound_reset(void) { memset(banks, 0, sizeof banks); memory_reset(); keys_down = 0; }
