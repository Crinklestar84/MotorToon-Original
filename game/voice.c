/* The 24 voices of the sound chip, and the sounds that play on them. A sound is a small program: its step is called once
   for every picture, with its age in `time`, and answers -1 when it is over. */
#include "game.h"
#include "callback.h"
#include "chip.h"
enum { VOICES = 24, LOUDEST = 0x7fff, MIDDLE_NOTE = 0x3c00, OCTAVE = 0xc00 };
enum { SILENT = 0, SOUNDS = 1, LETS_GO = 2 };                                           /* what the chip says of a voice */
enum { SET_VOLUME = 3, SET_PITCH = 0x10, SET_NOTE = 0x20, SET_SAMPLE_NOTE = 0x40, SET_ALL = 0xf883, SET_KINDS = 0x70c };

/* ---- keys pressed and let go, collected for one picture ---- */
void keys_send(void) {
    if (keys_off_wanted) { chip_keys(0, keys_off_wanted); keys_off_wanted = 0; short_wait(0x3a4); }
    if (keys_on_wanted) { chip_keys(1, keys_on_wanted); keys_on_wanted = 0; }
}
void keys_look(void) { chip_key_states(key_states); keys_off_wanted = keys_on_wanted = 0; }
void echo_voices_none(void) { echo_voices = 0; }
void echo_voices_same(void) { echo_off_wanted = echo_on_wanted = 0; }
void echo_voices_send(void) {
    u32 off = echo_off_wanted, on = echo_on_wanted;
    echo_voices &= ~off;
    if (off) { chip_echo_voices(0, off); short_wait(0x3a4); }
    if (off | on) { echo_voices |= on; chip_echo_voices(1, echo_voices); }
    echo_off_wanted = echo_on_wanted = 0;
}
u32 echo_voice(s32 on, u32 voice) { if (on) echo_on_wanted |= voice; else echo_off_wanted |= voice; return echo_on_wanted; }
static void key_note(u32 voice, u8 state) { for (int i = 0; i < VOICES; i++) if (voice >> i & 1) { key_states[i] = state; return; } }
s32 key_state(u32 voice) { for (int i = 0; i < VOICES; i++) if (voice >> i & 1) return key_states[i]; return -1; }
void key_off(u32 voice) { keys_off_wanted |= voice; key_note(voice, LETS_GO); }
void key_on(u32 voice) { keys_on_wanted |= voice; key_note(voice, SOUNDS); }
void voice_begin(VoiceSettings *s) { chip_voice_set(s); key_on(s->which); }
/* a silent voice, else one that is fading out; the last ones first */
u32 voice_free(void) {
    for (int i = VOICES - 1; i >= 0; i--) if (key_states[i] == SILENT) return 1u << i;
    for (int i = VOICES - 1; i >= 0; i--) if (key_states[i] == LETS_GO) return 1u << i;
    return 0;
}

