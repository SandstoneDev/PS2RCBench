/*
 * GMEMBENCH kernels. All of them reach memory as PS2RC's translated code does: a 32-bit guest address, masked, plus the
 * host base of the window (rmb_* of the runtime header, lever set "y"). Every kernel is idempotent: a pass reads its
 * input, writes the same output as the pass before and returns the same sum, so any number of passes can be checked.
 */
#include <string.h>
#include "psb.h"
#include "r5900_rt.h"
#include "gmem.h"
#include "kern.h"
#define K PSB_NOIPA __attribute__((aligned(64), optimize("no-tree-loop-distribute-patterns")))
#define FILL(p) __asm__ volatile("cache 0x1e, 0(%0)" : : "r"(p) : "memory")     /* D-cache Fill */
#define CDE(p) __asm__ volatile("cache 0x18, 0(%0)" : : "r"(p) : "memory")      /* Create Dirty Exclusive: no read */

/* ---- part 1: windows */
K uint32_t k_chase(R5900Mem m, uint32_t a, uint32_t n)
{
	uint32_t s = 0;
	do { a = rmb_lw(m, a, 0); s += a; } while (--n);
	return s;
}
K uint32_t k_read(R5900Mem m, uint32_t a, uint32_t n)
{
	uint32_t s = 0;
	do {
		uint32_t v0 = rmb_lw(m, a, 0), v1 = rmb_lw(m, a, 4), v2 = rmb_lw(m, a, 8), v3 = rmb_lw(m, a, 12);
		s += v0; s += v1; s += v2; s += v3;
		v0 = rmb_lw(m, a, 16); v1 = rmb_lw(m, a, 20); v2 = rmb_lw(m, a, 24); v3 = rmb_lw(m, a, 28);
		s += v0; s += v1; s += v2; s += v3;
		a += 32;
	} while (n -= 8);
	return s;
}
#define W8 rmb_sw(m, a, 0, v); rmb_sw(m, a, 4, v + 1); rmb_sw(m, a, 8, v + 2); rmb_sw(m, a, 12, v + 3); \
	rmb_sw(m, a, 16, v + 4); rmb_sw(m, a, 20, v + 5); rmb_sw(m, a, 24, v + 6); rmb_sw(m, a, 28, v + 7)
K uint32_t k_write(R5900Mem m, uint32_t a, uint32_t n)
{
	uint32_t v = 0x1000;
	do { W8; a += 32; v += 8; W8; a += 32; v += 8; } while (n -= 16);
	return v;
}
K uint32_t k_write_cde(R5900Mem m, uint32_t a, uint32_t n)
{
	uint32_t v = 0x1000;
	do { CDE(rmb_base(m, a)); W8; a += 32; v += 8; W8; a += 32; v += 8; } while (n -= 16);
	return v;
}
/* a 64-byte record: 6 loads, 3 stores */
K uint32_t k_update(R5900Mem m, uint32_t a, uint32_t n)
{
	uint32_t s = 0;
	do {
		uint32_t x = rmb_lw(m, a, 0) + rmb_lw(m, a, 16), y = rmb_lw(m, a, 4) + rmb_lw(m, a, 20), z = rmb_lw(m, a, 8) + rmb_lw(m, a, 24);
		rmb_sw(m, a, 32, x); rmb_sw(m, a, 36, y); rmb_sw(m, a, 40, z);
		s += x ^ y ^ z;
		a += 64;
	} while (--n);
	return s;
}

