/* The engines of the nearest vehicles. The player's own is among them: how it is seen by the camera gives the `listener`,
   which the sounds of engine_sounds.c follow. */
#include "game.h"
#include "callback.h"
#include "chip.h"
enum { WHOLE = 0x3fff, OTHERS = 0x4002, OWN = 0x4001, ENDS = -1, FREE = 0x8000, HORN_ON = 0x40000000, HORN_NEWS = (s32)0x80000000, FROM_OUTSIDE = 3, SOUND_SPEED = 340, HISTORY = 16 };
#define STEP(f, original) ((VoiceStep)KEEP(f, original))
#define CARS 8

/* ---- what each engine should sound like ---- */
void other_clear(OtherEngine *e) { e->car = -1; e->sample = 0; e->tone = e->doppler = e->echo = e->unk20 = e->unk24 = 0; }
static void horn_look(OtherEngine *e, s32 car) {
#ifdef GP_R
    (void)e; (void)car;                                                /* nobody has a horn */
#else
    if (e->horn & HORN_ON) { if (!cars[car].behind) e->horn = (e->horn & ~HORN_ON) | HORN_NEWS; }
    else if (cars[car].behind) e->horn = horn_samples[cars[car].type] | HORN_ON | HORN_NEWS;
#endif
}
/* sound of what comes nearer is higher */
static s32 doppler(OtherEngine *e, s32 car, s32 nearing) {
    s32 left;
    if (nearing == SOUND_SPEED) nearing--;
    left = SOUND_SPEED - nearing;
    e->doppler = SOUND_SPEED * 256 / left;
    e->tone = clamped((car_powers[car].slow >> 3) * e->doppler / 256 * e->scale / 256, 1, WHOLE);
    return SOUND_SPEED * 4096 / left;
}
/* -1024 left, 1024 right */
static s32 side_of(s32 x, s32 z) {
    s32 a;
    if (!x) return 0;
    a = (arctan2(z, x) * 0x145f2 >> 19) & 4095;
    return a < 2048 ? a - 1024 : 3072 - a;
}
static s32 near_volume(const OtherEngine *e, s32 far) { s32 v = e->volume * WHOLE / 4096; return v + (far - 5) * (4096 - v) / 31; }
void other_near(OtherEngine *e, const HeardCar *h, s32 x, s32 z) {
    s32 far = clamped(h->distance / 4096, 5, 36), pitch, side, volume;
    e->echo = echo_on;
    x = clamped(x, -25, 25); z = clamped(z, -25, 25);
    horn_look(e, h->car); pitch = doppler(e, h->car, -h->speed >> 12); side = side_of(x, z);
    if (!e->own) volume = near_volume(e, far);
    else {
        listener.echo = echo_on;
        if (shot_kind() != FROM_OUTSIDE) { volume = near_volume(e, far); listener.volume = (far * -103 + 515) / 31 + 307; listener.side = side; listener.pitch = pitch; }
        else { volume = 0; listener.volume = 192; listener.side = 0; listener.pitch = 4096; }
    }
    side += 1024;
    e->right = (s16)clamped(volume + side * -volume / 2048, 1, WHOLE); e->left = (s16)clamped(side * volume / 2048, 1, WHOLE);
}
void other_far(OtherEngine *e, const HeardCar *h, s32 x, s32 z) {
    s32 far = clamped(h->distance / 4096, 0, 144), pitch, side, volume = 0;
    e->echo = 1;
    x = clamped(x, -100, 100); z = clamped(z, -100, 100);
    horn_look(e, h->car); pitch = doppler(e, h->car, -h->speed / 4096); side = side_of(x, z);
    if (!e->own) { volume = (e->volume << 12) / 4096; volume += (far - 36) * -volume / 108; }
    else {
        listener.echo = 1;
        if (shot_kind() != FROM_OUTSIDE) { volume = (e->volume << 12) / 4096; listener.volume = 204; listener.side = side; listener.pitch = pitch; }
        else { listener.volume = 192; listener.side = 0; listener.pitch = 4096; }
    }
    side += 1024;
    e->right = (s16)clamped(volume + side * (1 - volume) / 2048, 1, WHOLE); e->left = (s16)clamped(side * (volume - 1) / 2048 + 1, 1, WHOLE);
}
void other_step(OtherEngine *e, const HeardCar *h) { if (h->distance < 0x19000) other_near(e, h, h->x, h->z); else other_far(e, h, h->x, h->z); }
void other_begin(OtherEngine *e, const HeardCar *h) {
    const OtherEngineType *t;
    if (h->car == -1) return;
    e->own = cars[h->car].player == 0; e->horn = 0;
    t = &other_engine_types[cars[h->car].type];
    e->scale = t->scale; e->volume = t->volume; e->sample = sample_of(sound_player, t->sample);
}

