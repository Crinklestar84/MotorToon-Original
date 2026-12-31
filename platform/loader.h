/* PS1: boot/boot.exe. Its own copies of Sony's library and of the system calls; see platform/ps1/loader.c */
void loader_system_get(s32 *events, s32 *tasks, s32 *stack); void loader_system_set(s32 events, s32 tasks, s32 stack);
void loader_interrupts_start(void); void loader_interrupts_stop(void); void loader_interrupts_off(void); void loader_code_changed(void);
s32 loader_disc_start(void); void loader_disc_stop(void);
s32 loader_disc_order(s32 what, const u8 *with, u8 *answer); s32 loader_disc_ask(s32 what, const u8 *with, u8 *answer);
s32 loader_disc_read(s32 sectors, void *to, s32 how); s32 loader_disc_read_wait(s32 how, u8 *answer);
u8 *loader_disc_place(s32 sector, u8 *to); s32 loader_sector_of(const u8 *place); void *loader_file_find(DiscFile *f, const char *path);
void loader_pads_start(void); void loader_pads_stop(void);
void loader_sounds_start(void); void loader_sounds_finish(void); void loader_disc_sound(s8 from, s8 what, s8 on); void loader_disc_volume(s8 from, s16 left, s16 right);
void *loader_copy(void *to, const void *from, s32 size); void *loader_fill(void *to, s32 value, s32 size); s32 loader_text_length(const char *t);
void loader_program_go(s32 count, const char *const *words, u32 start, u32 stack, u32 globals);
/* the program itself */
void loader_system_again(void); s32 loader_read(void *to, s32 sector, s32 count); s32 loader_find(const char *name);
void loader_run(const char *name, s32 tasks, s32 events, s32 stack); void loader_main(s32 count, const char **words);
