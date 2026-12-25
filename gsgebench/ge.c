/* GSGEBENCH: the GE's own time. Every case is a list built beforehand; a frame list CALLs it several times and is timed from
   its start until the GE has drawn everything. The CPU only waits. */
#include <pspkernel.h>
#include <pspgu.h>
#include <pspdmac.h>
#include <string.h>
#include "psb.h"
#include "gsge.h"
#include "ge.h"
#define FB_A 0x088000u                       /* VRAM offsets: 512 x 272 x 32 bit each; the text screen is at 0 */
#define FB_B 0x110000u
#define HALF 0x198000u                       /* 256 x 136 x 32 bit */
#define TEXV 0x1C0000u
#define VRAM(o) ((void *)(uintptr_t)(0x04000000u + (o)))
#define FBW (512 * 272)
enum { G_GEOM, G_FRAME, G_FX };
enum { F_16B, F_12B, F_LIST, F_DEGEN };
enum { X_FLAT, X_COPY, X_LINEAR, X_ADD, X_DOWN, X_UP };
GeCase ge_case[MAXGE];
int ge_count;
static uint8_t s_vtx[NMESH * NV * 36] PSB_ALIGN64;
static uint32_t s_list[8192] PSB_ALIGN64, s_main[2048] PSB_ALIGN64;
static uint32_t s_src[FBW] PSB_ALIGN64, s_got[FBW] PSB_ALIGN64;
static int s_told;
static uint16_t s_clut[256] PSB_ALIGN64;
typedef struct { uint16_t u, v; int16_t x, y, z; } VS;

static int add(const char *n, const char *v, int kind, int sub, uint32_t p, uint32_t calls, int bpp, int ctl)
{
	ge_case[ge_count] = (GeCase){ n, v, kind, sub, p, calls, bpp, ctl < 0 ? ge_count : ctl };
	return ge_count++;
}
void ge_build(void)
{
	int k;
	ge_count = 0;
	for (uint32_t s = 64; s >= 8; s /= 2) {
		k = ge_count;
		add("128 meshes", "strips 16 bytes", G_GEOM, F_16B, s, 8, 32, k + 1);
		add("128 meshes", "strips 12 bytes", G_GEOM, F_12B, s, 8, 32, k + 1);
		add("128 meshes", "one list 12 bytes", G_GEOM, F_LIST, s, 8, 32, k + 1);
		add("128 meshes", "degenerate strip 12 bytes", G_GEOM, F_DEGEN, s, 8, 32, k + 1);
	}
	k = add("frame commands", "inline", G_FRAME, B_CACHED, 16, 8, 32, -1);
	add("frame commands", "CALL per mesh", G_FRAME, B_CALL, 16, 8, 32, k);
	for (int bpp = 32; bpp >= 16; bpp -= 16) {
		k = ge_count;
		add("full screen", "flat colour", G_FX, X_FLAT, 480, 8, bpp, k + 1);
		add("full screen", "copy", G_FX, X_COPY, 480, 8, bpp, k + 1);
		for (uint32_t w = 128; w >= 16; w /= 2) add("full screen", "copy", G_FX, X_COPY, w, 8, bpp, k + 1);
		add("full screen", "copy bilinear", G_FX, X_LINEAR, 480, 8, bpp, k + 1);
		add("full screen", "copy bilinear", G_FX, X_LINEAR, 32, 8, bpp, k + 1);
		add("full screen", "add bilinear", G_FX, X_ADD, 32, 8, bpp, k + 1);
		add("full screen", "to half size", G_FX, X_DOWN, 480, 8, bpp, k + 1);
		add("full screen", "to half size", G_FX, X_DOWN, 32, 8, bpp, k + 1);
		add("full screen", "add from half size", G_FX, X_UP, 480, 8, bpp, k + 1);
		add("full screen", "add from half size", G_FX, X_UP, 32, 8, bpp, k + 1);
	}
}

