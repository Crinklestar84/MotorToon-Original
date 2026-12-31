/* The sounds of the player's own vehicle. Each function is the step of a sound, see voice.c. */
#include "game.h"
#include "callback.h"
#include "chip.h"
enum { ENDS = -1, OWN = 0x4001, WHOLE = 0x3fff, NO_NOTE_CHANGE = 4096, SLIDING = TIME(30), TOP_SPEED = 350 };
#define STEP(f, original) ((VoiceStep)KEEP(f, original))
s32 clamped(s32 v, s32 least, s32 most) { return v < least ? least : v > most ? most : v; }

/* ---- shared by the steps ---- */
void voice_echo_told(Voice *v, s32 on) { voice_echo(v, on & 1); }
static s32 over(Voice *v) { return v->time == ENDS ? -1 : voice_stop(v); }              /* time -1: ended, -2: cut off */
static s32 finish(Voice *v) { voice_let_go(v); return voice_end(v); }
static s32 loud(s32 percent) { return listener.volume * percent * WHOLE / 100 / 256; }
static s32 higher(void) { return (listener.pitch - NO_NOTE_CHANGE) >> 1; }
static void ready(Voice *v) { voice_clear(v); voice_told_by(v, (VoiceTold)KEEP(voice_echo_told, 0x8005e89c)); voice_echo(v, echo_on); }
static void sample_set(Voice *v, s32 n) { voice_sample(v, sample_of(sound_player, n)); }
static s32 begin(Voice *v) { return voice_begin_sample(v, &usual_envelope); }
static s32 begin_fading(Voice *v, s32 attack, s32 release) { Envelope e; envelope_set(&e, attack, 0, 0, release, 15); return voice_begin_sample(v, &e); }
static s32 child(Voice *v, VoiceStep step, s32 importance) { return player_begin_child(sound_player, voice_number(v), step, OWN, importance); }
static void order(s32 what, s32 volume) { sound_order.how = 16; sound_order.volume = volume; sound_order.what = what; sound_order_send(&sound_order); }

/* ---- bumps, gears, throttle, horn ---- */
static void bump_volume(Voice *v, s32 strength, s32 least) {
    s32 low = loud(least), all = low + strength * (loud(100) - low) / 0x64000; s16 both[2];
    both[0] = (s16)(hit_side > 0 ? all >> 1 : all); both[1] = (s16)(hit_side < 0 ? all >> 1 : all);
    voice_volumes(v, both);
}
s32 bump_second(Voice *v) {
    s32 strength;
    if (v->time < 0) return over(v);
    if (v->time) return voice_over(v) ? finish(v) : 0;
    ready(v); sample_set(v, 68);
    strength = clamped(hit_strength, 0, 0x64000); bump_volume(v, strength, 80);
    voice_note(v, higher() + strength * 0xc00 / 0x64000);
    return begin(v);
}
s32 bump_first(Voice *v) {
    s32 strength;
    if (v->time < 0) return over(v);
    if (v->time) return voice_over(v) ? finish(v) : 0;
    ready(v); child(v, STEP(bump_second, 0x8005ea20), 8); sample_set(v, 67);
    strength = clamped(hit_strength, 0, 0x64000); bump_volume(v, strength, 90);
    voice_note(v, higher() + strength * 0xf00 / 0x64000 - 0x300);
    return begin(v);
}
#ifdef GP_R
enum { NOTE_SHUT = 0xc00 };
#define OPENS_LOUD 30
#define SHUTS_LOUD 10
#else
enum { NOTE_SHUT = 0 };
#define OPENS_LOUD engine_sound_set->burst_volume
#define SHUTS_LOUD engine_sound_set->burst_volume
#endif
s32 throttle_opens(Voice *v) {
    if (v->time < 0) return over(v);
    if (!v->time) { ready(v); voice_volume(v, loud(OPENS_LOUD)); voice_note(v, higher()); sample_set(v, 104); return begin_fading(v, 0, 5); }
    return voice_over(v) || own_engine->throttle < 0x800 ? finish(v) : 0;
}
s32 throttle_shuts(Voice *v) {
    if (v->time < 0) return over(v);
    if (!v->time) { ready(v); voice_volume(v, loud(SHUTS_LOUD)); voice_note(v, higher() + NOTE_SHUT); sample_set(v, 114); return begin_fading(v, 0, 10); }
    return voice_over(v) || own_engine->throttle >= 0x800 ? finish(v) : 0;
}
s32 horn(Voice *v) {
    if (v->time < 0) return over(v);
    if (!v->time) {
        horn_on = 1; ready(v); voice_volume(v, loud(80)); sample_set(v, horn_samples[sound_set_now]);
        voice_pitch(v, listener.pitch * 512 / 4096);
        return begin_fading(v, 0, 8);
    }
    if (voice_over(v)) return finish(v);
    voice_echo(v, listener.echo); voice_volume(v, loud(80)); voice_pitch(v, listener.pitch * 512 / 4096); voice_send(v);
    return horn_on ? 0 : finish(v);
}
s32 horn_stop(Voice *v) { (void)v; horn_on = 0; return -1; }

