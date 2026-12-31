/* The sound player: loads the sets of samples, takes the orders of the game and starts what they ask for. */
#include "game.h"
#include "callback.h"
#include "chip.h"
enum { ORDERS = 16, SOUND_NUMBERS = 256, USUAL_LEVEL = 256, HOLD = -1 };
#define STEP(f, original) ((VoiceStep)KEEP(f, original))

/* ---- echo ---- */
void echo_set(s32 on) { echo_on = on & 1; echo_changed = 1; }
void echo_kind(s32 kind) { EchoSettings e; mem_fill(&e, 0, sizeof e); e.kind = kind; chip_echo_kind(&e); chip_echo(1); echo_voices_none(); }
void echo_begin(s32 unused) { EchoSettings e; (void)unused; chip_transfer_wait(1); mem_fill(&e, 0, sizeof e); e.changed = 6; e.left = e.right = 0x7fff; chip_echo_depth(&e); }

/* ---- start and end ---- */
static void sound_table_fill(const SoundName *names, u32 keep) { for (; names->number != -1; names++) sound_table[names->number] = names->what & keep; }
void sound_player_start(SoundSetup *s) { sound_memory_start(s->room, s->size); }
void sound_steps_start(void) {
    bank_library_start(); bank_library_begin();
    sound_player = player_new(0); sound_sets = sound_take(sizeof *sound_sets);
    engine_sounds_new();
    sound_level = sound_level_2 = USUAL_LEVEL;
}
void sound_steps_stop(void) {
    bank_library_quiet(); bank_library_end();
    engine_sounds_delete(); player_delete(sound_player, 3); sound_give(sound_sets);
    sound_level = sound_level_2 = USUAL_LEVEL;
}
/* a sound's number gives a sample (below 256), a script, or a step (bit 31) */
void sound_player_ready(void) {
    sound_table_owner = sound_take(1); sound_table = sound_take(SOUND_NUMBERS * sizeof *sound_table);
    sound_set_now = -1;
    for (u32 i = 0; i < SOUND_NUMBERS; i++) sound_table[i] = i;
    sound_table_fill(sound_scripts, 0x7fffffff); sound_table_fill(sound_steps, 0xffffffffu); sound_table_fill(sound_steps_2, 0xffffffffu);
    others_new();
    sound_queue = sound_take(sizeof *sound_queue); sound_queue->count = 0;
}
void sound_player_stop(void) {
    sound_set_now = -1; sound_give(sound_queue); others_delete();
    if (sound_table_owner) { sound_give(sound_table); sound_give(sound_table_owner); }
}

/* ---- the sets of samples: those all vehicles share, then those of the player's own ---- */
static const SoundChunk *chunk_find(const u8 *file, const char *name) {
    const SoundChunk *c = (const SoundChunk *)(file + 8);
    while (c->name[0] != name[0] || c->name[1] != name[1] || c->name[2] != name[2] || c->name[3] != name[3]) c = (const SoundChunk *)((const u8 *)(c + 1) + c->size);
    return c;
}
void sound_sets_of(const SoundSetup *s) {
    memory_copy(&sound_sets->setup, s, sizeof *s);
    sound_sets->set[0] = sound_sets_shared[s->unkc]; sound_sets->set[1] = sound_sets_vehicle[s->unk8];
    sound_sets->set[2].first = -1;
}
/* each set has two parts in the file: the head of a bank and its samples */
void sound_sets_load(const SoundSetup *s, s32 from) {
    void *reader = sound_take(8);
    for (s32 i = (s16)from; sound_sets->set[i].first != -1; i++) {
        const SoundSet *set = &sound_sets->set[i]; const u8 *data; const SoundPart *part;
        file_load_plain(s->samples, set->file);
        if (i == 0) samples_none(sound_player); else sound_player->samples = (s16)sound_sets->samples_before[i];
        part = (const SoundPart *)(chunk_find(s->samples, sound_index_name) + 1) + set->first; data = (const u8 *)(chunk_find(s->samples, sound_data_name) + 1);
        bank_close((s16)i); bank_open(data + part[0].at, (s16)i); bank_send(data + part[1].at, (s16)i);
        while (!bank_sent(0)) frame_wait(0);
        samples_of_bank(sound_player, 127, i);
        sound_sets->samples_before[i + 1] = sound_player->samples;
    }
    sound_give(reader);
}
void sounds_load(SoundSetup *s) {
    if (sound_set_now == s->unk8) return;
    { s32 from = sound_set_now != -1; sound_sets_of(s); sound_sets_load(s, from); }
    sound_set_now = s->unk8;
}
void sounds_of_vehicle(s32 vehicle, void *room) {
    SoundSetup s;
    mem_fill(room, 0xaa, 0x2a800); memory_copy(&s, &sound_sets->setup, sizeof s);
    s.unk8 = vehicle; s.samples = room; sounds_load(&s);
}