static void begin(void) { sceGuStart(GU_DIRECT, s_main); }
static void end(void) { sceGuFinish(); sceGuSync(0, 0); }
static void target(uint32_t ofs, int psm)
{
	sceGuDrawBufferList(psm, (void *)(uintptr_t)ofs, ofs == HALF ? 256 : 512);
}
static void state3d(void)
{
	begin();
	target(FB_A, GU_PSM_8888);
	sceGuEnable(GU_TEXTURE_2D);
	sceGuClutMode(GU_PSM_4444, 0, 255, 0);
	sceGuClutLoad(16, s_clut);
	sceGuTexMode(GU_PSM_T8, 0, 0, 1);
	sceGuTexImage(0, 64, 64, 64, VRAM(TEXV));
	sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
	sceGuTexFilter(GU_LINEAR, GU_LINEAR);
	sceGuTexWrap(GU_REPEAT, GU_REPEAT);
	sceGuTexScale(8.0f, 8.0f);                       /* PS2 coordinates: 4096 = 1.0; the GE's 16 bits: 32768 = 1.0 */
	sceGuTexOffset(0, 0);
	end();
}
void ge_init(void)
{
	static ScePspFMatrix4 id, pr;
	memset(&id, 0, sizeof id);
	id.x.x = id.y.y = id.z.z = id.w.w = 1;
	pr = id;
	pr.x.x = 2.0f / 480;
	pr.y.y = -2.0f / 272;
	pr.w.x = -1;
	pr.w.y = 1;
	/* a texture in the GS's order, through this bench's own converters */
	for (uint32_t i = 0; i < 64 * 64; i++) g_in[i] = (uint8_t)(i * 7 ^ i >> 5);
	for (uint32_t i = 0; i < 256; i++) ((uint32_t *)(void *)(g_in + 8192))[i] = (i * 0x10305u & 0xFFFFFFu) | 0x80404040u;
	t8_gs_words(g_dst, g_in, 64, 64);
	clut_4444(s_clut, (const uint32_t *)(const void *)(g_in + 8192));
	sceKernelDcacheWritebackInvalidateAll();
	sceDmacMemcpy(VRAM(TEXV), g_dst, 64 * 64);
	sceGuInit();
	begin();
	sceGuDrawBuffer(GU_PSM_8888, (void *)FB_A, 512);
	sceGuOffset(2048 - 240, 2048 - 136);
	sceGuViewport(2048, 2048, 480, 272);
	sceGuDepthRange(65535, 0);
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
	sceGuShadeModel(GU_SMOOTH);
	sceGuSetMatrix(GU_PROJECTION, &pr);
	sceGuSetMatrix(GU_VIEW, &id);
	sceGuSetMatrix(GU_MODEL, &id);
	sceGuSetMatrix(GU_TEXTURE, &id);
	end();
}
void ge_term(void) { sceGuTerm(); }

