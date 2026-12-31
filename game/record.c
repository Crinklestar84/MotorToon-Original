/* What the players press: from the controllers, the cable or a recording; and the recordings themselves. */
#include "game.h"
/* A recording is a row of bits: what was pressed, for how many steps. Numbers take fewer bits when small:
   as many ones as the number has bits (less one), a zero, then the bits after the first */
enum { MADE, GHOST };                                                 /* of this race; to race against */
enum { HEAD = 84, CUT_SHORT = 1, SECRET = 2, MISSILE = 4 };           /* size of a Video without the recording; its flags */
static u8 *data_of(Video *v) { return (u8 *)v + HEAD; }

static void byte_out(Recording *r) {
    if (r->at == r->end) { r->video->flags |= CUT_SHORT; return; }
    r->video->size++; *r->at++ = r->byte; r->byte = r->bits = 0;
}
void bit_write(s32 who, s32 bit) {
    Recording *r = &recordings[who];
    r->byte = (u8)(r->byte << 1 | (bit & 1)); r->bits++;
    if (r->bits >= 8) byte_out(r);
}
void bits_finish(s32 who) {
    Recording *r = &recordings[who];
    if (!r->bits) return;
    r->byte = (u8)(r->byte << (8 - r->bits)); byte_out(r);
}
void number_write(s32 who, u32 n) {
    s32 size = 0; u32 most = 1, rest;
    if (n) do { most = most * 2 + 1; size++; } while (n >= most);
    rest = n - (most >> 1);
    for (s32 i = 1; i < size; i++) bit_write(who, 1);
    bit_write(who, 0);
    for (s32 i = size - 1; i >= 0; i--) bit_write(who, (s32)(rest >> i & 1));
}
void press_write(s32 who, u32 what) { bit_write(who, what & 1); number_write(who, (what >> 1) + 1); }
void recording_finish(s32 who) {
    Recording *r = &recordings[who];
    if (!r->video) return;
    if (r->times) { press_write(who, r->what); number_write(who, (u32)r->times); }
    bits_finish(who);
}
s32 bit_read(s32 who) {
    Recording *r = &recordings[who]; s32 bit;
    if (!r->bits) { r->byte = r->at == r->end ? 0 : *r->at++; r->bits = 8; }
    bit = r->byte >> 7; r->byte = (u8)(r->byte << 1); r->bits--;
    return bit;
}
s32 number_read(s32 who) {
    s32 size = 1, n = 0;
    while (bit_read(who)) size++;
    while (size--) n = bit_read(who) + n * 2 + 1;
    return n;
}
s32 press_read(s32 who) { s32 first = bit_read(who); return (number_read(who) - 1) * 2 + first; }
/* One step of player `player` */
void record_step(s32 player) {
    u32 what = buttons_pack(player, 1); Recording *r = &recordings[player];
    if (!r->video) return;
    if (r->times) {
        if (what == r->what) r->times++;
        else { press_write(player, r->what); number_write(player, (u32)r->times); r->times = 0; }
    }
    if (!r->times) { r->times = 1; r->what = what; }
    r->video->frames++;
}
void playback_step(s32 player, s32 who) {
    Recording *r = &recordings[who];
    if (!r->used || !r->video) { buttons_clear(player); return; }
    if (!r->left || r->at == r->end) { buttons_clear(player); player_buttons[player].over = 1; return; }
    r->left--;
    if (!r->times) { r->what = (u32)press_read(who); r->times = number_read(who); }
    r->times--;
    buttons_unpack(player, r->what);
}
static void rewind(Recording *r) { r->at = r->video ? data_of(r->video) : 0; r->times = 0; r->byte = r->bits = 0; }
void recording_start(s32 who) {
    Recording *r = &recordings[who];
    r->used = 0; rewind(r);
    if (r->video) { r->video->frames = r->video->size = 0; r->video->flags = 0; }
}
void playback_start(s32 who) {
    Recording *r = &recordings[who];
    if (r->used && r->video) { rewind(r); r->left = r->video->frames; }
    else { r->at = 0; r->left = 0; r->times = 0; r->byte = r->bits = 0; }
}
/* Shares out the memory: with a ghost each gets half. Returns whether there is room for a recording */
Video *recordings_place(u8 *room, u32 size, u32 race) {
    enum { MOST = 0x10000 }; u32 sizes[2] = { 0, 0 };
    if (race == RACE_SINGLE || race == RACE_FREE || race == RACE_BATTLE) sizes[MADE] = size > MOST ? MOST : size;
    else if (race == RACE_TIME) { size = (size >> 3) * 4; sizes[MADE] = sizes[GHOST] = size > MOST ? MOST : size; }
    for (int i = 0; i < 2; i++) {
        Recording *r = &recordings[i];
        r->used = 0;
        if (sizes[i] >= HEAD + 4) { r->video = (Video *)room; room += sizes[i]; r->end = room; }
        else { r->video = 0; r->end = 0; }
    }
    return recordings[MADE].video;
}
Video *video_get(s32 who) { return recordings[who].used ? recordings[who].video : 0; }
static void copy(Video *to, const Video *from) { memory_copy(to, from, from->size + HEAD + 3); }
void ghost_keep(void) {
    if (!recordings[MADE].video || !recordings[GHOST].video || !recordings[MADE].used) return;
    copy(recordings[GHOST].video, recordings[MADE].video); recordings[GHOST].used = 1;
}
void video_use(Video *v, s32 who) { if (recordings[who].video) { recordings[who].used = 1; copy(recordings[who].video, v); } }
/* After a race: what the recording is of */
void video_note(s32 who, s32 track, s32 vehicle, s32 kind, s32 time) {
    Recording *r = &recordings[who]; Video *v = r->video;
    if (!v) return;
    r->used = 1; v->track = (s8)track; v->vehicle = (s8)vehicle; v->kind = (s8)kind; v->time = time;
    if (secret_vehicles) v->flags |= SECRET;
    if (missile_view_on) v->flags |= MISSILE;
    mem_fill(v->name, ' ', sizeof v->name);
    for (int i = 0; i < 5; i++) for (int k = 0; k < 2; k++) v->splits[i][k] = race_splits[0][i][k] / PER_SECOND;
}

