/* MEPORTBENCH: the jobs. The same object code runs on both CPUs: no libc calls, no jump tables, no VFPU (but xform_vfpu,
   main CPU only). Meshes, textures and sound come from GSGEBENCH and SNDBENCH. */
#include "psb.h"
#include "jobs.h"
#include "../sndbench/snd.h"
#define K PSB_NOIPA __attribute__((aligned(64)))
extern uint8_t g_src[NMESH][1024];                                                   /* gsgebench/geom.c */
void mesh_setup(uint32_t strip);
uint32_t cv_packed(void *d, const void *s);
void t8_gs_words(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h);

const uint8_t job_units[J_N] = { NMESH, NMESH, 8, 4, 4, NMESH, OUTB / COPY_UNIT };
const uint32_t job_bytes[J_N] = { NMESH * MESH_OUT, NMESH * NV * 8, 65536, 4096, 4 * LZ_UNIT, NMESH * 4, OUTB };
uint8_t g_o[2][OUTB] PSB_ALIGN64, g_from[2][OUTB] PSB_ALIGN64;
uint8_t g_plain[4 * LZ_UNIT] PSB_ALIGN64, g_pack[4][LZ_UNIT + 1024] PSB_ALIGN64;
uint32_t g_packed;
static uint32_t s_len[4];
static Spu2 s_spu[2] PSB_ALIGN64;
static float s_m[16] PSB_ALIGN64 = { 0.011f, 0.002f, 0.001f, 240, -0.001f, -0.006f, 0.001f, 136, 0.0005f, 0.0003f, 0.9f, 900, 0.000002f, 0.000001f, 0.00005f, 1 };

const void *mesh_src(uint32_t i) { return g_src[i]; }
K void cl_wb(const void *p, uint32_t n)
{
	uintptr_t a = (uintptr_t)p & ~63u, e = (uintptr_t)p + n;
	for (; a < e; a += 64) __asm__ volatile("cache 0x1A, 0(%0)" : : "r"(a) : "memory");
	__asm__ volatile("sync" : : : "memory");
}
K void cl_inv(const void *p, uint32_t n)
{
	uintptr_t a = (uintptr_t)p & ~63u, e = (uintptr_t)p + n;
	for (; a < e; a += 64) __asm__ volatile("cache 0x19, 0(%0)" : : "r"(a) : "memory");
	__asm__ volatile("sync" : : : "memory");
}
void me_fpu(void) { __asm__ volatile("ctc1 %0, $31\n\tnop\n\tnop" : : "r"(0x01000001)); }      /* as psb_fpu_init(1) */

/* 64 vertices as a VU1 program has them: 4x4 matrix, divide, 16-bit screen x y z and a clip code. Rows of m, column vectors */
static K void xform(int16_t *d, const int16_t *p, const float *m)
{
	for (uint32_t i = 0; i < NV; i++, p += 4, d += 4) {
		float x = p[0], y = p[1], z = p[2];
		float w = m[12] * x + m[13] * y + m[14] * z + m[15], q = 1.0f / w;
		int32_t sx = (int32_t)((m[0] * x + m[1] * y + m[2] * z + m[3]) * q);
		int32_t sy = (int32_t)((m[4] * x + m[5] * y + m[6] * z + m[7]) * q);
		int32_t sz = (int32_t)((m[8] * x + m[9] * y + m[10] * z + m[11]) * q);
		uint32_t clip = (uint32_t)(sx < 0) | (uint32_t)(sx >= 480) << 1 | (uint32_t)(sy < 0) << 2 | (uint32_t)(sy >= 272) << 3;
		((uint32_t *)(void *)d)[0] = ((uint32_t)sx & 0xFFFF) | (uint32_t)sy << 16;
		((uint32_t *)(void *)d)[1] = ((uint32_t)sz & 0xFFFF) | clip << 16;
	}
}
K void xform_vfpu(int16_t *d, const int16_t *p, const float *m)
{
	uint32_t n = NV, xy, z;
	__asm__ volatile("lv.q C100, 0(%0)\n lv.q C110, 16(%0)\n lv.q C120, 32(%0)\n lv.q C130, 48(%0)" : : "r"(m) : "memory");
	do {
		__asm__ volatile("lv.s S000, 0(%2)\n lv.s S001, 4(%2)\n vs2i.p C010, C000\n vi2f.q C010, C010, 16\n vhtfm4.q C020, M100, C010\n"
		                 "vrcp.s S030, S023\n vscl.t C020, C020, S030\n vf2iz.q C020, C020, 16\n vi2s.q C000, C020\n mfv %0, S000\n mfv %1, S001"
		                 : "=r"(xy), "=r"(z) : "r"(p) : "memory");
		int32_t sx = (int16_t)xy, sy = (int32_t)xy >> 16;
		uint32_t clip = (uint32_t)(sx < 0) | (uint32_t)(sx >= 480) << 1 | (uint32_t)(sy < 0) << 2 | (uint32_t)(sy >= 272) << 3;
		((uint32_t *)(void *)d)[0] = xy;
		((uint32_t *)(void *)d)[1] = (z & 0xFFFF) | clip << 16;
		p += 4;
		d += 4;
	} while (--n);
}

