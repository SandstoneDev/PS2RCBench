/* GSGEBENCH: meshes as the PS2's VIF unpacks them -> GE vertices and display-list commands */
#include <string.h>
#include "psb.h"
#include "gsge.h"
#define K PSB_NOIPA __attribute__((aligned(64)))
Src g_src[NMESH] PSB_ALIGN64;
float g_world[NMESH][12] PSB_ALIGN64;
V12 g_vtx[NMESH][NV] PSB_ALIGN64, g_ring[NMESH][NV] PSB_ALIGN64;
static uint32_t s_call[NMESH][16] PSB_ALIGN64;            /* the prebuilt lists */
static struct { uint32_t key, sum, call, pad; } s_cache[256] PSB_ALIGN64;

K uint32_t cv_naive(V16 *d, const Src *s)
{
	for (int i = 0; i < NV; i++, d++) {
		uint32_t a = s->c[i][3];
		d->u = (uint16_t)s->uv[i][0];
		d->v = (uint16_t)s->uv[i][1];
		d->c = s->c[i][0] | (uint32_t)s->c[i][1] << 8 | (uint32_t)s->c[i][2] << 16 | (a >= 128 ? 255 : a * 2) << 24;
		d->x = s->p[i][0];
		d->y = s->p[i][1];
		d->z = s->p[i][2];
		d->pad = 0;
	}
	return NV;
}
typedef uint32_t ua __attribute__((may_alias));
static inline uint32_t c4444(uint32_t c)
{
	uint32_t a = c >> 27;
	return (c >> 4 & 15) | (c >> 8 & 0xF0) | (c >> 12 & 0xF00) | (a > 15 ? 15 : a) << 12;
}
/* 12 bytes: u v | colour x | y z */
static inline void put(ua *o, const Src *s, uint32_t i)
{
	uint32_t xy = ((const ua *)s->p)[2 * i], zw = ((const ua *)s->p)[2 * i + 1], t = ((const ua *)s->uv)[i], c = ((const ua *)s->c)[i];
	o[0] = t;
	o[1] = c4444(c) | xy << 16;
	o[2] = xy >> 16 | zw << 16;
}
K uint32_t cv_packed(V12 *d, const Src *s)
{
	ua *o = (ua *)d;
	for (uint32_t i = 0; i < NV; i++, o += 3) put(o, s, i);
	return NV;
}
/* one list: every drawing vertex writes its triangle */
K uint32_t cv_list(V12 *d, const Src *s)
{
	ua *o = (ua *)d;
	for (uint32_t i = 2; i < NV; i++) {
		if (s->p[i][3] < 0) continue;
		put(o, s, i - 2);
		put(o + 3, s, i - 1);
		put(o + 6, s, i);
		o += 9;
	}
	return (uint32_t)(o - (ua *)d) / 3;
}
/* one strip: a new one starts after its first and the previous last vertex repeated */
K uint32_t cv_degen(V12 *d, const Src *s)
{
	ua *o = (ua *)d;
	for (uint32_t i = 0; i < NV; i++) {
		if (i && s->p[i][3] < 0 && s->p[i - 1][3] >= 0) {
			o[0] = o[-3]; o[1] = o[-2]; o[2] = o[-1];
			put(o + 3, s, i);
			o += 6;
		}
		put(o, s, i);
		o += 3;
	}
	return (uint32_t)(o - (ua *)d) / 3;
}