/* ---- the controllers ---- */
/* 0 to 15: how far a button is pressed, for pads that know */
s32 pad_pressure(s32 port, u32 held, s32 button) {
    s32 n = button == 0x40 ? 1 : button == 0x80 ? 2 : button == 4 ? 3 : 0;
    if (n && pad_axis_kind(port, n) == 2) {
        s32 far = pad_axis(port, n) - 16;
        far = (far < 0 ? 0 : far > 127 ? 127 : far) >> 3;
        if (far) return far;
    }
    return held & (u32)button ? 15 : 0;
}
void player_read(s32 player, s32 port) {
    enum { GAS, BRAKE, ITEM, REVERSE, LOOK_1, LOOK_2, LOOK_8, STICK_GAS, STICK_BRAKE, STICK_ITEM, STICK_REVERSE, STICK_LOOK_4, STICK_LOOK_8 };
    const u16 *set = pad_settings; Buttons *b = &player_buttons[player]; u32 held = 0, fresh;
    b->kind = (u8)pad_kind(port);
    if (b->kind == PAD_CHANGING) pad_missing++; else pad_missing = 0;
    if (b->kind == 1 || b->kind == 2) held = pad_held(port); else b->kind = 1;
    fresh = ~players_held[player] & held; players_held[player] = held;
    if (b->kind == 1) {
        b->steer = (s8)(((held & PAD_RIGHT) != 0) - ((held & PAD_LEFT) != 0));
        b->gas = (held & set[GAS]) != 0; b->brake = (held & set[BRAKE]) != 0; b->item = (fresh & set[ITEM]) != 0; b->reverse = (held & set[REVERSE]) != 0;
        b->look = (u8)((fresh & set[LOOK_1] ? 1 : 0) | (fresh & set[LOOK_2] ? 2 : 0) | (held & set[LOOK_8] ? 8 : 0));
    } else {
        b->steer = (s8)stick_steer(pad_axis(port, 0));
        b->gas = (u8)pad_pressure(port, held, set[STICK_GAS]); b->brake = (u8)pad_pressure(port, held, set[STICK_BRAKE]);
        b->item = (fresh & set[STICK_ITEM]) != 0; b->reverse = (held & set[STICK_REVERSE]) != 0;
        b->look = (u8)((fresh & set[STICK_LOOK_4] ? 4 : 0) | (held & set[STICK_LOOK_8] ? 8 : 0));
    }
    b->start = (fresh & PAD_START) != 0; b->behind = (held & 0x100) != 0; b->over = 0;
    if (pad_missing >= 3) b->start = 1;                               /* the controller was pulled out: pause */
}

