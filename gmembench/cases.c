/* GMEMBENCH: the list of cases, their data, the expected sums and the check of what was written. No system calls except in
   the DMAC copy: tools/check_gmem.py runs all of it on the PC. */
#include <string.h>
#include "psb.h"
#include "r5900_rt.h"
#include "gmem.h"
#include "kern.h"
#define KB 1024u
#define GA 0x10000u                          /* guest address of the data; below it: the guest's scratchpad copy */
#define COPY_SPAN 0x80000u
#define DST (GA + COPY_SPAN + 0x1000u)       /* 4 KB off: source and destination of a small copy use different sets */
uint8_t g_ram[0x140000] __attribute__((aligned(64)));
static R5900Ctx s_ctx;
static uint32_t s_perm[4096];
Case gm_case[MAXCASES];
int gm_count, gm_late, gm_have_vol;

static const uint32_t BASE[M_N] = { 0, 0, 0x08400000u, 0x48400000u, 0x04100000u, 0x44100000u, 0x00010000u, 0x40010000u };
static const char *const MEM[M_N] = { "ram", "ram-uncached", "volatile", "volatile-uncached", "vram", "vram-uncached", "scratchpad", "scratchpad-uncached" };

static uint8_t *base_of(const Case *c)
{
	uint32_t b = c->mem == M_RAM ? (uint32_t)(uintptr_t)g_ram + GA : c->mem == M_RAMU ? ((uint32_t)(uintptr_t)g_ram + GA) | 0x40000000u : BASE[c->mem];
	return (uint8_t *)(uintptr_t)(b - GA);
}
static uint32_t pat(uint32_t i) { return i * 0x9E3779B1u ^ i >> 3; }
static uint32_t *W(const Case *c, uint32_t a) { return (uint32_t *)(void *)(base_of(c) + a); }

static uint32_t s_rnd;
static uint32_t rnd(uint32_t n)
{
	s_rnd ^= s_rnd << 13; s_rnd ^= s_rnd >> 17; s_rnd ^= s_rnd << 5;
	return (s_rnd >> 4) % n;
}
/* cycle = 1: one cycle through all n (Sattolo); 0: any order; 2: ascending */
static void permute(uint32_t n, int kind)
{
	s_rnd = 0x20261224u;
	for (uint32_t i = 0; i < n; i++) s_perm[i] = i;
	if (kind == 2) return;
	for (uint32_t i = n - 1; i > 0; i--) {
		uint32_t j = rnd(i + (kind == 0)), t = s_perm[i];
		s_perm[i] = s_perm[j];
		s_perm[j] = t;
	}
}

/* ------------------------------------------------------------------ the list */
static int add(const char *g, const char *n, const char *v, int kern, int sub, int mem, int cold, uint32_t size, uint32_t p, uint32_t q,
               uint32_t items, int ctl)
{
	Case *c = &gm_case[gm_count];
	uint32_t reps = cold ? 4 : 20000 / (items ? items : 1);
	if (kern == K_COPY || kern == K_SET) reps = cold ? 1 : 4;
	*c = (Case){ g, n, v, (uint8_t)kern, (uint8_t)mem, (uint8_t)cold, (uint8_t)sub, (uint16_t)(ctl < 0 ? gm_count : ctl),
	             (uint16_t)(reps < 1 ? 1 : reps > 32 ? 32 : reps), size, p, q, items };
	return gm_count++;
}

enum { S_ALIAS, S_CHECK, S_SPLIT, S_STATIC, S_STATICU, S_INPLACE, S_N };
enum { O_NEAR, O_FAR, O_SOA, O_A1, O_A2, O_A4 };
static const uint8_t OFF[2][10] = { { 0, 4, 8, 12, 16, 20, 24, 28, 32, 36 }, { 0, 68, 72, 76, 136, 140, 144, 204, 208, 212 } };

