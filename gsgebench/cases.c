/* GSGEBENCH: the CPU cases, their inputs and the check of the results by slow reference code. No system calls except the
   cache write-back in main.c: tools/check_gsge.py runs all of it on the PC. */
#include <string.h>
#include "psb.h"
#include "gsge.h"
uint8_t g_dst[256 * 256 * 4] PSB_ALIGN64, g_in[256 * 256 * 4] PSB_ALIGN64;
uint32_t g_cmd[8192] PSB_ALIGN64, g_cmd_n;
Case gs_case[MAXCASES];
int gs_count;
extern void gs_writeback(const void *p, uint32_t n);      /* main.c */

static int add(const char *g, const char *n, const char *v, int kern, int sub, int cold, uint32_t w, uint32_t h, uint32_t strip, uint32_t items, int ctl)
{
	gs_case[gs_count] = (Case){ g, n, v, (uint8_t)kern, (uint8_t)sub, (uint8_t)cold, 0, (uint16_t)(ctl < 0 ? gs_count : ctl), (uint16_t)(cold ? 2 : 8), w, h, strip, items };
	return gs_count++;
}
void gs_build_table(void)
{
	static const char *const SW[3] = { "byte by byte", "words", "vfpu" };
	static const char *const GS[3] = { "two passes", "table", "words" };
	static const char *const CL[3] = { "8888", "4444", "5551" };
	static const char *const ME[4] = { "16 bytes", "12 bytes", "list", "degenerate" };
	static const char *const BU[B_N] = { "convert every frame", "cached vertices", "cached list", "lookup + cached list", "lookup + checksum" };
	int k;
	gs_count = 0;
	add("empty", "empty", "hot", K_EMPTY, 0, 0, 0, 0, 0, 1, -1);
	add("empty", "empty", "cold", K_EMPTY, 0, 1, 0, 0, 0, 1, -1);
	for (uint32_t w = 64; w <= 256; w *= 2) {
		k = gs_count;
		for (int v = 0; v < 3; v++) add("tex", "T8 linear", SW[v], K_SWZ, v, 1, w, w, 0, w * w, k + 1);
		k = gs_count;
		for (int v = 0; v < 3; v++) add("tex", "T8 from GS order", GS[v], K_T8GS, v, 1, w, w, 0, w * w, k);
	}
	for (uint32_t w = 128; w <= 256; w *= 2) {
		k = gs_count;
		for (int v = 1; v < 3; v++) add("tex", "T4 linear", SW[v], K_SWZ, v, 1, w / 2, w, 0, w * w, k);
		add("tex", "T4 from GS order", "table", K_T4GS, 0, 1, w, w, 0, w * w, k);
	}
	k = gs_count;
	add("tex", "CT32", "8888", K_CT32, 0, 1, 128, 128, 0, 128 * 128, k);
	add("tex", "CT32", "5551", K_CT32, 1, 1, 128, 128, 0, 128 * 128, k);
	k = gs_count;
	for (int v = 0; v < 3; v++) add("clut", "256 colours", CL[v], K_CLUT, v, 1, 0, 0, 0, 256, k);
	for (uint32_t st = 64; st >= 8; st /= 2) {
		k = gs_count;
		for (int v = 0; v < 4; v++) add("mesh", "convert", ME[v], K_MESH, v, 1, 0, 0, st, NV * NMESH, k + 1);
	}
	for (int cold = 1; cold >= 0; cold--) {
		k = gs_count;
		for (int v = 0; v < B_N; v++) add("frame", "128 meshes", BU[v], K_BUILD, v, cold, 0, 0, 16, NMESH, k);
	}
}