/* ---- the players of a race ---- */
/* Player 0 is this machine's, 1 the other one's over the cable, 2 what will be player 0 in the next step (cable), or the ghost */
static void own_buttons_send(void) { link_send(buttons_pack(2, 0)); }
void players_start(s32 again) {
    if (players_how == RUN_RACE) {
        if (!again) { recording_start(MADE); playback_start(GHOST); }
        players_held[0] = pad_held(menu_port); players_held[1] = 0; pad_missing = 0;
    } else if (players_how == RUN_LINKED) {
        if (!again) recording_start(MADE);
        link_meet("CONTRO"); wait_picture();
        players_held[2] = pad_held(menu_port); pad_missing = 0;
        player_read(2, menu_port); own_buttons_send();
    } else if (players_how == RUN_REPLAY) {
        if (!again) { playback_start(MADE); playback_start(GHOST); }
        players_held[0] = pad_held(menu_port);
    } else if (players_how == RUN_REPLAY_LINKED) {
        if (!again) { playback_start(MADE); playback_step(2, MADE); }
        link_meet("CONTRO"); wait_picture();
        own_buttons_send(); players_held[0] = pad_held(menu_port);
    }
}
void players_begin(s32 how) { players_how = how; players_start(0); }
void players_end(void) {
    if (players_how == RUN_LINKED || players_how == RUN_REPLAY_LINKED) link_receive();
    if (players_how == RUN_RACE || players_how == RUN_LINKED) recording_finish(MADE);
}
/* Start during a replay */
static void start_of(s32 player) {
    u32 held = pad_held(menu_port);
    if (~players_held[0] & held & PAD_START) player_buttons[player].start = 1;
    players_held[0] = held;
}
void players_step(void) {
    u32 other;
    if (players_how == RUN_RACE) { player_read(0, menu_port); buttons_clear(1); playback_step(2, GHOST); record_step(0); }
    else if (players_how == RUN_LINKED) {
        player_buttons[0] = player_buttons[2]; players_held[0] = players_held[2];
        player_read(2, menu_port);
        other = link_receive(); own_buttons_send(); buttons_unpack(1, other);
        record_step(0);
    } else if (players_how == RUN_REPLAY) { playback_step(0, MADE); buttons_clear(1); playback_step(2, GHOST); start_of(0); }
    else if (players_how == RUN_REPLAY_LINKED) {
        player_buttons[0] = player_buttons[2]; playback_step(2, MADE); start_of(2);
        other = link_receive(); own_buttons_send(); buttons_unpack(1, other);
    }
}
void players_pause(void) { if (players_how == RUN_LINKED || players_how == RUN_REPLAY_LINKED) link_receive(); }
void players_go_on(void) { players_start(1); }
void player_look_set(s32 player, s32 look) { if (player >= 0 && player < 2) player_buttons[player].look = (u8)look; }
/* Player 99 has no controller: something else drives it */
void nobody_clear(void) { buttons_99 = no_buttons; }
void nobody_gas(s32 gas) { buttons_99.gas = (u8)gas; }