/* n columns of w pixels; the texture runs over sw x sh texels */
static void columns(uint32_t w, uint32_t dw, uint32_t dh, uint32_t sw, uint32_t sh)
{
	uint32_t n = (dw + w - 1) / w;
	VS *v = (VS *)(void *)s_vtx;
	for (uint32_t i = 0; i < n; i++, v += 2) {
		uint32_t a = i * w, b = a + w > dw ? dw : a + w;
		v[0] = (VS){ (uint16_t)(a * sw / dw), 0, (int16_t)a, 0, 0 };
		v[1] = (VS){ (uint16_t)(b * sw / dw), (uint16_t)sh, (int16_t)b, (int16_t)dh, 0 };
	}
	sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, (int)(2 * n), 0, s_vtx);
}
static void fx(const GeCase *c)
{
	int psm = c->bpp == 32 ? GU_PSM_8888 : GU_PSM_5650, half = c->sub == X_DOWN, up = c->sub == X_UP, lin = c->sub >= X_LINEAR;
	sceGuStart(GU_CALL, s_list);
	target(half ? HALF : FB_B, psm);
	if (c->sub == X_FLAT) { sceGuDisable(GU_TEXTURE_2D); sceGuColor(0xFF506070u); }
	else {
		sceGuEnable(GU_TEXTURE_2D);
		sceGuTexMode(psm, 0, 0, 0);
		sceGuTexImage(0, up ? 256 : 512, up ? 256 : 512, up ? 256 : 512, VRAM(up ? HALF : FB_A));
		sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
		sceGuTexFilter(lin ? GU_LINEAR : GU_NEAREST, lin ? GU_LINEAR : GU_NEAREST);
		sceGuTexWrap(GU_CLAMP, GU_CLAMP);
	}
	if (c->sub == X_ADD || up) { sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x808080, 0xFFFFFF); }
	columns(c->p, half ? 240 : 480, half ? 136 : 272, up ? 240 : 480, up ? 136 : 272);
	sceGuDisable(GU_BLEND);
	sceGuFinish();
}
static void geometry(const GeCase *c)
{
	uint32_t *l = s_list;
	mesh_setup(c->p);
	if (c->kind == G_FRAME) l = build(c->sub, l);
	else for (uint32_t m = 0; m < NMESH; m++) {
		void *v = s_vtx + m * NV * 36;
		uint32_t n;
		l = cmd_world(l, g_world[m]);
		if (c->sub == F_16B) { cv_naive(v, &g_src[m]); l = cmd_mesh(l, &g_src[m], v, VT_16); }
		else if (c->sub == F_12B) { cv_packed(v, &g_src[m]); l = cmd_mesh(l, &g_src[m], v, VT_12); }
		else if (c->sub == F_LIST) { n = cv_list(v, &g_src[m]); l = cmd_one(l, v, VT_12, 3, n); }
		else { n = cv_degen(v, &g_src[m]); l = cmd_one(l, v, VT_12, 4, n); }
	}
	*l = 0x0B000000u;                                /* RET */
}
/* the CPU sees VRAM only through the DMAC: fast, and an emulator notices it */
static void put_vram(uint32_t ofs, const void *p, uint32_t n)
{
	sceKernelDcacheWritebackRange(p, n);
	sceDmacMemcpy(VRAM(ofs), p, n);
}
/* not sceGuClear: it takes its size from sceGuDispBuffer, which is never called here */
static void clear(uint32_t ofs, uint32_t n)
{
	memset(s_got, 0, n);
	put_vram(ofs, s_got, n);
}
static uint32_t drawn(uint32_t ofs, uint32_t w, uint32_t h, uint32_t stride, uint32_t mask)
{
	uint32_t n = 0;
	sceKernelDcacheWritebackInvalidateRange(s_got, stride * h * 4);
	sceDmacMemcpy(s_got, VRAM(ofs), stride * h * 4);
	sceKernelDcacheInvalidateRange(s_got, stride * h * 4);
	for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) n += (s_got[y * stride + x] & mask) != 0;
	return n;
}
/* microseconds a pass of the same frame list with nothing in it */
double ge_empty(void)
{
	s_list[0] = 0x0B000000u;
	sceKernelDcacheWritebackInvalidateAll();
	uint32_t t = psb_us();
	begin();
	for (uint32_t i = 0; i < 8; i++) sceGuCallList(s_list);
	end();
	return (psb_us() - t) / 8.0;
}
/* microseconds of one pass; *px = words of the target that are not black (geometry: pixels), *bad = wrong ones */
double ge_run(const GeCase *c, uint32_t *px, uint32_t *bad)
{
	uint32_t w = c->bpp == 32 ? 480 : 240, st = c->bpp == 32 ? 512 : 256, n = 0;
	*bad = 0;
	if (c->kind == G_FX) {
		/* the source: a pattern the CPU writes, the same for every case */
		for (uint32_t y = 0; y < 272; y++) for (uint32_t x = 0; x < 512; x++) s_src[y * 512 + x] = (x * 0x01030507u + y * 0x07010B03u) | 0x08210821u;
		put_vram(HALF, s_src, 256 * 136 * 4);
		put_vram(FB_A, s_src, sizeof s_src);
		fx(c);
	} else {
		geometry(c);
		clear(FB_A, sizeof s_got);
	}
	if (c->kind == G_FX) c->sub == X_DOWN ? clear(HALF, 256 * 136 * 4) : clear(FB_B, sizeof s_got);
	sceKernelDcacheWritebackInvalidateAll();
	if (c->kind != G_FX) state3d();
	uint32_t t = psb_us();
	begin();
	for (uint32_t i = 0; i < c->calls; i++) sceGuCallList(s_list);
	end();
	t = psb_us() - t;
	sceKernelDcacheWritebackInvalidateAll();
	if (c->kind != G_FX) *px = drawn(FB_A, 480, 272, 512, 0xFFFFFFu);
	else if (c->sub == X_DOWN) {
		*px = drawn(HALF, w / 2, 136, st / 2, c->bpp == 32 ? 0xFFFFFFu : ~0u);
		*bad = w / 2 * 136 - *px;
	}
	else {
		*px = drawn(FB_B, w, 272, st, c->bpp == 32 ? 0xFFFFFFu : ~0u);
		if (*px != w * 272) *bad = w * 272 - *px;
		/* PPSSPP scales a 32-bit frame to its own resolution and mixes neighbours: only the PSP is compared exactly */
		if (c->sub == X_COPY && !(psb_emulator && c->bpp == 32))
			for (uint32_t y = 0; y < 272; y++)
				for (uint32_t x = 0; x < w; x++) {
					uint32_t a = s_src[y * st + x], b = s_got[y * st + x];
					if (!((a ^ b) & (c->bpp == 32 ? 0xFFFFFFu : ~0u))) continue;
					if (n++ < 4 && s_told < 12) { s_told++; psb_log("first wrong pixels: x %u y %u is %08x want %08x\n", (unsigned)x, (unsigned)y, (unsigned)b, (unsigned)a); }
				}
		*bad += n;
	}
	if (!*px) *bad = 1;
	return (double)t / c->calls;
}