/* ---- orders ---- */
static void order_put(const SoundOrder *o) {
    SoundQueued *q = &sound_queue->order[sound_queue->count];
    if (sound_queue->count == ORDERS) return;
    q->what = o->what; q->stop = o->unk4; q->volume = o->volume; q->who = o->who; q->how = o->how; sound_queue->count++;
}
void sound_order_send(SoundOrder *o) {
    if (o->what) { order_put(o); o->what = 0; } else if (o->unk4) { order_put(o); o->unk4 = 0; }
    if (o->count != sound_order_count) { s32 n = o->count - sound_order_count; for (s32 i = 0; i < n; i++) engine_set(o); sound_order_count += n; }
    if (o->left != sound_left) { sound_left = o->left; sound_level = o->left; player_level_changed(sound_player); }
    if (o->right != sound_right) sound_right = o->right;
}
s32 sample_step(Voice *v) {
    if (v->time < 0) return v->time == -1 ? -1 : voice_stop(v);
    if (!v->time) { voice_note(v, 0); return voice_begin_sample(v, &usual_envelope); }
    if (voice_over(v) || v->time > 600) { voice_off(v); return voice_end(v); }
    return 0;
}
void sound_order_do(const SoundQueued *q) {
    u32 what = sound_table[q->what & 0xffff];
    if (what < SOUND_NUMBERS) {
        s16 both[2]; both[0] = both[1] = (s16)clamped(q->volume + 0x3fff, 0, 0x3332);
        player_begin_sample(sound_player, sample_of(sound_player, q->what), STEP(sample_step, 0x80067e50), both, q->what, q->how);
    } else if (what & 0x80000000u) player_begin(sound_player, (VoiceStep)(size_t)what, q->who, q->how);
    else player_begin(sound_player, STEP(script_play, 0x8005ddc4), (s32)(what | 0x80000000u), q->how);
}
/* once for every picture */
void sound_step(void) {
#ifdef GP_R
    if (++sound_steps_asked & 1) return;                               /* 30 a second, as in the main game */
#endif
    picture_time_note(); keys_look(); echo_voices_same();
    while (sound_queue->count) {
        const SoundQueued *q = &sound_queue->order[--sound_queue->count];
        if (q->what) { player_stop_who(sound_player, q->what); sound_order_do(q); } else if (q->stop) player_stop_who(sound_player, q->stop);
    }
    others_step();
    if (sound_player) player_step(sound_player);
    if (echo_changed) { echo_changed = 0; player_tell(sound_player, 0x4000, -16, echo_on); }
    keys_send(); echo_voices_send();
}
void sounds_quiet(void) {
    sound_queue->count = 0; player_stop_all(sound_player); sound_step(); others_end();
    frame_wait(0); chip_keys(0, 0xffffff);
}

/* ---- scripts: a list of words. Bits 0 to 7: how long to wait before it, 8 to 15: what to do, 16 to 31: with what ---- */
void script_begin(Voice *v, const u32 *script) {
    v->wait = 0; v->script_note = 60; v->script_bend = 0; v->script = v->script_at = script;
    if (script) v->wait = (s32)(*script & 0xff);
}
s32 script_step(Voice *v) {
    s32 changed = 0, answer = 0;
    while (!v->wait) {
        u32 word = *v->script_at; s32 with = (s32)(word >> 16);
        switch (word >> 8 & 0xff) {
        case 0xf0: return 1;
        case 0xc0: voice_sample(v, sample_of(sound_player, with)); break;
        case 0xe0: v->script_bend = with; voice_note(v, (v->script_note << 8) + with - 0x3c00); changed = 1; break;
        case 0xb0: voice_volume(v, with >> 8 << 7); changed = 1; break;
        case 0x90: v->script_note = with & 0xff; voice_note(v, (v->script_note << 8) + v->script_bend - 0x3c00); answer = voice_begin_sample(v, &usual_envelope); break;
        case 0x80: voice_off(v); changed = 1; break;
        case 0xf2: { SoundOrder o; mem_fill(&o, 0, sizeof o); o.what = with & 0xff; o.volume = with >> 8 << 8; o.how = 16; order_put(&o); break; }
        case 0xf3: voice_echo(v, with & 0xff); break;
        }
        v->script_at++; v->wait = (s32)(*v->script_at & 0xff);
    }
    if (changed) voice_send(v);
    v->wait--;
    return answer;
}
s32 script_play(Voice *v) {
    if (v->time < 0) return v->time == -1 ? -1 : voice_stop(v);
    if (!v->time) { voice_clear(v); voice_echo(v, 0); script_begin(v, (const u32 *)(size_t)(u32)v->who); }
    return script_step(v) ? voice_end(v) : 0;
}