/* ---- one sound ---- */
void voices_kinds_set(void) {
    VoiceSettings s;
    mem_fill(&s, 0, sizeof s);
    s.which = 0xffffff; s.changed = SET_KINDS;
    s.left_how = s.right_how = 1; s.attack_how = s.sustain_how = 1; s.release_how = 3;
    chip_voice_set(&s);
}
void envelope_set(Envelope *e, s32 attack, s32 decay, s32 sustain, s32 release, s32 level) {
    e->attack = (u16)attack; e->decay = (u16)decay; e->sustain = (u16)sustain; e->release = (u16)release; e->level = (u16)level;
}
Voice *voice_new(Voice *v) {
    v->step = 0; v->told = 0;
    v->set.left_how = v->set.right_how = 1; v->set.attack_how = v->set.sustain_how = 1; v->set.release_how = 3;
    v->channel = 0;
    voices_kinds_set();
    envelope_set(&usual_envelope, 0, 15, 0, 3, 15);
    return v;
}
void voice_clear(Voice *v) {
    v->left = v->right = v->set.left = v->set.right = LOUDEST;
    v->sample = 0; v->channel = 0; v->echo = 0;
    v->set.changed = SET_NOTE; v->set.note = MIDDLE_NOTE; v->note = MIDDLE_NOTE;
}
s32 voice_off(Voice *v) { key_off(v->channel); v->channel = 0; v->set.changed |= SET_NOTE; return 0; }
s32 voice_let_go(Voice *v) { key_off(v->channel); v->channel = 0; return 0; }
s32 voice_stop(Voice *v) { if (v->channel) voice_off(v); return 0; }
s32 voice_begin_sample(Voice *v, const Envelope *e) {
    v->channel = voice_free();
    if (!v->channel) return -1;
    echo_voice(v->echo != 0, v->channel);
    v->set.changed |= SET_ALL; v->set.which = v->channel; v->set.at = v->sample ? v->sample->at * 8u : sample_none_at() * 8u;     /* the engines begin silent, before they have a sample */
    v->set.envelope = *e;
    voice_begin(&v->set);
    v->set.changed = 0;
    return 0;
}
s32 voice_note(Voice *v, s32 up) { v->note = up + MIDDLE_NOTE; v->set.note = (u16)v->note; v->set.changed |= SET_NOTE; return 0; }
s32 voice_pitch(Voice *v, s32 pitch) { v->note = pitch; v->set.pitch = (u16)pitch; v->set.changed |= SET_PITCH; return 0; }
static void volume_mix(Voice *v) {
    v->set.left = (s16)(v->left * sound_level / 256); v->set.right = (s16)(v->right * sound_level / 256);
    v->set.changed |= SET_VOLUME;
}
s32 voice_sides(Voice *v, s32 left, s32 right) { v->left = (s16)left; v->right = (s16)right; volume_mix(v); return 0; }
s32 voice_volumes(Voice *v, const s16 *both) { return voice_sides(v, both[0], both[1]); }
s32 voice_volume(Voice *v, s32 volume) { return voice_sides(v, volume, volume); }
void voice_sample(Voice *v, const SoundSample *s) { v->sample = s; v->set.changed |= SET_SAMPLE_NOTE; v->set.sample_note = (u16)s->note; }
void voice_echo(Voice *v, s32 on) { v->echo = on; if (v->channel) echo_voice(on != 0, v->channel); }
void voice_send(Voice *v) { if (v->set.changed) { v->set.which = v->channel; chip_voice_set(&v->set); v->set.changed = 0; } }
void voice_level_changed(Voice *v) { if (v->channel) { volume_mix(v); voice_send(v); } }
s32 voice_over(const Voice *v) { return key_state(v->channel) != SOUNDS; }
u32 voice_channel(const Voice *v) { return v->channel; }
/* a volume that moves a quarter of the way at each step */
s32 voice_glide_to(Voice *v, const s16 *both) { v->want_left = both[0]; v->want_right = both[1]; return 0; }
s32 voice_glide_start(Voice *v, s32 volume) { voice_volume(v, volume); v->now_left = v->now_right = v->want_left = v->want_right = (s16)volume; return 0; }
s32 voice_glide(Voice *v) {
    v->now_left = (s16)(v->now_left + ((v->want_left - v->now_left) >> 2)); v->now_right = (s16)(v->now_right + ((v->want_right - v->now_right) >> 2));
    voice_volumes(v, &v->now_left); voice_send(v);
    return 0;
}

/* ---- its place among the others ---- */
enum { ENDS = -1, CUT_OFF = -2 };
s32 voice_end(Voice *v) { v->time = ENDS; return call_voice(v->step, v); }
s32 voice_cut(Voice *v) { v->time = CUT_OFF; return call_voice(v->step, v); }
void voice_give(Voice *v, s32 number, VoiceStep step, s32 who, s32 importance) {
    v->parent = 0; v->time = 0; v->told = 0; v->step = step; v->number = (s16)number; v->who = who; v->importance = (s16)importance;
}
void voice_give_child(Voice *v, s32 number, VoiceStep step, s32 who, s32 importance, Voice *parent) {
    v->time = 0; v->told = 0; v->step = step; v->number = (s16)number; v->who = who; v->parent = parent; v->importance = (s16)importance;
}
void voice_told_by(Voice *v, VoiceTold told) { v->told = told; }
void voice_child(Voice *v, Voice *child) { v->child = child; }
s32 voice_number(const Voice *v) { return v->number; }

