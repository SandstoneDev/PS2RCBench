/* GSGEBENCH: PS2 textures and palettes to the GE's formats. Written for this bench from the public descriptions of the GS
   memory layout. "gs" sources are 4- or 8-bit textures as games upload them: rearranged so that a 32-bit transfer
   (PSMCT32) puts every texel where the GS expects it. */
#include "psb.h"
#include "gsge.h"
#define K PSB_NOIPA __attribute__((aligned(64), optimize("no-tree-loop-distribute-patterns")))
uint8_t g_tmp[256 * 256] PSB_ALIGN64;
static uint16_t s_t8[256] PSB_ALIGN64, s_t4[512] PSB_ALIGN64;
static uint8_t s_t4blk[32];

/* ---- linear to the GE's blocks of 16 bytes x 8 rows */
K void swz_naive(uint8_t *d, const uint8_t *s, uint32_t wb, uint32_t h)
{
	for (uint32_t y = 0; y < h; y++)
		for (uint32_t x = 0; x < wb; x++) d[(y & ~7u) * wb + (x & ~15u) * 8 + (y & 7) * 16 + (x & 15)] = s[y * wb + x];
}
K void swz_words(uint8_t *d, const uint8_t *s, uint32_t wb, uint32_t h)
{
	uint32_t *o = (uint32_t *)(void *)d;
	for (uint32_t y = 0; y < h; y += 8, s += 8 * wb)
		for (uint32_t x = 0; x < wb; x += 16) {
			const uint32_t *p = (const uint32_t *)(const void *)(s + x);
			for (int r = 0; r < 8; r++, p += wb / 4, o += 4) {
				uint32_t a = p[0], b = p[1], c = p[2], e = p[3];
				o[0] = a; o[1] = b; o[2] = c; o[3] = e;
			}
		}
}
/* a GE block is two cache lines: CACHE 0x18 allocates them without reading the old contents */
K void swz_vfpu(uint8_t *d, const uint8_t *s, uint32_t wb, uint32_t h)
{
	for (uint32_t y = 0; y < h; y += 8, s += 8 * wb)
		for (uint32_t x = 0; x < wb; x += 16, d += 128) {
			const uint8_t *p = s + x;
			__asm__ volatile(
				"lv.q C000, 0(%0)\n addu %0, %0, %2\n lv.q C010, 0(%0)\n addu %0, %0, %2\n lv.q C020, 0(%0)\n addu %0, %0, %2\n"
				"lv.q C030, 0(%0)\n addu %0, %0, %2\n lv.q C100, 0(%0)\n addu %0, %0, %2\n lv.q C110, 0(%0)\n addu %0, %0, %2\n"
				"lv.q C120, 0(%0)\n addu %0, %0, %2\n lv.q C130, 0(%0)\n cache 0x18, 0(%1)\n cache 0x18, 64(%1)\n"
				"sv.q C000, 0(%1)\n sv.q C010, 16(%1)\n sv.q C020, 32(%1)\n sv.q C030, 48(%1)\n"
				"sv.q C100, 64(%1)\n sv.q C110, 80(%1)\n sv.q C120, 96(%1)\n sv.q C130, 112(%1)\n"
				: "+r"(p) : "r"(d), "r"(wb) : "memory");
		}
}