/* ---- dash, burst, landing, sliding ---- */
s32 dash_start(Voice *v) {
    if (v->time < 0) return over(v);
    if (v->time) return voice_over(v) ? finish(v) : 0;
    voice_clear(v); voice_echo(v, 1); voice_volume(v, loud(65)); voice_note(v, 0); sample_set(v, 34);
    return begin(v);
}
/* rises while the dash lasts, then falls back and fades */
s32 dash(Voice *v) {
    s32 t = v->time;
    if (t < 0) return over(v);
    if (!t) {
        v->unk1c = 0; ready(v); voice_note(v, 0); voice_volume(v, 0); sample_set(v, engine_sound_set->dash);
        child(v, STEP(dash_start, 0x8005f558), v->importance);
        return begin(v);
    }
    if (t == 180) { voice_volume(v, 0); return finish(v); }
    if (voice_over(v)) return finish(v);
    if (own_engine->car->dash_time) voice_note(v, clamped((t << 7) - 0x1800, -0x1800, 0x2400));
    else { voice_note(v, clamped((t << 7) - (v->unk1c << 10) - 0x1800, -0x1800, 0x2400)); v->unk1c++; }
    voice_volume(v, clamped(loud(70) - (v->unk1c << 7), 0, WHOLE)); voice_send(v);
    return 0;
}
s32 burst_low(Voice *v) {
    if (v->time < 0) return over(v);
    if (!v->time) { ready(v); sample_set(v, engine_sound_set->burst); voice_volume(v, loud(40)); voice_note(v, -0x500); return begin(v); }
    if (v->time == 75) { voice_volume(v, 0); voice_send(v); return finish(v); }
    return voice_over(v) ? finish(v) : 0;
}
s32 burst(Voice *v) {
    if (v->time < 0) return over(v);
    if (v->time) return voice_over(v) ? finish(v) : 0;
    sample_set(v, engine_sound_set->burst); voice_volume(v, loud(40));
    voice_told_by(v, (VoiceTold)KEEP(voice_echo_told, 0x8005e89c)); voice_echo(v, echo_on);
    child(v, STEP(burst_low, 0x8006115c), v->importance);
    return begin(v);
}
static s32 landing_now(void) { return clamped(landing_from + ((own_engine->car->dial_speed >> 3) << 5), 0, 1024); }
s32 landing(Voice *v) {
    s32 n;
    if (v->time < 0) return over(v);
    if (!v->time) {
        ready(v); sample_set(v, 67); landing_from = own_engine->car->landing_force * 16;
        n = landing_now(); voice_volume(v, loud(n * 50 / 1024 + 10)); voice_note(v, higher() + n * 4096 / 1024 - 4096);
        return begin(v);
    }
    if (voice_over(v)) return finish(v);
    n = landing_now(); voice_echo(v, listener.echo); voice_volume(v, loud(n * 30 / 1024 + 10)); voice_note(v, higher() + n * 4096 / 1024 - 4096); voice_send(v);
    return 0;
}
s32 landing_ring(Voice *v) {
    s32 n;
    if (v->time < 0) return over(v);
    if (!v->time) { ring_level = 0; ready(v); sample_set(v, 90); voice_volume(v, 0); return begin(v); }
    voice_echo(v, listener.echo);
    if (own_engine->car->hit_time == SLIDING) { n = own_engine->car->landing_force; ring_level = ring_from = clamped((n < 0 ? -n : n) & ~15, 0, 1024); }
    if (ring_level > 0) ring_level -= ring_from >> 3;
    n = clamped(ring_level, 0, 512);
    voice_volume(v, loud(n * 100 / 512)); voice_note(v, higher() + n * 0x2400 / 512 - 0x1800); voice_send(v);
    return 0;
}
static void crash_set(Voice *v) {
    s32 low = loud(30);
    voice_volume(v, low + crash_level * (loud(90) - low) / 1024); voice_note(v, higher() + (crash_level * 0x1300 / 1024 - 0xc00));
}
s32 crash(Voice *v) {
    if (v->time < 0) return over(v);
    if (!v->time) {
        ready(v); sample_set(v, 67); crash_level = 1024; crash_set(v);
        if (crash_level >= 1024) order(85, -0x27ff);
        return begin(v);
    }
    if (voice_over(v)) return finish(v);
    crash_set(v); voice_send(v);
    return 0;
}
s32 squeak(Voice *v) {
    if (v->time < 0) return over(v);
    if (!v->time) { ready(v); sample_set(v, 41); voice_volume(v, loud(60)); voice_note(v, higher()); return begin(v); }
    if (voice_over(v)) return finish(v);
    voice_send(v);
    return 0;
}