void gm_build(void)
{
	static const struct { const char *name; int kern; uint32_t div; } KR[4] = {
		{ "chase", K_CHASE, 64 }, { "read", K_READ, 4 }, { "write", K_WRITE, 4 }, { "update", K_UPDATE, 64 } };
	static const uint16_t SZ[4] = { 4, 12, 64, 256 };
	int k0;
	gm_count = 0;
	add("empty", "empty", "hot", K_EMPTY, 0, M_RAM, 0, 0, 0, 0, 20000, -1);         /* one pass: the snapshots and a call */
	add("empty", "empty", "cold", K_EMPTY, 0, M_RAM, 1, 0, 0, 0, 1, -1);
	/* 1: windows */
	for (int k = 0; k < 4; k++)
		for (int cold = 0; cold < 2; cold++)
			for (int s = 0; s < 4; s++) {
				uint32_t size = SZ[s] * KB;
				if (cold && s != 1) continue;                      /* large sets are cold by themselves */
				k0 = gm_count;
				for (int m = 0; m < M_N; m++) {
					if (m >= M_SPAD && s > 1) continue;
					if ((m & 1) && s != 1) continue;                /* no cache: the size does not matter */
					if ((m & 1) && cold) continue;
					add("window", KR[k].name, MEM[m], KR[k].kern, 0, m, cold, size, 0, 0, size / KR[k].div, k0);
				}
			}
	/* 2: the PS2 scratchpad */
	static const char *const SPR[S_N] = { "alias", "check", "split", "static", "static-uncached", "inplace" };
	static const uint16_t PRESS[4] = { 0, 4, 8, 16 };
	for (int p = 0; p < 4; p++) {
		k0 = gm_count;
		for (int v = 0; v < S_N; v++) add("spr", "batch", SPR[v], K_SPR, v, M_RAM, 0, 4096, PRESS[p] * KB, 0, 256, k0);
	}
	/* 3: layouts. p = distance between objects (SoA: between arrays), q = offset of the first one | order << 8 */
	static const struct { const char *name; uint8_t sub; uint16_t p[2], q; } LAY[] = {
		{ "aos64", O_NEAR, { 64, 64 }, 0 }, { "aos48", O_NEAR, { 48, 48 }, 0 }, { "aos64-straddle", O_NEAR, { 64, 64 }, 32 },
		{ "aos256-grouped", O_NEAR, { 256, 256 }, 0 }, { "aos256-scattered", O_FAR, { 256, 256 }, 0 },
		{ "soa", O_SOA, { 4096 + 256, 512 + 64 }, 0 }, { "soa-same-sets", O_SOA, { 8192, 8192 }, 0 } };
	for (int n = 0; n < 2; n++)
		for (int o = 0; o < 2; o++) {
			k0 = gm_count;
			for (unsigned l = 0; l < sizeof LAY / sizeof LAY[0]; l++)
				add("layout", o ? "random" : "in order", LAY[l].name, K_OBJ, LAY[l].sub, M_RAM, 0, n ? 128 : 1024, LAY[l].p[n],
				    (uint32_t)LAY[l].q | (uint32_t)o << 8, n ? 128 : 1024, k0);
		}
	static const char *const CO[2] = { "apart", "same-sets" };
	for (int k = 2; k <= 4; k++) {
		k0 = gm_count;
		for (int s = 0; s < 2; s++) add("streams", k == 2 ? "2 arrays" : k == 3 ? "3 arrays" : "4 arrays", CO[s], K_CONF, k, M_RAM, 0, 2 * KB,
		                                s ? 8192 : 2048, 0, 512, k0);
	}
	k0 = gm_count;
	add("unaligned", "word", "lw aligned", K_UNAL, 0, M_RAM, 0, 4 * KB, 0, 0, 1024, k0);
	add("unaligned", "word", "lwl+lwr aligned", K_UNAL, 1, M_RAM, 0, 4 * KB, 0, 0, 1024, k0);
	add("unaligned", "word", "lwl+lwr by 1", K_UNAL, 1, M_RAM, 0, 4 * KB, 0, 1, 1024, k0);
	/* 5: copies. p = operations a pass, q = distance between them (0: always the same place) */
	static const char *const CM[5] = { "libc", "words", "vfpu", "vfpu+cde", "dmac" };
	static const uint32_t CS[8] = { 16, 64, 256, 1 * KB, 4 * KB, 16 * KB, 64 * KB, 256 * KB };
	for (int set = 0; set < 2; set++)
		for (int cold = 0; cold < 2; cold++)
			for (int s = 0; s < 8; s++) {
				uint32_t n = CS[s], step = cold ? (n < 64 ? 64 : n) : 0, ops = cold ? COPY_SPAN / step : 32;
				if (!cold && n > 4 * KB) continue;
				if (ops > 256) ops = 256;
				k0 = gm_count;
				for (int m = 0; m < 5 - set; m++) {
					if (m == 3 && n < 64) continue;
					if (m == 4 && n < 1 * KB) continue;
					add(set ? "set" : "copy", cold ? "cold" : "hot", CM[m], set ? K_SET : K_COPY, m, M_RAM, cold, n, ops, step, ops, k0);
				}
			}
	/* 4: prefetch, last */
	gm_late = gm_count;
	static const uint8_t LK[5] = { 0, 16, 32, 64, 128 };
	static const char *const LN[5] = { "0 instructions", "16 instructions", "32 instructions", "64 instructions", "128 instructions" };
	static const char *const LV[3] = { "load at the use", "fill first", "load first" };
	for (int k = 0; k < 5; k++) {
		k0 = gm_count;
		for (int v = 0; v < 3; v++) add("latency", LN[k], LV[v], K_LAT, k * 3 + v, M_RAM, 0, 256 * KB, LK[k], 0, 4096, k0);
	}
	static const char *const LH[4] = { "16 loads that hit", "32 loads that hit", "64 loads that hit", "128 loads that hit" };
	for (int k = 0; k < 4; k++) {
		k0 = gm_count;
		for (int v = 0; v < 2; v++) add("latency", LH[k], LV[v], K_LAT, 15 + k * 2 + v, M_RAM, 0, 256 * KB, LK[k + 1], 0, 4096, k0);
	}
	static const char *const AH[4] = { "none", "1 ahead", "2 ahead", "4 ahead" };
	for (int o = 0; o < 2; o++) {
		k0 = gm_count;
		for (int v = 0; v < 4; v++) add("fill-list", o ? "random" : "in order", AH[v], K_AHEAD, v ? O_A1 + v - 1 : O_NEAR, M_RAM, 0, 1024, 64, (uint32_t)o << 8, 1024, k0);
	}
	k0 = gm_count;
	for (int v = 0; v < 4; v++) add("fill-read", "lines", AH[v], K_SEQF, v, M_RAM, 0, 256 * KB, 0, 0, 65536, k0);
	k0 = gm_count;
	add("cde-write", "lines", "plain", K_WRCDE, 0, M_RAM, 0, 256 * KB, 0, 0, 65536, k0);
	add("cde-write", "lines", "create dirty", K_WRCDE, 1, M_RAM, 0, 256 * KB, 0, 0, 65536, k0);
}