/* ---- 8-bit texel x, y of a texture w wide: byte offset in the uploaded data */
static inline uint32_t t8_at(uint32_t x, uint32_t y, uint32_t w)
{
	uint32_t swap = (((y + 2) >> 2) & 1) * 4, row = (((y & ~3u) >> 1) + (y & 1)) & 7;
	return (y & ~15u) * w + (x & ~15u) * 2 + row * w * 2 + ((x + swap) & 7) * 4 + ((y >> 1) & 1) + ((x >> 2) & 2);
}
K void t8_gs_2pass(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h)
{
	for (uint32_t y = 0; y < h; y++)
		for (uint32_t x = 0; x < w; x++) g_tmp[y * w + x] = s[t8_at(x, y, w)];
	swz_words(d, g_tmp, w, h);
}
K void t8_gs_table(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h)
{
	for (uint32_t y = 0; y < h; y += 8)
		for (uint32_t x = 0; x < w; x += 16) {
			const uint8_t *p = s + (y & ~15u) * w + x * 2;
			const uint16_t *t = s_t8 + (y & 8) * 16;
			for (int i = 0; i < 32; i++, t += 4, d += 4)
				*(uint32_t *)(void *)d = (uint32_t)p[t[0]] | (uint32_t)p[t[1]] << 8 | (uint32_t)p[t[2]] << 16 | (uint32_t)p[t[3]] << 24;
		}
}
/* four source words hold four 4-texel groups of two rows: a 4 x 4 byte transposition */
#define TR(a, b, c, e, r0, r1, r2, r3) do { \
	uint32_t p_ = (a & M) | (b & M) << 8, q_ = (c & M) | (e & M) << 8, u_ = (a >> 8 & M) | (b & ~M), v_ = (c >> 8 & M) | (e & ~M); \
	r0 = (p_ & 0xFFFF) | q_ << 16; r2 = p_ >> 16 | (q_ & 0xFFFF0000u); r1 = (u_ & 0xFFFF) | v_ << 16; r3 = u_ >> 16 | (v_ & 0xFFFF0000u); } while (0)
K void t8_gs_words(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h)
{
	const uint32_t M = 0x00FF00FFu;
	for (uint32_t y = 0; y < h; y += 8)
		for (uint32_t x = 0; x < w; x += 16, d += 128) {
			const uint32_t *p = (const uint32_t *)(const void *)(s + (y & ~15u) * w + x * 2 + (y & 8) * w);
			for (uint32_t r = 0; r < 4; r++, p += w / 2) {
				uint32_t a0, a1, a2, a3, b0, b1, b2, b3;
				uint32_t *o = (uint32_t *)(void *)(d + (r & 2) * 32 + (r & 1) * 16);
				TR(p[0], p[1], p[2], p[3], a0, a1, a2, a3);
				TR(p[4], p[5], p[6], p[7], b0, b1, b2, b3);
				if (r & 2) { uint32_t t; t = a0; a0 = b0; b0 = t; t = a1; a1 = b1; b1 = t; t = a2; a2 = b2; b2 = t; t = a3; a3 = b3; b3 = t; }
				o[0] = a0; o[1] = b0; o[2] = a2; o[3] = b2;
				o[8] = b1; o[9] = a1; o[10] = b3; o[11] = a3;
			}
		}
}

/* ---- 4-bit: the 32 x 16 block (256 bytes) is the 8 x 8 block of the 32-bit upload, at another place of the page */
static const uint8_t B32[4][8] = { { 0, 1, 4, 5, 16, 17, 20, 21 }, { 2, 3, 6, 7, 18, 19, 22, 23 }, { 8, 9, 12, 13, 24, 25, 28, 29 }, { 10, 11, 14, 15, 26, 27, 30, 31 } };
static const uint8_t B4[8][4] = { { 0, 2, 8, 10 }, { 1, 3, 9, 11 }, { 4, 6, 12, 14 }, { 5, 7, 13, 15 }, { 16, 18, 24, 26 }, { 17, 19, 25, 27 }, { 20, 22, 28, 30 }, { 21, 23, 29, 31 } };
static const uint8_t C32[2][8] = { { 0, 1, 4, 5, 8, 9, 12, 13 }, { 2, 3, 6, 7, 10, 11, 14, 15 } };
/* nibble address of texel x, y (x < 32, y < 16) in its block */
static uint32_t c4(uint32_t x, uint32_t y)
{
	static const uint8_t X[8] = { 0, 8, 32, 40, 64, 72, 96, 104 };
	uint32_t c = y >> 2, r = y & 3, a = X[x & 7];
	if ((r >> 1 ^ c) & 1) a = X[(x & 7) ^ 4];
	return c * 128 + a + (x >> 3) * 2 + (r & 1) * 16 + (r >> 1);
}
void gs_tables(uint32_t w)
{
	uint8_t at[64];                              /* word of a block -> its place in the 32-bit upload */
	for (uint32_t y = 0; y < 16; y++) for (uint32_t x = 0; x < 16; x++) s_t8[y * 16 + x] = (uint16_t)t8_at(x, y, w);
	for (uint32_t y = 0; y < 8; y++) for (uint32_t x = 0; x < 8; x++) at[(y >> 1) * 16 + C32[y & 1][x]] = (uint8_t)(y * 8 + x);
	for (uint32_t y = 0; y < 16; y++)
		for (uint32_t x = 0; x < 32; x++) {
			uint32_t n = c4(x, y), p = at[n >> 3];
			s_t4[y * 32 + x] = (uint16_t)(((p >> 3) * w * 2 + (p & 7) * 4) * 2 + (n & 7));   /* nibble offset, rows of w / 2 words */
		}
	for (uint32_t y = 0; y < 8; y++)
		for (uint32_t x = 0; x < 4; x++)
			for (uint32_t k = 0; k < 32; k++) if (B32[k >> 3][k & 7] == B4[y][x]) s_t4blk[y * 4 + x] = (uint8_t)k;
}
K void t4_gs_table(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h)
{
	for (uint32_t y = 0; y < h; y += 8)
		for (uint32_t x = 0; x < w; x += 32) {
			uint32_t k = s_t4blk[(y >> 4 & 7) * 4 + (x >> 5 & 3)];
			const uint8_t *p = s + (y >> 7) * 32 * w * 2 + (x >> 7) * 256 + (k >> 3) * 8 * w * 2 + (k & 7) * 32;
			const uint16_t *t = s_t4 + (y & 8) * 32;
			for (int i = 0; i < 32; i++, d += 4) {
				uint32_t v = 0;
				for (int j = 0; j < 32; j += 4, t++) v |= (uint32_t)(p[*t >> 1] >> (*t & 1) * 4 & 15) << j;
				*(uint32_t *)(void *)d = v;
			}
		}
}

