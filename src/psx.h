/* Interfaces between the hardware parts and the host. */
#ifndef PSX_H
#define PSX_H
#include "cpu.h"
#include <stdio.h>
#define CPU_HZ 33868800u
#define FRAME_CYCLES 565045u
#define LINES 263

/* hw.c: time, events, interrupts, DMA */
enum { EV_VBLANK, EV_VBLANK_END, EV_TIMER, EV_CD_RESP, EV_CD_SECTOR, EV_CARD, EV_SPU,
       EV_DMA0, EV_DMA1, EV_DMA2, EV_DMA3, EV_DMA4, EV_DMA5, EV_DMA6, EV_COUNT };
extern u32 i_stat, i_mask;
u64 hw_now(void);
void hw_schedule(int ev, u64 cycles); void hw_schedule_next(int ev, u64 cycles); void hw_cancel(int ev);
extern int hw_keep_ticks;     /* set in the check build: interrupts stand still during a comparison and clean C looks at them seldom, and two screen interrupts must not become one */
void hw_irq(int n);                   /* raise interrupt line n */
void hw_check_irq(void);
void hw_reset(void);
void dma_mdec_ready(void);            /* MDEC has output: resume channel 1 */
extern u32 frame_count;
extern void (*hw_debug_hook)(void);   /* test runner only */

/* bios.c */
void bios_call(u32 table, u32 fn);
void bios_exception(void);
void bios_vblank(void);
void bios_card_event(void);
#define HI_MAX 4
int gpu_set_scale(int s);              /* 1 = original picture, up to HI_MAX times sharper; returns what was set */
void host_parallel(void (*fn)(int id, int n));  /* runs fn for id 0..n-1, on several threads if possible, and waits */
extern const char *hw_restart;        /* set to a program's name to restart the console with it */
void machine_reset(void);
void bios_restart(const char *program);
int bios_card_busy(void);             /* a memory card file is open */
void bios_reset(void);
void bios_unwound(void);              /* a program was left from any depth */
int bios_load(const char *path);      /* loads a program from the disc and sets its registers: entry, or 0 */
#ifdef CLEAN
void program_loaded(const char *path); void bios_next(const char *program);      /* platform/pc/run.c */
#endif
void bios_run(void);                  /* boots the game; returns only when it exits */
extern const char *card_path[2];

/* gpu.c */
extern u16 vram[512 * 1024];
void gpu_reset(void); void gpu_gp0(u32 v); void gpu_gp1(u32 v); u32 gpu_read(void); u32 gpu_stat(void);
int gpu_dma_dir(void);
void gpu_vblank(int on);
int gpu_display(u32 *out, int max, int *w, int *h); /* XRGB picture of the displayed area; 0 if blanked */

/* cdrom.c */
void cd_reset(void); u32 cd_read(u32 a); void cd_write(u32 a, u32 v); void cd_dma(u32 addr, u32 words);
void cd_response_event(void); void cd_sector_event(void);

/* mdec.c */
void mdec_reset(void); u32 mdec_read(u32 a); void mdec_write(u32 a, u32 v);
void mdec_dma_in(u32 addr, u32 words); int mdec_dma_out(u32 addr, u32 words); /* 0: not enough output yet */
u32 mdec_time(u32 words);

/* spu.c */
void spu_reset(void); u32 spu_read(u32 a); void spu_write(u32 a, u16 v);
void spu_dma(u32 addr, u32 words, int to_spu);
void spu_xa_sector(const u8 *raw); void spu_xa_reset(void); void spu_cd_volume(const u8 v[4], int mute);
void spu_event(void);

/* disc.c */
typedef int (*DiscReader)(u32 lba, u8 *out2352);
int disc_use_reader(DiscReader r, u32 sectors);
int disc_open(const char *path, char *err, int errlen);
int disc_read_raw(u32 lba, u8 *out2352);
u32 disc_sectors(void);
const char *disc_image(void);
int disc_read_many(u32 lba, u32 n, u8 *out);
void disc_close(void);
int disc_find(const char *path, u32 *lba, u32 *size);
int disc_read_file(const char *path, u8 *out, u32 max);

/* host */
extern int pad_kinds[2]; extern u8 pad_four[4]; extern int pad_real;      /* pad_real: the first controller's four bytes of steering and pedals are in pad_four */
u32 host_pad(int port);               /* bits set = pressed, PlayStation order; ~0u = nothing connected */
void host_frame(void);                /* called at each vertical blank */
void host_audio(const s16 *stereo, int frames);
void host_fatal(const char *msg);
void logf_(const char *fmt, ...);
#endif