int gm_usable(const Case *c) { return gm_have_vol || (c->mem != M_VOL && c->mem != M_VOLU); }

/* ------------------------------------------------------------------ data */
#define OBJ_AT (GA + 0x5000u)        /* 128 objects and their list never put three lines in a cache set */
static uint32_t field(const Case *c, uint32_t i, int k)
{
	return OBJ_AT + (c->q & 255) + (c->sub == O_SOA ? i * 4 + (uint32_t)k * c->p : i * c->p + OFF[c->sub == O_FAR][k]);
}
#define SPR_DST (GA + 0x8000u)
#define SPR_PA (GA + 0x10000u)
static void spr_rec(uint32_t r, uint32_t *x, uint32_t *y, uint32_t *z)
{
	uint32_t i = r * 16;
	*x = pat(i) + pat(i + 4); *y = pat(i + 1) + pat(i + 5); *z = pat(i + 2) + pat(i + 6);
	*x ^= *y >> 3; *y += *z; *z ^= *x << 2;
}

uint32_t gm_setup(const Case *c)
{
	uint32_t *w = W(c, GA), n = c->size / 4, s = 0;
	switch (c->kern) {
	case K_EMPTY: return 0;
	case K_CHASE:
		n = c->size / 64;
		permute(n, 1);
		for (uint32_t i = 0; i < n; i++) { w[i * 16] = GA + s_perm[i] * 64; s += GA + i * 64; }
		return s;
	case K_READ: case K_SEQF:
		for (uint32_t i = 0; i < n; i++) { w[i] = pat(i); s += pat(i); }
		return s;
	case K_WRITE: case K_WRCDE:
		for (uint32_t i = 0; i < n; i++) w[i] = 0;
		return 0x1000 + n;
	case K_UPDATE:
		for (uint32_t i = 0; i < n; i += 16) {
			for (uint32_t k = 0; k < 16; k++) w[i + k] = pat(i + k);
			s += (pat(i) + pat(i + 4)) ^ (pat(i + 1) + pat(i + 5)) ^ (pat(i + 2) + pat(i + 6));
		}
		return s;
	case K_SPR:
		k_guest(g_ram);
		for (uint32_t i = 0; i < 4096; i++) { w[i] = pat(i); W(c, SPR_DST)[i] = c->sub == S_INPLACE ? pat(i) : 0; }
		for (uint32_t i = 0; i < c->p / 4; i++) { W(c, SPR_PA)[i] = pat(i + 77); if (i % 16 == 0) s += 12 * pat(i + 77); }
		for (uint32_t r = 0; r < 256; r++) { uint32_t x, y, z; spr_rec(r, &x, &y, &z); s += 3 * (x + y + z); }
		return s;
	case K_OBJ: case K_AHEAD:
		n = c->size;
		permute(n, c->q >> 8 ? 0 : 2);
		for (uint32_t i = 0; i < n + 4; i++) w[i] = field(c, s_perm[i % n], 0);
		for (uint32_t i = 0; i < n; i++) {
			uint32_t v[7];
			for (int k = 0; k < 10; k++) { if (k < 7) v[k] = pat(i * 7 + (uint32_t)k); *W(c, field(c, i, k)) = k < 7 ? v[k] : 0; }
			s += ((v[1] + v[4]) ^ (v[2] + v[5]) ^ (v[3] + v[6])) + v[0];
		}
		return s;
	case K_CONF:
		for (uint32_t k = 0; k < c->sub; k++)
			for (uint32_t i = 0; i < 512; i++) { *W(c, GA + k * c->p + i * 4) = pat(i + k * 512); s += pat(i + k * 512); }
		return s;
	case K_UNAL: {
		uint8_t *b = (uint8_t *)w + c->q;
		for (uint32_t i = 0; i < n; i++) {
			uint32_t v = pat(i);
			for (int k = 0; k < 4; k++) b[i * 4 + (uint32_t)k] = (uint8_t)(v >> 8 * k);
			s += v;
		}
		return s;
	}
	case K_LAT:
		permute(4096, 0);
		for (uint32_t i = 0; i < 4096; i++) {
			uint32_t *line = W(c, GA + 0x8000u + s_perm[i] * 64);
			*line = pat(i);
			w[i] = (uint32_t)(uintptr_t)line;
			s += pat(i);
		}
		return s;
	default:                                                /* copy, set: every place an operation touches */
		for (uint32_t o = 0; o < (c->q ? c->p : 1); o++)
			for (uint32_t i = 0; i < n; i++) { *W(c, GA + o * c->q + i * 4) = pat(i + o); *W(c, DST + o * c->q + i * 4) = 0; }
		return 0;
	}
}