/* ---- the alarm: five voices of the same sample ---- */
s32 alarm_voice(Voice *v, s32 which) {
    static const struct { s16 left, right; s32 note; } t[4] = { { 0, 0x999, -1500 }, { 0x999, 0, -3000 }, { 0x999, 0, 100 }, { 0x999, 0, 400 } };
    if (v->time < 0) return over(v);
    if (!v->time) { voice_clear(v); voice_echo(v, 1); voice_sides(v, t[which].left, t[which].right); voice_note(v, t[which].note); sample_set(v, 63); return begin_fading(v, 64, 16); }
    return voice_over(v) || !alarm_on ? finish(v) : 0;
}
s32 alarm_1(Voice *v) { return alarm_voice(v, 0); }
s32 alarm_2(Voice *v) { return alarm_voice(v, 1); }
s32 alarm_3(Voice *v) { return alarm_voice(v, 2); }
s32 alarm_4(Voice *v) { return alarm_voice(v, 3); }
s32 alarm(Voice *v) {
    if (v->time == ENDS) alarm_on = 0;
    if (v->time < 0) return over(v);
    if (!v->time) {
        alarm_on = 1; voice_clear(v); voice_echo(v, 1); voice_told_by(v, (VoiceTold)KEEP(voice_echo_told, 0x8005e89c)); voice_echo(v, echo_on);
        voice_volume(v, 0xccc); sample_set(v, 63); voice_note(v, 0);
        child(v, STEP(alarm_1, 0x80062518), v->importance); child(v, STEP(alarm_2, 0x80062538), v->importance);
        child(v, STEP(alarm_3, 0x80062558), v->importance); child(v, STEP(alarm_4, 0x80062578), v->importance);
        return begin_fading(v, 64, 16);
    }
    if (v->time == 240) alarm_on = 0;
    return voice_over(v) || !alarm_on ? finish(v) : 0;
}
s32 alarm_stop(Voice *v) { (void)v; alarm_on = 0; return -1; }
/* the start of a race: five beeps */
s32 start_beeps(Voice *v) {
    if (v->time == ENDS) return -1;
    if (!v->time) { voice_clear(v); sample_set(v, 23); }
    if (v->time < 0 || v->time > 10) return 0;
    if (v->time == 10) return voice_end(v);
    if (v->time & 1) { voice_let_go(v); return 0; }
    voice_volume(v, 0x1999); voice_note(v, 0x500);
    return begin(v);
}

