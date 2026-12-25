/* MEPORTBENCH: work for the GE that needs the memory bus: 480 x 272 textures of 32 bits in main RAM, drawn in columns of 32 */
#include <pspkernel.h>
#include <pspgu.h>
#include <pspge.h>
#include "psb.h"
#include "jobs.h"
#define PASSES 6
#define FB_A 0x088000u                       /* the text screen is at 0 */
typedef struct { uint16_t u, v; int16_t x, y, z; } VS;
static VS s_v[30] PSB_ALIGN64;
static uint32_t s_list[2048] PSB_ALIGN64, s_tex[512 * 272] PSB_ALIGN64;

void ge_init(void)
{
	for (uint32_t i = 0; i < 512 * 272; i++) s_tex[i] = i * 0x01030507u;
	for (int i = 0; i < 15; i++) {
		s_v[2 * i] = (VS){ (uint16_t)(i * 32), 0, (int16_t)(i * 32), 0, 0 };
		s_v[2 * i + 1] = (VS){ (uint16_t)(i * 32 + 32), 272, (int16_t)(i * 32 + 32), 272, 0 };
	}
	sceKernelDcacheWritebackInvalidateAll();
	sceGuInit();
	sceGuStart(GU_DIRECT, s_list);
	sceGuDrawBuffer(GU_PSM_8888, (void *)FB_A, 512);
	sceGuOffset(2048 - 240, 2048 - 136);
	sceGuViewport(2048, 2048, 480, 272);
	sceGuDepthMask(1);
	sceGuScissor(0, 0, 480, 272);
	sceGuEnable(GU_SCISSOR_TEST);
	sceGuDisable(GU_DEPTH_TEST);
	sceGuDisable(GU_CULL_FACE);
	sceGuDisable(GU_BLEND);
	sceGuDisable(GU_ALPHA_TEST);
	sceGuDisable(GU_LIGHTING);
	sceGuDisable(GU_CLIP_PLANES);
	sceGuDisable(GU_DITHER);
	sceGuFinish();
	sceGuSync(0, 0);
}
void ge_go(void)
{
	sceGuStart(GU_DIRECT, s_list);
	sceGuEnable(GU_TEXTURE_2D);
	sceGuTexMode(GU_PSM_8888, 0, 0, 0);
	sceGuTexImage(0, 512, 512, 512, s_tex);
	sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
	sceGuTexFilter(GU_NEAREST, GU_NEAREST);
	sceGuTexWrap(GU_CLAMP, GU_CLAMP);
	for (int i = 0; i < PASSES; i++) sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 30, 0, s_v);
	sceGuFinish();
}
int ge_busy(void) { return sceGeDrawSync(1) != 0; }
uint32_t ge_check(void)
{
	const volatile uint32_t *p = (const volatile uint32_t *)(uintptr_t)(0x44000000u + FB_A);
	uint32_t n = 0;
	sceGuSync(0, 0);
	for (uint32_t y = 0; y < 272; y += 5) for (uint32_t x = 0; x < 480; x += 3) n += ((p[y * 512 + x] ^ s_tex[y * 512 + x]) & 0xFFFFFF) != 0;
	return n;
}
void ge_term(void) { sceGuSync(0, 0); sceGuTerm(); }
