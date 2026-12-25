#ifndef GMEM_H
#define GMEM_H
#include <stdint.h>
/* memories a guest window can lie in */
enum { M_RAM, M_RAMU, M_VOL, M_VOLU, M_VRAM, M_VRAMU, M_SPAD, M_SPADU, M_N };
enum { K_EMPTY, K_CHASE, K_READ, K_WRITE, K_UPDATE, K_SPR, K_OBJ, K_CONF, K_UNAL, K_LAT, K_AHEAD, K_SEQF, K_WRCDE, K_COPY, K_SET };
typedef struct {
	const char *group, *name, *var;
	uint8_t kern, mem, cold, sub;            /* sub: variant of the kernel */
	uint16_t ctl, reps;                      /* index of the control case; passes measured */
	uint32_t size, p, q, items;              /* bytes; kernel parameters; items a pass */
} Case;
#define MAXCASES 420
extern Case gm_case[MAXCASES];
extern int gm_count, gm_late;                /* cases from gm_late on use CACHE instructions: run last, own log */
void gm_build(void);
int gm_usable(const Case *c);                /* 0: volatile memory is not ours */
uint32_t gm_setup(const Case *c);            /* fills the data, returns the sum one pass must give */
uint32_t gm_run(const Case *c, uint32_t passes);     /* sum of the last pass */
uint32_t gm_verify(const Case *c);           /* wrong words in what the kernel wrote */
extern int gm_have_vol;
extern uint8_t g_ram[];
#endif