extern void gm_dmac(uint8_t *d, const uint8_t *s, uint32_t n);          /* main.c */
static PSB_NOIPA void copies(const Case *c)
{
	uint8_t *d = g_ram + DST;
	const uint8_t *s = g_ram + GA;
	static void (*const F[5])(uint8_t *, const uint8_t *, uint32_t) = { NULL, c_words, c_vfpu, c_vfpu_cde, gm_dmac };
	uint32_t n = c->size, q = c->q, k = c->p;
	if (c->sub == 0) do { memcpy(d, s, n); d += q; s += q; } while (--k);
	else { void (*f)(uint8_t *, const uint8_t *, uint32_t) = F[c->sub]; do { f(d, s, n); d += q; s += q; } while (--k); }
}
static PSB_NOIPA void sets(const Case *c)
{
	uint8_t *d = g_ram + DST;
	static void (*const F[4])(uint8_t *, uint32_t, uint32_t) = { NULL, s_words, s_vfpu, s_vfpu_cde };
	uint32_t n = c->size, q = c->q, k = c->p;
	if (c->sub == 0) do { memset(d, 0x5A, n); d += q; } while (--k);
	else { void (*f)(uint8_t *, uint32_t, uint32_t) = F[c->sub]; do { f(d, 0x5A5A5A5Au, n); d += q; } while (--k); }
}