/* ---- part 2: work in the PS2 scratchpad (guest 0x70000000), see spr.inc */
#define SPAD ((uint8_t *)0x00010000u)
#define SPADU ((uint8_t *)0x40010000u)
static inline uint8_t *split(R5900Mem m, uint32_t a) { return a >> 28 == 7 ? SPAD + (a & 0x3FFF) : m.ram + (a & RT_Y_MASK); }
#define LDP(p) (*(const uint32_t *)__builtin_assume_aligned(p, 4))
#define NAME k_spr_alias           /* now: the scratchpad is the first 16 KB of guest RAM, the mask maps it there */
#define RL(a, o) rmb_lw(m, a, o)
#define RS(a, o, v) rmb_sw(m, a, o, v)
#define SL RL
#define SS RS
#include "spr.inc"
#define NAME k_spr_check           /* PS2RC's trapping accessors: compare, slow call for 0x7000xxxx */
#define RL(a, o) rmbx_lw(c, m, a, o)
#define RS(a, o, v) rmbx_sw(c, m, a, o, v)
#define SL RL
#define SS RS
#include "spr.inc"
#define NAME k_spr_split           /* PSP scratchpad, a test on every access */
#define RL(a, o) LDP(split(m, (a) + (o)))
#define RS(a, o, v) (*(uint32_t *)split(m, (a) + (o)) = (v))
#define SL RL
#define SS RS
#include "spr.inc"
#define NAME k_spr_static          /* PSP scratchpad, the translator knows which accesses go there */
#define RL(a, o) rmb_lw(m, a, o)
#define RS(a, o, v) rmb_sw(m, a, o, v)
#define SL(a, o) LDP(SPAD + ((a) & 0x3FFF) + (o))
#define SS(a, o, v) (*(uint32_t *)(SPAD + ((a) & 0x3FFF) + (o)) = (v))
#include "spr.inc"
#define NAME k_spr_staticu         /* the same through the uncached address */
#define RL(a, o) rmb_lw(m, a, o)
#define RS(a, o, v) rmb_sw(m, a, o, v)
#define SL(a, o) (*(const volatile uint32_t *)(SPADU + ((a) & 0x3FFF) + (o)))
#define SS(a, o, v) (*(volatile uint32_t *)(SPADU + ((a) & 0x3FFF) + (o)) = (v))
#include "spr.inc"
#define INPLACE
#define NAME k_spr_inplace         /* no copies: the work done where the data is */
#define RL(a, o) rmb_lw(m, a, o)
#define RS(a, o, v) rmb_sw(m, a, o, v)
#define SL RL
#define SS RS
#include "spr.inc"

/* the slow path of the trapping accessors, as hle_mmio.c resolves plain memory */
uint32_t hle_ram_end = 0x02000000u;
static uint8_t *s_guest;
void k_guest(uint8_t *ram) { s_guest = ram; }
static uint32_t plain(uint32_t a) { return RTX_ALIAS(a); }
PSB_NOIPA uint64_t hle_mem_read(R5900Ctx *c, uint32_t a, int size)
{
	uint32_t o = plain(a);
	(void)c;
	if (o == 0xFFFFFFFFu) return 0;
	return size == 4 ? *(uint32_t *)(void *)(s_guest + o) : size == 2 ? *(uint16_t *)(void *)(s_guest + o) : s_guest[o];
}
PSB_NOIPA void hle_mem_write(R5900Ctx *c, uint32_t a, int size, uint64_t v)
{
	uint32_t o = plain(a);
	(void)c;
	if (o == 0xFFFFFFFFu) return;
	if (size == 4) *(uint32_t *)(void *)(s_guest + o) = (uint32_t)v;
	else if (size == 2) *(uint16_t *)(void *)(s_guest + o) = (uint16_t)v;
	else s_guest[o] = (uint8_t)v;
}