/* byte-oriented LZ, as disc archives use it. t < 0x80: t + 1 literals; else a match of (t & 0x7F) + 4 bytes, 16-bit distance */
K uint32_t unpack(uint8_t *d, const uint8_t *s, uint32_t n)
{
	const uint8_t *e = s + n, *d0 = d;
	while (s < e) {
		uint32_t t = *s++;
		if (t < 0x80) do *d++ = *s++; while (t--);
		else {
			const uint8_t *q = d - (s[0] | (uint32_t)s[1] << 8);
			s += 2;
			t = (t & 0x7F) + 4;
			do *d++ = *q++; while (--t);
		}
	}
	return (uint32_t)(d - d0);
}
static uint32_t pack(uint8_t *d, const uint8_t *s, uint32_t n)
{
	static uint16_t at[4096];
	uint8_t *d0 = d;
	uint32_t i = 0, lit = 0;
	for (int k = 0; k < 4096; k++) at[k] = 0xFFFF;
	while (i < n) {
		uint32_t len = 0, c = 0;
		if (i + 4 <= n) {
			uint32_t v = s[i] | (uint32_t)s[i + 1] << 8 | (uint32_t)s[i + 2] << 16 | (uint32_t)s[i + 3] << 24, h = v * 2654435761u >> 20;
			c = at[h];
			at[h] = (uint16_t)i;
			if (c != 0xFFFF) while (len < 131 && i + len < n && s[c + len] == s[i + len]) len++;
		}
		if (len < 4) { i++; lit++; }
		if (lit && (len >= 4 || lit == 128 || i == n)) {
			*d++ = (uint8_t)(lit - 1);
			for (; lit; lit--) *d++ = s[i - lit];
		}
		if (len >= 4) {
			*d++ = (uint8_t)(0x80 | (len - 4));
			*d++ = (uint8_t)(i - c);
			*d++ = (uint8_t)((i - c) >> 8);
			i += len;
		}
	}
	return (uint32_t)(d - d0);
}
static K uint32_t sum(const uint32_t *w)
{
	uint32_t a = 0, b = 0;
	for (uint32_t i = 0; i < 256; i += 4) { a += w[i]; b += a; a += w[i + 1]; b += a; a += w[i + 2]; b += a; a += w[i + 3]; b += a; }
	return a ^ b;
}
static K void copy(uint32_t *d, const uint32_t *s, uint32_t n)
{
	do {
		uint32_t a = s[0], b = s[1], c = s[2], e = s[3];
		d[0] = a; d[1] = b; d[2] = c; d[3] = e;
		a = s[4]; b = s[5]; c = s[6]; e = s[7];
		d[4] = a; d[5] = b; d[6] = c; d[7] = e;
		s += 8;
		d += 8;
	} while (n -= 32);
}

void job_unit(uint32_t job, uint32_t i, uint32_t who, uint32_t unc)
{
	uint8_t *o = (uint8_t *)((uintptr_t)g_o[who] + unc);
	if (job == J_MESH) cv_packed(o + i * MESH_OUT, g_src[i]);
	else if (job == J_XFORM) xform((int16_t *)(void *)(o + i * NV * 8), (const int16_t *)(const void *)g_src[i], s_m);
	else if (job == J_XFORM_VFPU) xform_vfpu((int16_t *)(void *)(o + i * NV * 8), (const int16_t *)(const void *)g_src[i], s_m);
	else if (job == J_TEX) t8_gs_words(o + i * 8192, g_from[0] + i * 8192, 256, 32);
	else if (job == J_SOUND) mx_render(&s_spu[who], (int16_t *)(void *)(o + i * 1024), 256);
	else if (job == J_UNPACK) unpack(o + i * LZ_UNIT, g_pack[i], s_len[i]);
	else if (job == J_SUM) ((uint32_t *)(void *)o)[i] = sum((const uint32_t *)(const void *)g_src[i]);
	else if (job == J_COPY) copy((uint32_t *)(void *)(o + i * COPY_UNIT), (const uint32_t *)(const void *)(g_from[who] + i * COPY_UNIT), COPY_UNIT);
	else for (uint32_t k = 0; k < 8192; k++) __asm__ volatile("");
}
void job_setup(uint32_t job, uint32_t who)
{
	if (job == J_SOUND) sn_voices(&s_spu[who], 24, V_HOLD, 0x755);
}
void jobs_init(void)
{
	uint32_t r = 1;
	sn_make_ram();
	mesh_setup(16);
	for (uint32_t i = 0; i < OUTB / 4; i++) {
		r = r * 1664525u + 1013904223u;
		((uint32_t *)(void *)g_from[0])[i] = r;
		((uint32_t *)(void *)g_from[1])[i] = r ^ 0x5A5A5A5Au;
	}
	/* 32-byte records: some fields repeat, some count, some are noise */
	for (uint32_t i = 0; i < sizeof g_plain; i++) {
		uint32_t rec = i / 32, f = i % 32;
		r = r * 1664525u + 1013904223u;
		g_plain[i] = (uint8_t)(f < 4 ? rec >> f * 8 : f < 16 ? (rec / 7 % 5) * 17 + f : f < 24 ? 0 : (r >> 24) & (rec % 3 ? 0x07 : 0xFF));
	}
	g_packed = 0;
	for (uint32_t i = 0; i < 4; i++) g_packed += s_len[i] = pack(g_pack[i], g_plain + i * LZ_UNIT, LZ_UNIT);
}
