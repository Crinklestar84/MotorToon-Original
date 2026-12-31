/* The sound chip as the sound player uses it: 24 voices, each a bit. On the PS1 these are the functions of Sony's library. */
#ifndef CHIP_H
#define CHIP_H
#include "game.h"
void chip_keys(s32 on, u32 voices);
void chip_key_states(u8 *states);                        /* of 24 voices: 0 silent, 1 sounds, 2 key let go but still heard */
s32 chip_echo_voices(s32 on, u32 voices);
void chip_voice_set(VoiceSettings *s);
void short_wait(s32 loops);                              /* the chip needs a moment between two orders */
s32 bank_program(s16 bank, s16 program, BankProgram *to);
s32 bank_tone(s16 bank, s16 program, s16 tone, BankTone *to);
s32 bank_sample_at(s16 bank, s16 sample);
void chip_echo_kind(EchoSettings *e);
s32 chip_echo(s32 on);
s32 chip_transfer_wait(s32 how);
void chip_echo_depth(EchoSettings *e);
void bank_library_start(void);
void bank_library_begin(void);
void bank_library_quiet(void);
void bank_library_end(void);
void bank_close(s16 bank);
s32 bank_open(const u8 *head, s16 bank);
s32 bank_send(const u8 *samples, s16 bank);
s16 bank_sent(s16 how);
s32 noise(void);                                         /* any number from 0 to 32767 */
u16 sample_none_at(void);                                /* where a sample would lie that is not there: 0. The check build looks where the original did, at address 4 */
void picture_time_note(void);                            /* does nothing. The original measured here how long a picture takes, for its makers; the check build still does, to stay comparable */
#endif