static uint32_t pat(uint32_t i) { return i * 0x9E3779B1u ^ i >> 7; }
static uint32_t bytes_in(const Case *c)
{
	return c->kern == K_CT32 ? c->w * c->h * 4 : c->kern == K_CLUT ? 1024 : c->kern == K_T4GS ? c->w * c->h / 2 : c->w * c->h;
}
void gs_setup(const Case *c)
{
	if (c->kern == K_EMPTY) return;
	if (c->kern >= K_MESH) { mesh_setup(c->strip); memset(g_ring, 0, sizeof g_ring); memset(g_dst, 0, sizeof g_dst); return; }
	uint32_t *w = (uint32_t *)(void *)g_in, n = bytes_in(c) / 4;
	for (uint32_t i = 0; i < n; i++) w[i] = pat(i);
	memset(g_dst, 0, c->w * c->h + 1024);
	if (c->kern == K_T8GS || c->kern == K_T4GS) gs_tables(c->w);
}

/* converted meshes go to g_dst, one after the other */
static uint32_t slot_bytes(const Case *c) { return c->sub == 0 ? NV * 16 : c->sub == 2 ? NV * 36 : NV * 24; }
PSB_NOIPA void gs_run(const Case *c, uint32_t n)
{
	static void (*const SW[3])(uint8_t *, const uint8_t *, uint32_t, uint32_t) = { swz_naive, swz_words, swz_vfpu };
	static void (*const T8[3])(uint8_t *, const uint8_t *, uint32_t, uint32_t) = { t8_gs_2pass, t8_gs_table, t8_gs_words };
	do {
		switch (c->kern) {
		case K_SWZ: SW[c->sub](g_dst, g_in, c->w, c->h); break;
		case K_T8GS: T8[c->sub](g_dst, g_in, c->w, c->h); break;
		case K_T4GS: t4_gs_table(g_dst, g_in, c->w, c->h); break;
		case K_CT32: (c->sub ? ct32_5551 : ct32_8888)(g_dst, g_in, c->w, c->h); break;
		case K_CLUT:
			if (c->sub == 0) clut_8888((uint32_t *)(void *)g_dst, (const uint32_t *)(const void *)g_in);
			else (c->sub == 1 ? clut_4444 : clut_5551)((uint16_t *)(void *)g_dst, (const uint32_t *)(const void *)g_in);
			break;
		case K_MESH: {
			/* 128 KB at most: 256 KB of g_dst are enough for lists of 64 meshes, so the slots are used twice */
			uint32_t b = slot_bytes(c);
			for (uint32_t m = 0; m < NMESH; m++) {
				void *d = g_dst + (m & 63) * b;
				if (c->sub == 0) cv_naive(d, &g_src[m]);
				else if (c->sub == 1) cv_packed(d, &g_src[m]);
				else if (c->sub == 2) cv_list(d, &g_src[m]);
				else cv_degen(d, &g_src[m]);
			}
			break;
		}
		case K_BUILD: {
			uint32_t *e = build(c->sub, g_cmd);
			g_cmd_n = e ? (uint32_t)(e - g_cmd) : 0;
			if (c->sub == B_REBUILD) gs_writeback(g_ring, sizeof g_ring);
			gs_writeback(g_cmd, g_cmd_n * 4);
			break;
		}
		default: break;
		}
	} while (--n);
}

/* ---- slow references, texel by texel, from the GS address tables */
static const uint8_t R8[4][16] = {
	{ 0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54 }, { 8, 12, 24, 28, 40, 44, 56, 60, 10, 14, 26, 30, 42, 46, 58, 62 },
	{ 33, 37, 49, 53, 1, 5, 17, 21, 35, 39, 51, 55, 3, 7, 19, 23 }, { 41, 45, 57, 61, 9, 13, 25, 29, 43, 47, 59, 63, 11, 15, 27, 31 } };
