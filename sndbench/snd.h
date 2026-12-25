#ifndef SND_H
#define SND_H
#include <stdint.h>
#include "spu2_lite.h"
#define FRAMES 1024                          /* 48 kHz stereo frames of one measured pass, 21.3 ms of sound */
#define WARM 256
#define SPURAM 0x30000                       /* the part of SPU RAM the voices use */
#define BLOCKS 64                            /* ADPCM blocks of one decoding pass */

/* mix.c: a second renderer for voices with constant volume and envelope, the common case */
typedef struct { float dec[28]; float older, old, pad[2]; } FVoice;                  /* the VFPU version's decoder state */
void mx_adpcm(const uint8_t *src, int16_t *dst, int32_t *h1, int32_t *h2);          /* = spu2_adpcm_block, bit for bit */
void mx_adpcm_vfpu(const uint8_t *src, float *dst, float *hist);                    /* hist[0] older, [1] old */
void mx_tables(void);
void mx_render(Spu2 *s, int16_t *out, uint32_t n);                                  /* n <= 256 */
void mx_render_vfpu(Spu2 *s, FVoice *f, int16_t *out, uint32_t n);
void mx_fvoices(const Spu2 *s, FVoice *f);

/* cases.c */
enum { K_EMPTY, K_ADPCM, K_ENGINE, K_MIX, K_MIXV };
enum { V_HOLD, V_SWEEP, V_DECAY };
typedef struct { const char *group, *name, *var; uint8_t kern, sub, kind, voices; uint16_t ctl, reps; uint32_t pitch, chunk, opt, items; } Case;
enum { O_LIMIT = 0xFF, O_STATE = 0x100, O_NEAREST = 0x200, O_441 = 0x400 };          /* opt: mix_limit | flags */
#define MAXCASES 64
extern Case sn_case[MAXCASES];
extern int sn_count;
extern uint8_t g_ram[];
extern Spu2 g_spu;
extern int16_t g_out[];
void sn_make_ram(void);                      /* synthetic tones and noise, encoded as ADPCM */
void sn_build(void);
void sn_voices(Spu2 *s, uint32_t n, int kind, uint32_t pitch);
void sn_setup(const Case *c);                /* also renders WARM frames */
void sn_run(const Case *c, uint32_t n);
int sn_verify(const Case *c, uint32_t *worst);   /* wrong values; *worst = largest difference of a sample */
#endif