/* ---- all of them ---- */
/* an idle one, else the first that matters less, which is cut off */
s32 player_place(SoundPlayer *p, s32 importance) {
    for (int i = 0; i < VOICES; i++) if (!p->voice[i]->step) return i;
    for (int i = 0; i < VOICES; i++) if (p->voice[i]->importance < importance + p->more) { voice_cut(p->voice[i]); p->voice[i]->step = 0; return i; }
    return -1;
}
void player_scripts(SoundPlayer *p, u32 *scripts) {
    p->script_count = 0;
    if (!scripts) return;
    p->scripts = scripts;
    while (scripts[p->script_count]) p->script_count++;
}
void player_is(void *unused, SoundPlayer *p) { (void)unused; player_in_use = p; }
SoundPlayer *player_new(SoundPlayer *p) {
    if (!p && !(p = sound_take(sizeof *p))) return 0;
    for (int i = 0; i < VOICES; i++) { Voice *v = sound_take(sizeof *v); p->voice[i] = v ? voice_new(v) : 0; }
    player_is(p->voice[0], p); player_scripts(p, 0); p->more = 0;
    return p;
}
void player_delete(SoundPlayer *p, s32 how) {
    if (!p) return;
    for (int i = 0; i < VOICES; i++) if (p->voice[i]) { voice_stop(p->voice[i]); sound_give(p->voice[i]); }
    if (how & 1) sound_give(p);
}
s32 player_stop_who(SoundPlayer *p, s32 who) {
    for (int i = 0; i < VOICES; i++) if (p->voice[i]->step && p->voice[i]->who == who) { voice_cut(p->voice[i]); p->voice[i]->step = 0; }
    return 0;
}
s32 player_stop_all(SoundPlayer *p) {
    short_wait(0x45f); keys_send(); keys_look();
    for (int i = 0; i < VOICES; i++) if (p->voice[i]->step) { voice_cut(p->voice[i]); p->voice[i]->step = 0; }
    short_wait(0x45f); keys_send(); keys_look();
    return 0;
}
s32 player_begin(SoundPlayer *p, VoiceStep step, s32 who, s32 importance) {
    s32 n = player_place(p, importance);
    if (n != -1) voice_give(p->voice[n], n, step, who, importance);
    return n;
}
s32 player_begin_child(SoundPlayer *p, s32 parent, VoiceStep step, s32 who, s32 importance) {
    s32 n = player_place(p, importance);
    if (n != -1) { voice_give_child(p->voice[n], n, step, who, importance, p->voice[parent]); voice_child(p->voice[parent], p->voice[n]); }
    return n;
}
s32 player_begin_sample(SoundPlayer *p, const SoundSample *sample, VoiceStep step, const s16 *volumes, s32 who, s32 importance) {
    s32 n = player_begin(p, step, who, importance);
    if (n != -1) { voice_clear(p->voice[n]); voice_sample(p->voice[n], sample); voice_volumes(p->voice[n], volumes); }
    return n;
}
s32 player_tell(SoundPlayer *p, s32 who, s32 mask, s32 what) {
    for (int i = 0; i < VOICES; i++) { Voice *v = p->voice[i]; if (v->step && (v->who & mask) == who && v->told) call_voice_told(v->told, v, what); }
    return 0;
}
void player_step(SoundPlayer *p) {
    for (int i = 0; i < VOICES; i++) if (p->voice[i]->step) { if (call_voice(p->voice[i]->step, p->voice[i]) == -1) p->voice[i]->step = 0; else p->voice[i]->time++; }
}
void player_level_changed(SoundPlayer *p) { for (int i = 0; i < VOICES; i++) if (p->voice[i]->step) voice_level_changed(p->voice[i]); }

/* ---- the samples of the loaded sets ---- */
void samples_none(SoundPlayer *p) { p->samples = 0; p->sample[0].number = (s32)0xffff0000; p->sample[0].at = 0xffff; p->sample[0].pitch = 0; }
s32 sample_add(SoundPlayer *p, const SoundSample *s) { p->sample[p->samples++] = *s; return 0; }
SoundSample *sample_of(SoundPlayer *p, s32 n) { return &p->sample[n]; }
/* how fast to play a sample to have a note: 4096 for the one it was made at */
s32 note_speed(s32 note, s32 unused) {
    s32 up = note - MIDDLE_NOTE, octaves = 0;
    (void)unused;
    if (up < 0) { while (up < -OCTAVE) { up += OCTAVE; octaves++; } return (4096 >> octaves) * note_steps[12 + up / 256] / note_steps[12]; }
    while (up > OCTAVE) { up -= OCTAVE; octaves++; }
    return (4096 << octaves) * note_steps[up / 256] / note_steps[0];
}
void samples_of_bank(SoundPlayer *p, s32 most, s32 bank) {
    for (int i = 0; i < most; i++) {
        BankProgram g; BankTone t; SoundSample s = { 0 };
        bank_program((s16)bank, (s16)i, &g);
        if (!g.tones) continue;
        bank_tone((s16)bank, (s16)i, 0, &t);
        s.number = i & 0xffff; s.at = bank_sample_at((s16)bank, t.sample) >> 3;
        s.note = (t.middle << 8) + (t.fine << 8) / 100; s.pitch = note_speed(s.note, 0x1000);
        sample_add(p, &s);
    }
}