/* ---- wheels, road and wind ---- */
s32 skid_high(Voice *v) {
    s32 skid;
    if (v->time < 0) return over(v);
    if (!v->time) { ready(v); voice_volume(v, 0); sample_set(v, engine_sound_set->skid_high); voice_note(v, 0); return begin(v); }
    if (voice_over(v)) return finish(v);
    voice_echo(v, listener.echo);
    skid = own_engine->skid;
    voice_note(v, higher() + ((own_engine->car->dial_speed + skid - engine_wobble[engine_clock * 4 % 512] - TOP_SPEED) >> 2));
    if (skid < 0x1cd) { skid_high_on = 0; return finish(v); }
    voice_volume(v, skid * loud(20) / 4096); voice_send(v);
    return 0;
}
/* the tables hold their first half before the middle: a clock that has run over gives a place there */
static s32 wave(s32 speed) { return engine_waves[256 + (engine_clock & 0xffff) * speed / 4096 % 256]; }
s32 skid(Voice *v) {
    s32 shakes, most;
    if (v->time < 0) return over(v);
    if (!v->time) { skid_unused = 0; skid_high_on = 0; skid_unused_2 = 0; ready(v); voice_volume(v, 0); sample_set(v, engine_sound_set->skid); voice_note(v, 0); return begin(v); }
    if (voice_over(v)) return finish(v);
    voice_echo(v, listener.echo);
    shakes = own_engine->car->frozen_time ? 0x1fff : 0;
    voice_note(v, higher() + (shakes ? -(wave(0x2aaaa) * 8) : 0));
    most = loud(40);
    voice_volume(v, clamped(own_engine->skid * (shakes + 0x1fff) / 4096, 0, most));
#ifndef GP_R
    if (!skid_high_on && own_engine->skid > 0x200 && child(v, STEP(skid_high, 0x80062aa8), 8) >= 0) skid_high_on = 1;
#endif
    voice_send(v);
    return 0;
}
enum { ON_ROAD = 71, ON_GRAVEL = 84, ON_GRASS = 89, BRAKES = 99 };
s32 road_left(Voice *v) {
    const Car *c = own_engine->car; s32 speed, n, left, right, note; s16 both[2];
    if (v->time < 0) return over(v);
    if (!v->time) {
        road_left_now = -1; child(v, STEP(road_right, 0x800632e8), 8);
        ready(v); voice_glide_start(v, 0); sample_set(v, engine_sound_set->road_left); voice_note(v, 0);
        return begin(v);
    }
    speed = c->dial_speed;
    if (c->wheel[0].kind >= 1 && c->wheel[0].kind <= 3) { n = ON_GRAVEL; left = right = speed * (loud(15) * 8) / TOP_SPEED; }
    else if (c->wheel[0].kind == 4) { n = ON_GRASS; left = right = speed * (loud(15) * 8) / TOP_SPEED; }
    else if (c->brake > 0x800) { n = BRAKES; left = right = speed * (loud(5) * 8) / TOP_SPEED; }
    else { n = ON_ROAD; left = speed * loud(5) / TOP_SPEED; right = left >> 1; }
    voice_echo(v, listener.echo);
    note = clamped(higher() + ((speed - TOP_SPEED) << 6), -0xc00, 0xc00);
    both[0] = (s16)left; both[1] = (s16)right;
    voice_glide_to(v, both); voice_glide(v); voice_note(v, note);
    if (n == road_left_now) { voice_send(v); return 0; }
    road_left_now = n;
    if (voice_channel(v)) voice_let_go(v);
    sample_set(v, n);
    return begin(v);
}
s32 road_right(Voice *v) {
    const Car *c = own_engine->car; s32 speed, n, left, right, note; s16 both[2];
    if (v->time < 0) return over(v);
    if (!v->time) {
        road_right_now = -1; ready(v); voice_glide_start(v, 0); sample_set(v, engine_sound_set->road_right); voice_note(v, 0);
        return begin(v);
    }
    voice_echo(v, listener.echo);
    speed = c->dial_speed;
    if (c->wheel[1].kind >= 1 && c->wheel[1].kind <= 3) {
        note = clamped(higher() + ((speed - TOP_SPEED) * 16 + 0xc00), -0x2400, 0x2400); n = ON_GRAVEL; left = right = speed * (loud(25) * 4) / TOP_SPEED;
    } else if (c->wheel[1].kind == 4) {
        note = clamped(higher() + ((speed - TOP_SPEED) << 5), -0x2400, 0x2400); n = ON_GRASS; left = right = speed * (loud(15) * 2) / TOP_SPEED;
    } else {
        note = clamped(higher() + (speed - TOP_SPEED) * 16, -0x1800, 0x1800);
        if (c->brake > 0x800) { n = BRAKES; left = right = speed * (loud(5) * 8) / TOP_SPEED; }
        else { n = ON_ROAD; right = speed * loud(5) / TOP_SPEED; left = right >> 1; }
    }
    both[0] = (s16)left; both[1] = (s16)right;
    if (n == road_right_now) { voice_send(v); voice_glide_to(v, both); voice_glide(v); voice_note(v, note); return 0; }
    road_right_now = n; sample_set(v, n);
    if (voice_channel(v)) voice_let_go(v);
    voice_glide_to(v, both); voice_glide(v); voice_note(v, note);
    return begin(v);
}
/* the wind, lower and stronger behind another vehicle */
s32 wind_left(Voice *v) {
    s32 behind, speed, n; s16 both[2];
    if (v->time < 0) return over(v);
    if (!v->time) { ready(v); voice_volume(v, 0); sample_set(v, engine_sound_set->wind_left); return begin(v); }
    if (v->time == 10) child(v, STEP(wind_right, 0x80064028), v->importance);
    voice_echo(v, listener.echo);
    behind = clamped(own_engine->behind, 0, 0xfff); speed = own_engine->car->dial_speed;
    if (behind < 256) { n = speed * loud(10) / TOP_SPEED; voice_note(v, engine_wobble[(engine_clock >> 2) % 512] * 4 - (speed + TOP_SPEED) * 4); }
    else { n = speed * loud(10) * 2 / TOP_SPEED; voice_note(v, behind * -2 + engine_wobble[(engine_clock >> 1) % 512]); }
    both[0] = (s16)n; both[1] = (s16)(engine_wobble[engine_clock % 512] >> 1);
    voice_volumes(v, both); voice_send(v);
    return 0;
}
s32 wind_right(Voice *v) {
    s32 behind, speed, n; s16 both[2];
    if (v->time < 0) return over(v);
    if (!v->time) { ready(v); voice_volume(v, 0); sample_set(v, engine_sound_set->wind_right); return begin(v); }
    voice_echo(v, listener.echo);
    behind = clamped(own_engine->behind, 0, 0xfff); speed = own_engine->car->dial_speed;
    if (behind < 256) { n = speed * loud(10) / TOP_SPEED; voice_note(v, 256 - (speed + TOP_SPEED) * 4); }
    else { n = speed * loud(10) * 2 / TOP_SPEED; voice_note(v, behind * -2); }
    both[0] = (s16)(engine_wobble[(engine_clock + 7) % 512] >> 1); both[1] = (s16)n;
    voice_volumes(v, both); voice_send(v);
    return 0;
}