PSB_NOIPA uint32_t gm_run(const Case *c, uint32_t passes)
{
	static uint32_t (*const LAT[23])(const uint32_t *, uint32_t) = { k_lat_none0, k_lat_fill0, k_lat_early0, k_lat_none16, k_lat_fill16, k_lat_early16,
		k_lat_none32, k_lat_fill32, k_lat_early32, k_lat_none64, k_lat_fill64, k_lat_early64, k_lat_none128, k_lat_fill128, k_lat_early128,
		k_lath_none16, k_lath_fill16, k_lath_none32, k_lath_fill32, k_lath_none64, k_lath_fill64, k_lath_none128, k_lath_fill128 };
	static uint32_t (*const OB[6])(R5900Mem, uint32_t, uint32_t, uint32_t) = { k_obj_near, k_obj_far, k_obj_soa, k_obj_a1, k_obj_a2, k_obj_a4 };
	static uint32_t (*const SP[S_N])(R5900Ctx *, R5900Mem, uint32_t, uint32_t, uint32_t, uint32_t) = {
		k_spr_alias, k_spr_check, k_spr_split, k_spr_static, k_spr_staticu, k_spr_inplace };
	static uint32_t (*const SQ[4])(R5900Mem, uint32_t, uint32_t) = { k_seqf0, k_seqf1, k_seqf2, k_seqf4 };
	R5900Mem m = { base_of(c), 0x01FFFFFFu };
	uint32_t s = 0;
	do {
		switch (c->kern) {
		case K_EMPTY: break;
		case K_CHASE: s = k_chase(m, GA, c->items); break;
		case K_READ: s = k_read(m, GA, c->items); break;
		case K_WRITE: s = k_write(m, GA, c->items); break;
		case K_UPDATE: s = k_update(m, GA, c->items); break;
		case K_SPR: s = SP[c->sub](&s_ctx, m, GA, SPR_DST, SPR_PA, c->p); break;
		case K_OBJ: case K_AHEAD: s = OB[c->sub](m, GA, c->items, c->p); break;
		case K_CONF: s = (c->sub == 2 ? k_conf2 : c->sub == 3 ? k_conf3 : k_conf4)(m, GA, 512, c->p); break;
		case K_UNAL: s = (c->sub ? k_ulw : k_lw)(m, GA + c->q, c->items); break;
		case K_LAT: s = LAT[c->sub](W(c, GA), c->items); break;
		case K_SEQF: s = SQ[c->sub](m, GA, c->items); break;
		case K_WRCDE: s = (c->sub ? k_write_cde : k_write)(m, GA, c->items); break;
		case K_COPY: copies(c); break;
		case K_SET: sets(c); break;
		}
	} while (--passes);
	return s;
}

uint32_t gm_verify(const Case *c)
{
	const uint32_t *w = W(c, GA);
	uint32_t n = c->size / 4, bad = 0;
	switch (c->kern) {
	case K_WRITE: case K_WRCDE:
		for (uint32_t i = 0; i < n; i++) bad += w[i] != 0x1000 + i;
		break;
	case K_UPDATE:
		for (uint32_t i = 0; i < n; i++) {
			uint32_t k = i & 15;
			bad += w[i] != (k >= 8 && k < 11 ? pat(i - 8) + pat(i - 4) : pat(i));
		}
		break;
	case K_SPR:
		for (uint32_t r = 0; r < 256; r++) {
			uint32_t v[3];
			spr_rec(r, &v[0], &v[1], &v[2]);
			for (uint32_t k = 0; k < 16; k++) bad += W(c, SPR_DST)[r * 16 + k] != (k >= 8 && k < 11 ? v[k - 8] : pat(r * 16 + k));
		}
		break;
	case K_OBJ: case K_AHEAD:
		for (uint32_t i = 0; i < c->size; i++)
			for (int k = 0; k < 10; k++)
				bad += *W(c, field(c, i, k)) != (k < 7 ? pat(i * 7 + (uint32_t)k) : pat(i * 7 + (uint32_t)k - 6) + pat(i * 7 + (uint32_t)k - 3));
		break;
	case K_COPY: case K_SET:
		for (uint32_t o = 0; o < (c->q ? c->p : 1); o++)
			for (uint32_t i = 0; i < n; i++) bad += *W(c, DST + o * c->q + i * 4) != (c->kern == K_SET ? 0x5A5A5A5Au : pat(i + o));
		break;
	default: break;
	}
	return bad;
}
