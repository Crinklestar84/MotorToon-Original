/* Bonus games: files from the disc, pictures, sounds and the music that plays from the disc. */
#include "bonus_game.h"
/* loads a whole file; returns its size, or -1 when it is not there. Tries again until it has been read */
s32 file_load(const char *name, void *to) {
    char path[256] = "\\"; DiscFile f; u8 at[4];
    text_add(path, name); text_add(path, ";1");
#ifdef SUB
    for (int i = 0; i < 100; i++) {
#else
    for (;;) {
#endif
        s32 left;
        if (!disc_file_find(&f, path)) {
#ifndef SUB
            files_missing++;
#endif
            return -1;
        }
        at[0] = f.at.minute; at[1] = f.at.second; at[2] = f.at.sector;
        disc_order(2, at, 0);
        disc_read((s32)((f.size + 2047) >> 11), to, 0x80);
#ifdef SUB
        frame_wait(0);
        do { moment(); left = (s16)disc_read_wait(1, 0); } while (left > 0);
#else
        do { frame_wait(0); left = (s16)disc_read_wait(1, 0); } while (left > 0);
#endif
        if (left == 0) return (s32)f.size;
    }
#ifdef SUB
    return (s32)f.size;
#endif
}
void file_load_to(void *to, const char *name) { file_load(name, to); }
const ImagePart *image_dots(const ImageFile *f) { return f->how & 8 ? (const ImagePart *)(const void *)((const u32 *)(const void *)&f->first + f->first.size / 4) : &f->first; }
/* sends a loaded picture file with its colours to the picture memory */
void image_file_send(const ImageFile *f) {
    if (f->how & 8) { Box b = f->first.at; image_send(&b, f->first.dots); }
    const ImagePart *p = image_dots(f); Box b = p->at;
    image_send(&b, p->dots);
}
void model_make(u32 *file, Thing *t) {
    model_ready(file + 1);
    model_link(file + 3, t, 0);
    models_turn.z = 0; models_turn.y = 0; models_turn.x = 0;
    frame_start(0, &models_frame);
    t->frame = &models_frame; models_frame.m.at[2] = 4000; t->model = file + 3; t->how = 0;
}
/* a file with several models: before each its size */
Thing *models_make(u32 *file, Thing *to) {
    for (u32 size; (size = *file++) != 0; file = (u32 *)(void *)((u8 *)file + size)) model_make(file, to++);
    return to;
}
s16 sounds_load(const u8 *head, const u8 *samples) {
#ifdef SUB
    volume_main(0, 0); sounds_start();
#endif
    sounds_rate(4); sounds_echo_kind(1);
    s16 bank = bank_open(head, -1), sent;
    if (bank == -1) return -1;
    sent = bank_send(samples, bank);
    if (sent != bank) return -1;
    bank_sent(1); sounds_go(); volume_main(127, 127);
#ifdef SUB
    frame_wait(2);
#endif
    return sent;
}
void disc_sound_start(void) {
    volume_disc(0, 0x3fff, 0x3fff); disc_sound(0, 0, 1); disc_sound_on = 1;
    disc_mode[0] = DISC_MODE; disc_ask(14, disc_mode, 0);
    disc_tracks = disc_contents(1, disc_table);
    disc_messages(0); disc_answer_wait(0, disc_answer);
}
void music_stop(void) { volume_disc(0, 0, 0); disc_ask(9, 0, 0); }
/* called for every sector that is ready */
void music_data(s32 how) {
    if (how != 1) return;
    disc_get(disc_room[disc_room_now], 512); disc_room_now = (disc_room_now + 1) & 7;
}
static void music_from(const u8 *track, u8 *words) {
    disc_ask(6, &music_at, 0);
    disc_words[0] = 0xc9; disc_ask(14, disc_words, 0);
    words[0] = 1; words[1] = *track; disc_ask(13, words, disc_told);
}
void music_play(const Music *m) {
    DiscFile f; u8 track = (u8)m->track;
    if (!disc_file_find(&f, m->file)) { music_loops = 0; return; }
    volume_disc(0, 0, 0); volume_main(0, 0);
    music_at.minute = f.at.minute; music_at.second = f.at.second; music_at.sector = f.at.sector;
    music_from(&track, disc_words);
    disc_when_ready(KEEP(music_data, 0x80030800));
    music_name = m->file; music_length = m->length; music_track = m->track; music_loops = m->loop;
#ifndef SUB
    volume_disc(0, 0x3fff, 0x3fff);
#endif
    disc_sound(0, 0, 1); volume_main(127, 127);
    music_time = 0; music_volume = 0;
}
void music_again(void) { u8 track = (u8)music_track; music_from(&track, disc_words_again); }