/* ---- colours: alpha 128 is 1.0 on the PS2, 255 on the PSP */
static inline uint32_t fix(uint32_t c)
{
	uint32_t a = c >> 24;
	a = a >= 128 ? 255 : a * 2;
	return (c & 0xFFFFFFu) | a << 24;
}
static inline uint32_t to5551(uint32_t c) { return (c >> 3 & 31) | (c >> 6 & 0x3E0) | (c >> 9 & 0x7C00) | (c >> 24 >= 64) << 15; }
static inline uint32_t to4444(uint32_t c)
{
	uint32_t a = c >> 27;
	return (c >> 4 & 15) | (c >> 8 & 0xF0) | (c >> 12 & 0xF00) | (a > 15 ? 15 : a) << 12;
}
K void ct32_8888(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h)
{
	uint32_t *o = (uint32_t *)(void *)d;
	for (uint32_t y = 0; y < h; y += 8, s += 32 * w)
		for (uint32_t x = 0; x < w; x += 4) {
			const uint32_t *p = (const uint32_t *)(const void *)s + x;
			for (int r = 0; r < 8; r++, p += w, o += 4) { o[0] = fix(p[0]); o[1] = fix(p[1]); o[2] = fix(p[2]); o[3] = fix(p[3]); }
		}
}
K void ct32_5551(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h)
{
	uint32_t *o = (uint32_t *)(void *)d;
	for (uint32_t y = 0; y < h; y += 8, s += 32 * w)
		for (uint32_t x = 0; x < w; x += 8) {
			const uint32_t *p = (const uint32_t *)(const void *)s + x;
			for (int r = 0; r < 8; r++, p += w, o += 4)
				for (int k = 0; k < 4; k++) o[k] = to5551(p[2 * k]) | to5551(p[2 * k + 1]) << 16;
		}
}
/* 256 colours in CSM1 order: in every 32, entries 8-15 and 16-23 are exchanged */
#define CLUT(expr) for (uint32_t b = 0; b < 256; b += 32, s += 32, d += 32) \
	for (uint32_t i = 0; i < 8; i++) { uint32_t c; c = s[i]; d[i] = expr; c = s[i + 16]; d[i + 8] = expr; c = s[i + 8]; d[i + 16] = expr; c = s[i + 24]; d[i + 24] = expr; }
K void clut_8888(uint32_t *d, const uint32_t *s) { CLUT(fix(c)) }
K void clut_4444(uint16_t *d, const uint32_t *s) { CLUT((uint16_t)to4444(c)) }
K void clut_5551(uint16_t *d, const uint32_t *s) { CLUT((uint16_t)to5551(c)) }
