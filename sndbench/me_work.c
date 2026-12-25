/* SNDBENCH on the Media Engine: the same engine object, the same frames. Compiled without libc calls and jump tables */
#include "psb.h"
#include "snd.h"
static inline uint32_t count(void) { uint32_t c; __asm__ volatile("mfc0 %0, $9" : "=r"(c)); return c; }
/* a: engine, output, chunk; returns the cycles of FRAMES frames after WARM frames */
uint32_t psb_me_work(volatile PsbMeCtl *c)
{
	Spu2 *s = (Spu2 *)(uintptr_t)c->a[0];
	int16_t *out = (int16_t *)(uintptr_t)c->a[1];
	uint32_t chunk = c->a[2];
	for (uint32_t i = 0; i < WARM && !c->exit_req; i += chunk) spu2_render48(s, out + 2 * i, chunk);
	uint32_t t = count();
	for (uint32_t i = 0; i < FRAMES && !c->exit_req; i += chunk) spu2_render48(s, out + 2 * i, chunk);
	return count() - t;
}