/* ---- the engine itself: five loops. Two sets of samples take turns when the revs reach another range, one fading in and the other out ---- */
s32 revs_shake(void) {
    s32 shake = 0, revs;
    if (own_engine->car->wheel[1].state == -1 && own_engine->car->wheel[3].state == -1) shake = (noise() & 0x5f) + wave(0x44444) * 8;
    revs = own_engine->revs;
    if (revs > 4000) return shake + wave(0x8888);
    if (revs > 2000) return shake + wave(0x22222);
    return shake + wave(0x44444) + (noise() & 0x3f);
}
static s32 revs_range(s32 revs) { return revs < own_engine->middle_from ? 0 : revs < own_engine->high_from ? 1 : 2; }
/* takes the sample for the present revs if it has none */
static void loop_sample(Voice *v, s32 *now, LoopSound *loop, const LoopSound *of) {
    if (*now != -1) return;
    *loop = of[revs_range(own_engine->revs)]; *now = loop->sample;
    if (!voice_over(v)) voice_let_go(v);
    sample_set(v, *now); begin(v);
}
static s32 loop_volume(void) { s32 low = loud(20); return low + own_engine->throttle_slow * (loud(30) - low) / 4096; }
static void loop_pitch(Voice *v, s32 revs, const LoopSound *loop, s32 more) {
    voice_pitch(v, clamped(listener.pitch * ((revs << 11) / loop->revs + engine_sound_set->pitch + more) / 4096, 0, WHOLE)); voice_send(v);
}
static s32 loop_start(Voice *v) { ready(v); voice_volume(v, 0); return begin(v); }
s32 engine_loop(Voice *v, s32 which) {
    if (v->time < 0) return over(v);
    if (!v->time) return loop_start(v);
    if (v->time != 1 && voice_over(v)) return finish(v);
    voice_echo(v, listener.echo);
    loop_sample(v, &own_engine->main_sample[which], engine_loops[which], engine_sound_set->main);
    voice_volume(v, loop_volume() * own_engine->fade[which] / 4096);
    loop_pitch(v, which ? own_engine->revs + revs_shake() : own_engine->revs_slow, engine_loops[which], 0);
    return 0;
}
s32 engine_loop_low(Voice *v, s32 which) {
    if (v->time < 0) return over(v);
    if (!v->time) return loop_start(v);
    if (v->time != 1 && voice_over(v)) return finish(v);
    voice_echo(v, listener.echo);
    loop_sample(v, &own_engine->low_sample[which], engine_loops[2 + which], engine_sound_set->low);
    voice_volume(v, loop_volume() * own_engine->fade[which] / 4096);
    loop_pitch(v, own_engine->revs_slow, engine_loops[2 + which], 0);
    return 0;
}
s32 engine_loop_noise(Voice *v, s32 which) {
    if (v->time < 0) return over(v);
    if (!v->time) return loop_start(v);
    if (v->time != 1 && voice_over(v)) return finish(v);
    voice_echo(v, listener.echo);
    loop_sample(v, &own_engine->noise_sample[which], engine_loops[4 + which], engine_sound_set->noise);
    voice_volume(v, loop_volume());
    loop_pitch(v, own_engine->revs_slow, engine_loops[4 + which], noise() & 31);
    return 0;
}
/* the first of them also looks after all that the others follow */
s32 engine_main(Voice *v) {
    engine_clock++;
    engine_follow(own_engine);
    if (own_engine->gear_wait > 0) own_engine->gear_wait--;
    if (own_engine->opened) { own_engine->opened = 0; if (own_engine->revs < 3500) child(v, STEP(throttle_opens, 0x8005f68c), 8); }
    if (own_engine->shut) { own_engine->shut = 0; if (own_engine->revs > 3500) child(v, STEP(throttle_shuts, 0x8005f83c), 8); }
    if (own_engine->gear != own_engine->car->gear) { own_engine->gear = own_engine->car->gear; own_engine->gear_wait = 8; order(engine_sounds.gear, -0x3f37); }
    if (hit_strength > 0x8555) child(v, STEP(bump_first, 0x8005ece4), 8);
#ifdef GP_R
    if (((own_engine->car->hit_time + 1) & ~1) == SLIDING) child(v, STEP(landing, 0x800613b0), 8);      /* sounds are looked at in every other step only */
#else
    if (own_engine->car->hit_time == SLIDING) child(v, STEP(landing, 0x800613b0), 8);
#endif
    return engine_loop(v, 0);
}
s32 engine_main_2(Voice *v) { return engine_loop(v, 1); }
s32 engine_low_1(Voice *v) { return engine_loop_low(v, 0); }
s32 engine_low_2(Voice *v) { return engine_loop_low(v, 1); }
s32 engine_noise(Voice *v) { return engine_loop_noise(v, 0); }