static const uint8_t R4[4][32] = {
	{ 0, 8, 32, 40, 64, 72, 96, 104, 2, 10, 34, 42, 66, 74, 98, 106, 4, 12, 36, 44, 68, 76, 100, 108, 6, 14, 38, 46, 70, 78, 102, 110 },
	{ 16, 24, 48, 56, 80, 88, 112, 120, 18, 26, 50, 58, 82, 90, 114, 122, 20, 28, 52, 60, 84, 92, 116, 124, 22, 30, 54, 62, 86, 94, 118, 126 },
	{ 65, 73, 97, 105, 1, 9, 33, 41, 67, 75, 99, 107, 3, 11, 35, 43, 69, 77, 101, 109, 5, 13, 37, 45, 71, 79, 103, 111, 7, 15, 39, 47 },
	{ 81, 89, 113, 121, 17, 25, 49, 57, 83, 91, 115, 123, 19, 27, 51, 59, 85, 93, 117, 125, 21, 29, 53, 61, 87, 95, 119, 127, 23, 31, 55, 63 } };
static uint32_t block_xy(uint32_t bx, uint32_t by)        /* the block number of the 32-bit and 8-bit pages */
{
	return (bx & 1) | (by & 1) << 1 | (bx & 2) << 1 | (by & 2) << 2 | (bx & 4) << 2;
}
static uint32_t block4_xy(uint32_t bx, uint32_t by) { return (by & 1) | (bx & 1) << 1 | (by & 2) << 1 | (bx & 2) << 2 | (by & 4) << 2; }
/* byte `a` of page (px, py) in GS memory -> where the 32-bit upload of rows of wp pages has it */
static uint32_t from32(uint32_t px, uint32_t py, uint32_t a, uint32_t wp)
{
	uint32_t blk = a >> 8, wd = a >> 2 & 63, bx, by, x, y;
	bx = (blk & 1) | (blk >> 1 & 2) | (blk >> 2 & 4);
	by = (blk >> 1 & 1) | (blk >> 2 & 2);
	x = (wd & 1) | (wd >> 1 & 6);
	y = (wd >> 1 & 1) | (wd >> 3 & 6);
	return ((py * 32 + by * 8 + y) * wp * 64 + px * 64 + bx * 8 + x) * 4 + (a & 3);
}
static uint32_t texel(const Case *c, uint32_t x, uint32_t y)
{
	uint32_t wp = c->w / 128;
	if (c->kern == K_SWZ) return g_in[y * c->w + x];
	if (c->w < 128) wp = 0;
	if (c->kern == K_T8GS) {
		uint32_t py = y / 64, by = y % 64 / 16, bx = x % 128 / 16, r = y & 15, v = R8[r & 3][x & 15];
		if (r & 4) v = R8[r & 3][(x & 15) ^ 4];
		uint32_t a = block_xy(bx, by) * 256 + (r >> 2) * 64 + v;
		if (!wp) {                                       /* 64 wide: half a page, rows of 32 words */
			uint32_t o = from32(0, py, a, 1);
			return g_in[o / 256 * 128 + (o & 255)];
		}
		return g_in[from32(x / 128, py, a, wp)];
	}
	uint32_t r = y & 15, v = R4[r & 3][x & 31];
	if (r & 4) v = R4[r & 3][(x & 31) ^ 4];
	uint32_t n = block4_xy(x % 128 / 32, y % 128 / 16) * 512 + (r >> 2) * 128 + v;
	return g_in[from32(x / 128, y / 128, n >> 1, wp)] >> (n & 1) * 4 & 15;
}
static uint32_t ge_at(uint32_t xb, uint32_t y, uint32_t wb) { return (y & ~7u) * wb + (xb & ~15u) * 8 + (y & 7) * 16 + (xb & 15); }
static uint32_t col(uint32_t c, int fmt)                  /* 0 8888, 1 4444, 2 5551 */
{
	uint32_t r = c & 255, g = c >> 8 & 255, b = c >> 16 & 255, a = c >> 24;
	a = a > 127 ? 255 : 2 * a;
	return fmt == 0 ? r | g << 8 | b << 16 | a << 24 : fmt == 1 ? r / 16 | g / 16 << 4 | b / 16 << 8 | a / 16 << 12
	       : r / 8 | g / 8 << 5 | b / 8 << 10 | a / 128 << 15;
}
static uint32_t check_vertex(const Src *s, uint32_t i, const uint8_t *o, int big)
{
	const V16 *a = (const V16 *)(const void *)o;
	const V12 *b = (const V12 *)(const void *)o;
	uint32_t c;
	memcpy(&c, s->c[i], 4);
	if (big) return a->u != (uint16_t)s->uv[i][0] || a->v != (uint16_t)s->uv[i][1] || a->c != col(c, 0) || a->x != s->p[i][0] || a->y != s->p[i][1] || a->z != s->p[i][2];
	return b->u != (uint16_t)s->uv[i][0] || b->v != (uint16_t)s->uv[i][1] || b->c != col(c, 1) || b->x != s->p[i][0] || b->y != s->p[i][1] || b->z != s->p[i][2];
}
uint32_t gs_verify(const Case *c)
{
	uint32_t bad = 0;
	const uint32_t *in = (const uint32_t *)(const void *)g_in;
	switch (c->kern) {
	case K_SWZ: case K_T8GS:
		for (uint32_t y = 0; y < c->h; y++) for (uint32_t x = 0; x < c->w; x++) bad += g_dst[ge_at(x, y, c->w)] != texel(c, x, y);
		break;
	case K_T4GS:
		for (uint32_t y = 0; y < c->h; y++)
			for (uint32_t x = 0; x < c->w; x++) bad += (g_dst[ge_at(x / 2, y, c->w / 2)] >> (x & 1) * 4 & 15) != (int)texel(c, x, y);
		break;
	case K_CT32:
		for (uint32_t y = 0; y < c->h; y++)
			for (uint32_t x = 0; x < c->w; x++) {
				uint32_t v = in[y * c->w + x];
				if (c->sub == 0) bad += *(uint32_t *)(void *)(g_dst + ge_at(x * 4, y, c->w * 4)) != col(v, 0);
				else bad += *(uint16_t *)(void *)(g_dst + ge_at(x * 2, y, c->w * 2)) != col(v, 2);
			}
		break;
	case K_CLUT:
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t v = col(in[(i & ~24u) | (i & 8) << 1 | (i & 16) >> 1], c->sub);
			bad += (c->sub ? ((uint16_t *)(void *)g_dst)[i] : ((uint32_t *)(void *)g_dst)[i]) != v;
		}
		break;
	case K_MESH:
		for (uint32_t m = 64; m < NMESH; m++) {
			const Src *s = &g_src[m];
			const uint8_t *o = g_dst + (m & 63) * slot_bytes(c);
			uint32_t z = c->sub ? 12 : 16;
			for (uint32_t i = 0; i < NV; i++) {
				uint32_t k = i % c->strip;
				if (c->sub == 2) {
					if (k < 2) continue;
					for (uint32_t j = 0; j < 3; j++, o += z) bad += check_vertex(s, i - 2 + j, o, 0);
					continue;
				}
				if (c->sub == 3 && i && k == 0) { bad += check_vertex(s, i - 1, o, 0) + check_vertex(s, i, o + z, 0); o += 2 * z; }
				bad += check_vertex(s, i, o, c->sub == 0);
				o += z;
			}
		}
		break;
	case K_BUILD: {
		uint32_t per = 13 + (c->sub <= B_CACHED ? 3 + NV / c->strip : 2);
		bad += g_cmd_n != per * NMESH;
		if (c->sub == B_REBUILD) bad += memcmp(g_ring, g_vtx, sizeof g_ring) != 0;
		for (uint32_t m = 0; m < NMESH; m++) for (uint32_t i = 0; i < NV; i++) bad += check_vertex(&g_src[m], i, (const uint8_t *)&g_vtx[m][i], 0);
		break;
	}
	default: break;
	}
	return bad;
}
