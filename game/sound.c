/* What the game asks of the sound player: loud, the engine, music and how loud all is. */
#include "game.h"
enum { WHOLE = 0x3fff, PERCENT = 127, SLOWEST = 800 };
enum { ANY_WHO = 0, WHO_FAR = 0x8000, WHO_PLAYER = 0x2000, WHO_ENGINE = 0x4000 };
enum { CD_VOLUME = 0xc0, CD_REVERB = 0x100, CD_MIX = 0x200, MAIN_VOLUME = 15 };

void vehicle_sounds_load(s32 vehicle, void *room) { echo_kind(1); sounds_of_vehicle(vehicle, room); echo_begin(1); }
void music_find(void) { for (int i = 0; i < 7; i++) if (music_files[i]) music_sectors[i] = disc_where(music_files[i]); }

/* Pieces 0 to 39: eight in each file. From 40 on, voices: sixteen in each */
void music_piece(s32 n, s32 *volume, s32 *sector, s32 *length, s32 *channel, s32 *again, s32 *is_music) {
    const MusicPiece *p; s32 file;
    if (n < 40) { file = n >> 3; *channel = n & 7; } else { file = (n + 40) >> 4; *channel = (n + 40) & 15; }
    p = &music_pieces[file * 16 + *channel];
    *sector = music_sectors[file]; *length = p->length; *again = p->again; *volume = p->volume; *is_music = p->is_music;
    *volume = *volume * music_level / 256;
}
void music_play(s32 n) {
    s32 volume, sector, length, channel, again, is_music;
    music_piece(n, &volume, &sector, &length, &channel, &again, &is_music);
    if ((!is_music || music_on) && length) music_begin(sector, channel, length, volume, again);
}
void music_fade(s32 n, s32 how) {
    s32 volume, sector, length, channel, again, is_music;
    music_piece(n, &volume, &sector, &length, &channel, &again, &is_music);
    if ((!is_music || music_on) && length) music_insert(sector, channel, length, volume, how);
}
void sounds_stop(void) { music_stop(); disc_sound_volume(0, 0, 0); }

void sounds_start(s32 unused) {
    (void)unused;
    engine_started = 0; engine_second = 0;
    mem_fill(&sound_order, 0, sizeof sound_order); mem_fill(&sound_setup, 0, sizeof sound_setup);
    sound_setup.room = sound_room; sound_setup.size = 0x4000;
    sound_player_start(&sound_setup); sound_steps_start();
    sound_setup.unk8 = 0; sound_setup.unkc = 0;
    echo_kind(1); sound_player_ready();
    sound_setup.samples = load_room;
    sounds_load(&sound_setup); sound_transfer_set(0x1000);
    disc_sound_set(0, 0, 1); main_volume_set(PERCENT, PERCENT);
}
void sounds_finish(void) { sound_player_stop(); sound_steps_stop(); }

/* ---- loud ---- */
void play_sound(s32 n) { sound_order.volume = WHOLE; sound_order.what = n; sound_order.who = ANY_WHO; sound_order.how = 16; sound_order_send(&sound_order); }
void play_sound_of(s32 n, s32 car) {
    if (cars[car].player < 0) { sound_order.volume = 0x2332; sound_order.who = car | WHO_FAR; }
    else { sound_order.volume = 0x2fff; sound_order.who = car | WHO_PLAYER; }
    sound_order.what = n; sound_order.how = 16;
    sound_order_send(&sound_order);
}
/* called for every picture: the first of its two sounds starts at once, the second one step later */
void engine_sound(const Car *car) {
    if (!engine_started) { engine_started = 1; engine_second = 2; sound_order.what = 1; sound_order.who = WHO_ENGINE | 1; sound_order.how = 100; sound_order_send(&sound_order); }
    if (engine_second && --engine_second == 0) { sound_order.what = 2; sound_order.who = WHO_ENGINE | 2; sound_order.how = 100; sound_order_send(&sound_order); }
    sound_order.skid = car->skid * 2; sound_order.throttle = car->throttle;
    sound_order.revs = car->dial_revs + 1; if (sound_order.revs < SLOWEST) sound_order.revs = SLOWEST;
    sound_order.car = car; sound_order.count++;
    sound_order_send(&sound_order);
}
void engine_stop(void) { wait_picture(); sounds_quiet(); engine_started = 0; sounds_quiet(); }

/* ---- how loud ---- */
void keep_between(s32 *v, s32 least, s32 most) { if (*v < least) *v = least; else if (*v > most) *v = most; }
/* 0: only effects, 10: only music */
void sound_balance_set(s32 v) {
    s32 loud;
    keep_between(&v, 0, 10);
    loud = effect_levels[10 - v];
    sound_order.right = -loud; sound_order.left = loud;
    sound_order_send(&sound_order);
    music_level = music_levels[v];
}
void main_volume_same(s16 v) {
    SoundLevels s;
    s.what = MAIN_VOLUME; s.left = s.right = v; s.left_how = s.right_how = 0;
    sound_levels_set(&s);
}
void main_volume_set(s32 right, s32 left) {
    SoundLevels s;
    s.what = MAIN_VOLUME; s.left_how = s.right_how = 0; s.left = (s16)(left * WHOLE / PERCENT); s.right = (s16)(right * WHOLE / PERCENT);
    sound_levels_set(&s);
}
/* the sound of the disc: `source` 0 (1 would be the plug at the back) */
void disc_sound_set(s32 source, s32 what, s32 on) {
    SoundLevels s; s.what = 0;
    if (source & 255) return;
    if ((what & 255) == 0) { s.what = CD_MIX; s.cd_mix = (on & 255) == 1; }
    if ((what & 255) == 1) { s.what = CD_REVERB; s.cd_reverb = (on & 255) == 1; }
    if (s.what) sound_levels_set(&s);
}
void disc_sound_volume(s32 source, s32 left, s32 right) {
    SoundLevels s;
    if (source & 255) return;
    s.what = CD_VOLUME; s.cd_left = (s16)((s16)left * WHOLE / PERCENT); s.cd_right = (s16)((s16)right * WHOLE / PERCENT);
    sound_levels_set(&s);
}