/* ---- which vehicle has which of the engines ---- */
static void others_clear(s32 count) {
    others_on = 0; other_count = count;
    for (s32 i = 0; i < count; i++) other_clear(&others[i]);
    for (int k = 0; k < HISTORY; k++) for (int i = 0; i < CARS; i++) car_powers[i].history[k] = (s16)(car_powers[i].slow = cars[i].dial_power);
    power_clock++;
}
void others_new(void) { others_there = sound_take(1); others = sound_take(3 * (s32)sizeof(OtherEngine)); others_clear(3); }
void others_begin(void) { others_clear(3); others_on = 1; }
void others_end(void) { others_on = 0; }
void others_delete(void) { if (others_there) sound_give(others_there); others_there = 0; }
void others_look(void) {
    s32 n, j;
    if (!others_on) return;
    for (int i = 0; i < CARS; i++) { s32 now = cars[i].dial_power; car_powers[i].history[power_clock & (HISTORY - 1)] = (s16)now; car_powers[i].slow += (now - car_powers[i].slow) >> 3; }
    power_clock++;
    n = (s32)heard_count - 1; if (n == 0 || n == 1) n++;
    for (s32 i = 0; i < n; i++) {
        other_of[i] = -1;
        for (j = 0; j < n; j++) if (others[j].car == heard[i].car) { other_step(&others[j], &heard[i]); other_of[i] = j; break; }
    }
    for (j = 0; j < n; j++) {
        s32 still = 0;
        for (s32 i = 0; i < n; i++) still |= heard[i].car == others[j].car;
        if (!still) others[j].car |= FREE;
    }
    for (s32 i = 0; i < n; i++) if (other_of[i] == -1)
        for (j = 0; j < n; j++) if (others[j].car & FREE) { other_of[i] = j; others[j].car = heard[i].car; other_begin(&others[j], &heard[i]); other_step(&others[j], &heard[i]); break; }
}
void others_step(void) { if (others_there) others_look(); }

/* ---- the sounds, steps as in engine_sounds.c ---- */
static s32 finish(Voice *v) { voice_off(v); return voice_end(v); }
static s32 child(Voice *v, VoiceStep step, s32 who) { return player_begin_child(sound_player, voice_number(v), step, who, v->importance); }
static void horn_follow(Voice *v) { voice_volumes(v, &v->parent->left); }
static void horn_pitch(Voice *v) { voice_pitch(v, clamped((v->parent->unk1c << 9) / 256, 1, WHOLE)); }
s32 other_horn(Voice *v) {
    Envelope e;
    if (v->time < 0) return v->time == ENDS ? -1 : voice_stop(v);
    if (v->time) { if (voice_over(v)) return finish(v); horn_follow(v); horn_pitch(v); voice_send(v); return 0; }
    voice_clear(v); voice_told_by(v, (VoiceTold)KEEP(voice_echo_told, 0x8005e89c)); voice_echo(v, echo_on);
    horn_follow(v); voice_sample(v, sample_of(sound_player, v->who & 0xff)); horn_pitch(v); voice_echo(v, 1);
    envelope_set(&e, 0, 0, 0, 8, 15);
    return voice_begin_sample(v, &e);
}
s32 other_engine(Voice *v, OtherEngine *e) {
    if (v->time < 0) return v->time == ENDS ? voice_stop(v) : voice_end(v);
    if (!v->time) { voice_glide_start(v, 0); voice_clear(v); return 0; }
    if (e->horn < 0) {
        s32 who = (s32)((u32)voice_number(v) << 16 | (e->horn & 0xff));
        e->horn &= 0x7fffffff;
        if (e->horn & HORN_ON) { if (e->own) child(v, STEP(horn, 0x80061e70), OWN); else child(v, STEP(other_horn, 0x80064f4c), who); }
        else if (e->own) child(v, STEP(horn_stop, 0x800620d8), OWN);
        else player_stop_who(sound_player, who);
    }
    voice_echo(v, e->echo); v->unk1c = e->doppler;
    if (e->sample) { if (voice_channel(v)) voice_off(v); voice_sample(v, e->sample); e->sample = 0; voice_begin_sample(v, &usual_envelope); }
    if (e->left || e->right) { voice_glide_to(v, &e->left); e->left = e->right = 0; }
    voice_glide(v);
    if (e->tone) { voice_pitch(v, e->tone); e->tone = 0; voice_send(v); }
    return 0;
}
s32 other_engine_1(Voice *v) { return other_engine(v, &others[0]); }
s32 other_engine_2(Voice *v) { return other_engine(v, &others[1]); }
s32 other_engine_3(Voice *v) { return other_engine(v, &others[2]); }
s32 other_engines_start(Voice *v) {
    if ((s32)heard_count > 0) child(v, STEP(other_engine_1, 0x80064a64), OTHERS);
    if ((s32)heard_count >= 2) child(v, STEP(other_engine_2, 0x80064a8c), OTHERS);
    if ((s32)heard_count >= 4) child(v, STEP(other_engine_3, 0x80064ab4), OTHERS);
    return -1;
}
/* a missile is fired: seven steps after the order, with a whistle when it is another's */
s32 whistle(Voice *v) {
    if (v->time < 0) return v->time == ENDS ? -1 : voice_stop(v);
    switch (v->time) {
    case 0: voice_clear(v); voice_volume(v, 0xccc); voice_sample(v, sample_of(sound_player, 26)); voice_note(v, 0); return voice_begin_sample(v, &usual_envelope);
    case 30: voice_volume(v, 0x666); return 0;
    case 60: return finish(v);
    }
    return 0;
}
static s32 fired(Voice *v, s32 sample) {
    if (v->time < 0) return v->time == ENDS ? -1 : voice_stop(v);
    if (!v->time) {
        s32 far = v->who & 0x8000;
        voice_clear(v); voice_sample(v, sample_of(sound_player, sample));
        voice_volume(v, far ? 0x3998 : WHOLE); voice_note(v, far ? 0x180 : 0);
        if (far) child(v, STEP(whistle, 0x80064bc0), OTHERS);
        return 0;
    }
    if (v->time == 7) return voice_begin_sample(v, &usual_envelope);
    return v->time > 7 && voice_over(v) ? finish(v) : 0;
}
s32 fired_1(Voice *v) { return fired(v, 50); }
s32 fired_2(Voice *v) { return fired(v, 48); }