#define CMD(op, v) ((uint32_t)(op) << 24 | ((v) & 0xFFFFFFu))
#define ADDR(p) ((uint32_t)(uintptr_t)(p))
static inline uint32_t *head(uint32_t *c, const void *v, uint32_t vtype)
{
	*c++ = CMD(0x12, vtype);
	*c++ = CMD(0x10, ADDR(v) >> 8 & 0xF0000u);
	*c++ = CMD(0x01, ADDR(v));
	return c;
}
/* the GE goes on reading vertices where the last PRIM stopped */
K uint32_t *cmd_mesh(uint32_t *c, const Src *s, const void *v, uint32_t vtype)
{
	uint32_t from = 0;
	c = head(c, v, vtype);
	for (uint32_t i = 2; i <= NV; i++)
		if (i == NV || (s->p[i][3] < 0 && s->p[i - 1][3] >= 0)) { *c++ = CMD(0x04, 4u << 16 | (i - from)); from = i; }
	return c;
}
K uint32_t *cmd_one(uint32_t *c, const void *v, uint32_t vtype, uint32_t prim, uint32_t n)
{
	c = head(c, v, vtype);
	*c++ = CMD(0x04, prim << 16 | n);
	return c;
}
K uint32_t *cmd_world(uint32_t *c, const float *m)
{
	const ua *w = (const ua *)m;
	*c++ = CMD(0x3A, 0);
	for (int i = 0; i < 12; i += 4, c += 4, w += 4) {
		uint32_t a = w[0], b = w[1], e = w[2], f = w[3];
		c[0] = CMD(0x3B, a >> 8); c[1] = CMD(0x3B, b >> 8); c[2] = CMD(0x3B, e >> 8); c[3] = CMD(0x3B, f >> 8);
	}
	return c;
}
static inline uint32_t *call(uint32_t *c, uint32_t a)
{
	*c++ = CMD(0x10, a >> 8 & 0xF0000u);
	*c++ = CMD(0x0A, a);
	return c;
}
static uint32_t sum_src(const Src *s)
{
	const ua *w = (const ua *)s;
	uint32_t a = 0, b = 0;
	for (uint32_t i = 0; i < sizeof(Src) / 4; i += 4) { a += w[i]; b += a; a += w[i + 1]; b += a; a += w[i + 2]; b += a; a += w[i + 3]; b += a; }
	return a ^ b;
}
static inline uint32_t slot(uint32_t key) { return (key >> 6 ^ key >> 14) & 255; }

K uint32_t *build(int how, uint32_t *c)
{
	for (uint32_t i = 0; i < NMESH; i++) {
		const Src *s = &g_src[i];
		c = cmd_world(c, g_world[i]);
		switch (how) {
		case B_REBUILD:
			cv_packed(g_ring[i], s);
			c = cmd_mesh(c, s, g_ring[i], VT_12);
			break;
		case B_CACHED: c = cmd_mesh(c, s, g_vtx[i], VT_12); break;
		case B_CALL: c = call(c, ADDR(s_call[i])); break;
		default: {
			uint32_t k = ADDR(s), h = slot(k);
			while (s_cache[h].key != k) h = (h + 1) & 255;
			if (how == B_CHECKSUM && s_cache[h].sum != sum_src(s)) return NULL;
			c = call(c, s_cache[h].call);
		}
		}
	}
	return c;
}

/* strips of `strip` vertices, zigzag, 8 rows of cells; the first two vertices of every strip have ADC set */
void mesh_setup(uint32_t strip)
{
	memset(s_cache, 0, sizeof s_cache);
	for (uint32_t m = 0; m < NMESH; m++) {
		Src *s = &g_src[m];
		for (uint32_t i = 0; i < NV; i++) {
			uint32_t k = i % strip, r = i / strip, rows = NV / strip;
			s->p[i][0] = (int16_t)(k / 2 * (30000 / (strip / 2)));
			s->p[i][1] = (int16_t)((r * 2 + (k & 1)) * (30000 / (2 * rows)));
			s->p[i][2] = (int16_t)(m * 16 + i);
			s->p[i][3] = (int16_t)(k < 2 ? -32768 : 0);
			s->uv[i][0] = (int16_t)(k / 2 * 4096 / (strip / 2));
			s->uv[i][1] = (int16_t)((k & 1) * 4000);
			s->c[i][0] = (uint8_t)(m * 2);
			s->c[i][1] = (uint8_t)(255 - i * 3);
			s->c[i][2] = (uint8_t)(i * 4);
			s->c[i][3] = (uint8_t)(i & 1 ? 128 : 100);
		}
		float *w = g_world[m];
		memset(w, 0, 48);
		w[0] = 28.0f;                                    /* a mesh is one cell of 30 x 34 pixels */
		w[4] = 32.0f;
		w[8] = 1.0f;
		w[9] = (float)(m % 16 * 30);
		w[10] = (float)(m / 16 * 34);
		cv_packed(g_vtx[m], s);
		uint32_t *e = cmd_mesh(s_call[m], s, g_vtx[m], VT_12);
		*e = CMD(0x0B, 0);                               /* RET; at most 3 + 8 commands before it */
		uint32_t h = slot(ADDR(s));
		while (s_cache[h].key) h = (h + 1) & 255;
		s_cache[h].key = ADDR(s);
		s_cache[h].sum = sum_src(s);
		s_cache[h].call = ADDR(s_call[m]);
	}
}