/* ---- part 3: layouts. An object = 7 words read, 3 written; the addresses come from a pointer list */
#define OBJ(name, O0, O1, O2, O3, O4, O5, O6, O7, O8, O9, PRE) \
K uint32_t name(R5900Mem m, uint32_t l, uint32_t n, uint32_t st) \
{ \
	uint32_t s = 0; (void)st; \
	do { \
		uint32_t a = rmb_lw(m, l, 0); \
		PRE; \
		uint32_t f = rmb_lw(m, a, O0), x = rmb_lw(m, a, O1), y = rmb_lw(m, a, O2), z = rmb_lw(m, a, O3); \
		x += rmb_lw(m, a, O4); y += rmb_lw(m, a, O5); z += rmb_lw(m, a, O6); \
		rmb_sw(m, a, O7, x); rmb_sw(m, a, O8, y); rmb_sw(m, a, O9, z); \
		s += (x ^ y ^ z) + f; \
		l += 4; \
	} while (--n); \
	return s; \
}
OBJ(k_obj_near, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, )
OBJ(k_obj_far, 0, 68, 72, 76, 136, 140, 144, 204, 208, 212, )
OBJ(k_obj_a1, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, FILL(rmb_base(m, rmb_lw(m, l, 4))))
OBJ(k_obj_a2, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, FILL(rmb_base(m, rmb_lw(m, l, 8))))
OBJ(k_obj_a4, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, FILL(rmb_base(m, rmb_lw(m, l, 16))))
/* structure of arrays: array k starts st bytes after array k - 1 */
K uint32_t k_obj_soa(R5900Mem m, uint32_t l, uint32_t n, uint32_t st)
{
	uint32_t s = 0;
	do {
		uint32_t a = rmb_lw(m, l, 0);
		uint32_t f = rmb_lw(m, a, 0), x = rmb_lw(m, a += st, 0), y = rmb_lw(m, a += st, 0), z = rmb_lw(m, a += st, 0);
		x += rmb_lw(m, a += st, 0); y += rmb_lw(m, a += st, 0); z += rmb_lw(m, a += st, 0);
		rmb_sw(m, a += st, 0, x); rmb_sw(m, a += st, 0, y); rmb_sw(m, a += st, 0, z);
		s += (x ^ y ^ z) + f;
		l += 4;
	} while (--n);
	return s;
}
/* k arrays read in step */
#define CONF(name, body) K uint32_t name(R5900Mem m, uint32_t a, uint32_t n, uint32_t st) \
{ uint32_t s = 0, b = a + st, c = b + st, d = c + st; (void)c; (void)d; \
	do { s += rmb_lw(m, a, 0) + rmb_lw(m, b, 0) body; a += 4; b += 4; c += 4; d += 4; } while (--n); return s; }
CONF(k_conf2, )
CONF(k_conf3, + rmb_lw(m, c, 0))
CONF(k_conf4, + rmb_lw(m, c, 0) + rmb_lw(m, d, 0))
K uint32_t k_lw(R5900Mem m, uint32_t a, uint32_t n)
{
	uint32_t s = 0;
	do { s += rmb_lw(m, a, 0); s += rmb_lw(m, a, 4); s += rmb_lw(m, a, 8); s += rmb_lw(m, a, 12); a += 16; } while (n -= 4);
	return s;
}
K uint32_t k_ulw(R5900Mem m, uint32_t a, uint32_t n)
{
	uint32_t s = 0;
	do { s += rmb_ulw(m, a, 0); s += rmb_ulw(m, a, 4); s += rmb_ulw(m, a, 8); s += rmb_ulw(m, a, 12); a += 16; } while (n -= 4);
	return s;
}

/* ---- part 4: CACHE Fill as a prefetch. l = host pointers, one random line each. k additions between the
   prefetch (or an early load) and the use of the value */
#define LAT(name, k, first, second) K uint32_t name(const uint32_t *l, uint32_t n) \
{ uint32_t s = 0, v = 0, t = 0, p; \
	__asm__ volatile(".set push\n .set noreorder\n 1: lw %3, 0(%4)\n addiu %4, %4, 4\n " first "\n .rept " #k "\n addiu %2, %2, 1\n .endr\n " \
	second "\n addiu %5, %5, -1\n bnez %5, 1b\n addu %0, %0, %1\n .set pop" \
	: "+r"(s), "+r"(v), "+r"(t), "=&r"(p), "+r"(l), "+r"(n) : : "memory"); return s; }