void engine_revs(Engine *e, s32 revs) {
    s32 range = revs < e->middle_from ? 0 : revs < e->high_from ? 1 : 2, before = e->revs < e->middle_from ? 0 : e->revs < e->high_from ? 1 : 2;
    if (range != before) { e->turn = (e->turn + 1) & 1; e->main_sample[e->turn] = e->low_sample[e->turn] = e->noise_sample[e->turn] = -1; }
    e->revs = revs; e->revs_slow += (revs - e->revs_slow) >> 1;
}
void engine_follow(Engine *e) {
    if (!e->throttle_before && e->throttle) e->opened = 1;
    if (e->throttle_before >= 0xfff && e->throttle < 0xfff) e->shut = 1;
    e->throttle_slow += (e->throttle - e->throttle_slow) >> 2; e->throttle_before = e->throttle;
    e->behind += ((e->car ? e->car->slipstream : 0) - e->behind) >> 4;      /* there is no car yet when the engine is started */
    e->fade[e->turn] += (0x800 - e->fade[e->turn]) >> 2; e->fade[(e->turn + 1) & 1] += -e->fade[(e->turn + 1) & 1] >> 2;
}
void engine_throttle(Engine *e, s32 throttle) { e->throttle = throttle; engine_follow(e); }
void engine_idle(Engine *e) { engine_revs(e, 800); engine_throttle(e, 0); }
static void engine_clear(Engine *e) {
#ifdef GP_R
    e->high_from = 5500;
#else
    e->high_from = 6500;
#endif
    e->middle_from = 3500;
    e->revs = e->revs_slow = e->skid = e->throttle = e->throttle_slow = e->behind = 0; e->car = 0;
    e->fade[0] = e->fade[1] = e->turn = 0;
    for (int i = 0; i < 2; i++) e->main_sample[i] = e->low_sample[i] = e->noise_sample[i] = -1;
    e->opened = e->shut = e->gear_wait = 0;
}
/* the sounds that go with the loaded vehicle */
void engine_sounds_choose(void) {
    const EngineTones *t = &engine_tones[sound_set_now]; EngineSounds *s = &engine_sounds;
    static const s32 low[3] = { 115, 117, 118 };
    for (int i = 0; i < 3; i++) {
        s->low[i].sample = s->main[i].sample = low[i]; s->noise[i].sample = 119;
        s->low[i].revs = t->low[i]; s->main[i].revs = t->main[i]; s->noise[i].revs = t->noise;
    }
    s->pitch = t->pitch; s->burst_volume = t->burst_volume;
    s->burst = 106; s->unk50 = 95; s->unk54 = 96; s->skid_high = 97; s->skid = 98; s->road_left = 102; s->road_right = 103; s->wind_left = s->wind_right = 102;
    s->unk74 = 104; s->unk78 = 114; s->gear = 108; s->dash = 105; s->unk84[0] = s->unk84[1] = s->unk84[2] = 77;
    engine_sound_set = s;
}
void engine_sounds_new(void) {
    own_engine = sound_take(sizeof *own_engine); own_engine->kind = &engine_kind; engine_clear(own_engine);
    for (int i = 0; i < 6; i++) { engine_loops[i] = sound_take(sizeof(LoopSound)); if (engine_loops[i]) engine_loops[i]->sample = engine_loops[i]->revs = 0; }
}
void engine_sounds_delete(void) { sound_give(own_engine); for (int i = 0; i < 6; i++) sound_give(engine_loops[i]); }
/* once for each picture of the race */
void engine_set(const SoundOrder *o) {
    engine_revs(own_engine, o->revs);
    own_engine->car = o->car; own_engine->revs = o->revs; own_engine->unk8 = o->unk20; own_engine->skid = o->skid; own_engine->throttle = o->throttle;
    engine_throttle(own_engine, o->throttle);
    if (!o->revs) player_stop_who(sound_player, OWN);
}
/* starts all of them, one a step */
s32 engine_starter(Voice *v) {
    if (v->time < 0) return over(v);
    switch (v->time) {
    case 0: engine_sounds_choose(); ready(v); return 0;
    case 1: engine_clear(own_engine); engine_idle(own_engine); return 0;
    case 2: child(v, STEP(engine_main, 0x8005efe4), v->importance); return 0;
    case 3: child(v, STEP(engine_main_2, 0x8005f224), v->importance); return 0;
    case 4: child(v, STEP(engine_noise, 0x8005f284), v->importance); return 0;
    case 5: voice_volume(v, 0x1fff); voice_send(v); return 0;
    case 6: child(v, STEP(engine_low_1, 0x8005f244), v->importance); return 0;
    case 7: child(v, STEP(engine_low_2, 0x8005f264), v->importance); return 0;
    case 8: child(v, STEP(landing_ring, 0x800616b0), v->importance); return 0;
    case 9: voice_volume(v, 0); if (v->channel) voice_let_go(v); return 0;
    case 10: child(v, STEP(skid, 0x8006399c), v->importance);
#ifndef GP_R
        child(v, STEP(wind_left, 0x80063cf4), v->importance); child(v, STEP(road_left, 0x80062ce8), 8);
#endif
        return 0;
    case 11: return voice_end(v);
    }
    return 0;
}
s32 engine_start(Voice *v) {
    engine_unused = 0; engine_clock = 0; echo_begin(1);
    child(v, STEP(engine_starter, 0x80062598), v->importance);
    listener.volume = 256; listener.pitch = NO_NOTE_CHANGE; listener.side = 0; listener.echo = 0;
    others_begin();
    return -1;
}