#define LAT3(k) LAT(k_lat_none##k, k, "nop", "lw %1, 0(%3)") LAT(k_lat_fill##k, k, "cache 0x1e, 0(%3)", "lw %1, 0(%3)") \
	LAT(k_lat_early##k, k, "lw %1, 0(%3)", "nop")
/* the same with k loads that hit (the list word just read) instead of the additions */
#define LATH(name, k, first) K uint32_t name(const uint32_t *l, uint32_t n) \
{ uint32_t s = 0, v = 0, t = 0, p; \
	__asm__ volatile(".set push\n .set noreorder\n 1: lw %3, 0(%4)\n addiu %4, %4, 4\n " first "\n .rept " #k "\n lw %2, -4(%4)\n .endr\n " \
	"lw %1, 0(%3)\n addiu %5, %5, -1\n bnez %5, 1b\n addu %0, %0, %1\n .set pop" \
	: "+r"(s), "+r"(v), "+r"(t), "=&r"(p), "+r"(l), "+r"(n) : : "memory"); return s; }
#define LATH2(k) LATH(k_lath_none##k, k, "nop") LATH(k_lath_fill##k, k, "cache 0x1e, 0(%3)")
LATH2(16) LATH2(32) LATH2(64) LATH2(128)
LAT3(0) LAT3(16) LAT3(32) LAT3(64) LAT3(128)
/* sequential reading with a Fill d bytes ahead, once a line */
#define SEQF(name, pre) K uint32_t name(R5900Mem m, uint32_t a, uint32_t n) \
{ uint32_t s = 0; do { uint8_t *h = rmb_base(m, a); (void)h; pre; \
	for (int i = 0; i < 64; i += 16) { s += rmb_lw(m, a, i); s += rmb_lw(m, a, i + 4); s += rmb_lw(m, a, i + 8); s += rmb_lw(m, a, i + 12); } \
	a += 64; } while (n -= 16); return s; }
SEQF(k_seqf0, )
SEQF(k_seqf1, FILL(h + 64))
SEQF(k_seqf2, FILL(h + 128))
SEQF(k_seqf4, FILL(h + 256))

/* ---- part 5: copies, host pointers, 16-byte aligned, n a multiple of 16 */
K void c_words(uint8_t *d, const uint8_t *s, uint32_t n)
{
	uint32_t *a = (uint32_t *)(void *)d;
	const uint32_t *b = (const uint32_t *)(const void *)s;
	do {
		uint32_t x = b[0], y = b[1], z = b[2], w = b[3];
		a[0] = x; a[1] = y; a[2] = z; a[3] = w;
		a += 4; b += 4;
	} while (n -= 16);
}
#define V16(o) "lv.q C000, " #o "(%1)\n sv.q C000, " #o "(%0)\n"
K void c_vfpu(uint8_t *d, const uint8_t *s, uint32_t n)
{
	for (; n >= 64; n -= 64, d += 64, s += 64)
		__asm__ volatile("lv.q C000, 0(%1)\n lv.q C010, 16(%1)\n lv.q C020, 32(%1)\n lv.q C030, 48(%1)\n"
		                 "sv.q C000, 0(%0)\n sv.q C010, 16(%0)\n sv.q C020, 32(%0)\n sv.q C030, 48(%0)\n" : : "r"(d), "r"(s) : "memory");
	for (; n; n -= 16, d += 16, s += 16) __asm__ volatile(V16(0) : : "r"(d), "r"(s) : "memory");
}
/* the destination is 64-byte aligned and n a multiple of 64 */
K void c_vfpu_cde(uint8_t *d, const uint8_t *s, uint32_t n)
{
	for (; n; n -= 64, d += 64, s += 64)
		__asm__ volatile("lv.q C000, 0(%1)\n lv.q C010, 16(%1)\n lv.q C020, 32(%1)\n lv.q C030, 48(%1)\n cache 0x18, 0(%0)\n"
		                 "sv.q C000, 0(%0)\n sv.q C010, 16(%0)\n sv.q C020, 32(%0)\n sv.q C030, 48(%0)\n" : : "r"(d), "r"(s) : "memory");
}
K void s_words(uint8_t *d, uint32_t v, uint32_t n)
{
	uint32_t *a = (uint32_t *)(void *)d;
	do { a[0] = v; a[1] = v; a[2] = v; a[3] = v; a += 4; } while (n -= 16);
}
#define SV "mtv %1, S000\n mtv %1, S001\n mtv %1, S002\n mtv %1, S003\n"
K void s_vfpu(uint8_t *d, uint32_t v, uint32_t n)
{
	__asm__ volatile(SV : : "r"(d), "r"(v));
	for (; n >= 64; n -= 64, d += 64)
		__asm__ volatile("sv.q C000, 0(%0)\n sv.q C000, 16(%0)\n sv.q C000, 32(%0)\n sv.q C000, 48(%0)\n" : : "r"(d) : "memory");
	for (; n; n -= 16, d += 16) __asm__ volatile("sv.q C000, 0(%0)\n" : : "r"(d) : "memory");
}
K void s_vfpu_cde(uint8_t *d, uint32_t v, uint32_t n)
{
	__asm__ volatile(SV : : "r"(d), "r"(v));
	for (; n; n -= 64, d += 64)
		__asm__ volatile("cache 0x18, 0(%0)\n sv.q C000, 0(%0)\n sv.q C000, 16(%0)\n sv.q C000, 32(%0)\n sv.q C000, 48(%0)\n" : : "r"(d) : "memory");
}
