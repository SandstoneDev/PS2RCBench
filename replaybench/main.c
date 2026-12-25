/*
 * REPLAYBENCH: a recorded sequence of calls, replayed with synthetic code in several link orders. MIT licence.
 * replay.bin (tools/replay_pack.py) holds sizes, places and runs of 64-byte blocks; the code is built here, in memory.
 * A / B / C: A and C are a 64 KB walk through other code, B one frame in one order. Row "no misses": runs of the same lengths inside 8 KB.
 */
#include <pspkernel.h>
#include <psppower.h>
#include <pspdebug.h>
#include <pspiofilemgr.h>
#include "psb_ku.h"
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "psb.h"
#include "../icbench/gen.h"

#define BUILD_NUM 1
PSP_MODULE_INFO("REPLAYBENCH", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER);
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_SIZE_KB(-1024);
#ifndef ROUNDS
#define ROUNDS 5
#endif
#define IDEAL 128u                                         /* blocks of the "no misses" code: 8 KB */
#define MAXRUN 64u

typedef struct { char name[24]; uint32_t bytes, pos[]; } Order;
typedef struct { char name[16]; uint32_t n; const uint32_t *miss, *seg; } Frame;
static struct { uint32_t nf, no, nfr, maxcode, full; const uint32_t *size; const Order *ord[16]; Frame fr[8]; } F;
static uint32_t *s_code, *s_tab;                           /* s_tab: address, blocks; address 0 is the end */
static uint32_t s_walk[(64 * 1024 + 256) / 4] __attribute__((aligned(16384)));
static uint32_t s_data[64] PSB_ALIGN64, s_exit[4] PSB_ALIGN64;
static int s_hw, s_wrong;
typedef uint32_t (*walk_fn)(uint32_t *, uint32_t, const uint32_t *);

/* ---- the code. A block adds its own number to v0, works, and either falls into the next block or takes the next run
   from the table. a0 data, v1 table, a2 blocks left. Words of a block: 1 + body + 7; the last block of a function also holds
   the rest of its size. */
enum { V0 = 2, V1, A0, A1, A2, A3, T0, T1, T2, T3, T4, T5, T6, T9 = 25 };
#define I(op, rs, rt, imm) ((uint32_t)(op) << 26 | (uint32_t)(rs) << 21 | (uint32_t)(rt) << 16 | ((uint32_t)(imm) & 0xFFFFu))
#define R(fn, rs, rt, rd, sa) ((uint32_t)(rs) << 21 | (uint32_t)(rt) << 16 | (uint32_t)(rd) << 11 | (uint32_t)(sa) << 6 | (fn))
static uint32_t number(uint32_t f, uint32_t b) { return ((f * 37u + b) & 0x3FFFu) + 1u; }
static uint32_t *block(uint32_t *p, uint32_t f, uint32_t b, uint32_t words)
{
	uint32_t o = (f + b) * 12u & 0xFCu;
	const uint32_t body[8] = { I(35, A0, T0, o), R(33, T1, T0, T1, 0), R(0, 0, T1, T2, 3), R(38, T2, T0, T3, 0),
		(f + b) & 1 ? I(43, A0, T3, o ^ 0x40u) : I(36, A0, T4, o ^ 0x80u), I(12, T3, T5, 0xFF), R(33, T4, T5, T6, 0), R(2, 0, T6, T5, 1) };
	*p++ = I(9, V0, V0, number(f, b));
	for (uint32_t i = 0; i + 8 < words; i++) *p++ = i < 8 ? body[i] : R(33, T4, T5, T6, 0);
	*p++ = I(9, A2, A2, -1);
	*p++ = I(7, A2, 0, 5);                                 /* bgtz: over the next five words */
	*p++ = R(33, T4, T5, T6, 0);
	*p++ = I(35, V1, T9, 0);
	*p++ = I(35, V1, A2, 4);
	*p++ = R(8, T9, 0, 0, 0);
	*p++ = I(9, V1, V1, 8);
	return p;
}
static uint32_t blocks_of(uint32_t f) { uint32_t n = F.size[f] / 64; return n ? n : 1; }
static uint32_t words_of(uint32_t f, uint32_t b)
{
	uint32_t n = blocks_of(f);
	return b + 1 < n ? 16u : (F.size[f] - 64u * (n - 1)) / 4u;
}
static void build(const Order *o)
{
	memset(s_code, 0, F.maxcode + 64);
	for (uint32_t f = 0; f < F.nf; f++) {
		uint32_t *p = s_code + o->pos[f] / 4, n = blocks_of(f);
		for (uint32_t b = 0; b < n; b++) p = block(p, f, b, words_of(f, b));
	}
}
static void build_ideal(void)
{
	uint32_t *p = s_code;
	for (uint32_t b = 0; b < IDEAL; b++) p = block(p, 0, b, 16);
}
/* the run table of a frame; returns the right sum, *instr: instructions of one pass */
static uint32_t table(const Frame *fr, const Order *o, uint32_t *instr)
{
	uint32_t sum = 0, n = 0, *t = s_tab;
	for (uint32_t i = 0; i < fr->n; i++) {
		uint32_t s = fr->seg[i], f = s >> 18, a = s >> 8 & 0x3FF, k = s & 0xFF;
		if (o) {
			*t++ = (uint32_t)(uintptr_t)s_code + o->pos[f] + 64 * a;
			for (uint32_t b = a; b < a + k; b++) { sum += number(f, b); n += words_of(f, b) - 4; }
		} else {
			a = (f * 7 + a) & (IDEAL - MAXRUN - 1);
			*t++ = (uint32_t)(uintptr_t)s_code + 64 * a;
			for (uint32_t b = a; b < a + k; b++) sum += number(0, b);
			n += 12 * k;
		}
		n += 4;                                            /* the run's end takes the next one */
		*t++ = k;
	}
	*t++ = (uint32_t)(uintptr_t)s_exit;
	*t = 0;
	*instr = n;
	return sum;
}
static PSB_NOIPA uint32_t replay(void)
{
	register uint32_t v0 __asm__("$2") = 0, v1 __asm__("$3") = (uint32_t)(uintptr_t)(s_tab + 2), a0 __asm__("$4") = (uint32_t)(uintptr_t)s_data;
	register uint32_t a2 __asm__("$6") = s_tab[1], t9 __asm__("$25") = s_tab[0];
	__asm__ volatile("jalr %4\n\tnop" : "+r"(v0), "+r"(v1), "+r"(a0), "+r"(a2), "+r"(t9)
	                 : : "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$31", "memory");
	return v0;
}

/* ---- measuring, as in ICBENCH */
typedef struct { uint32_t cyc, stall, imiss, dmiss; } Smp;
static uint32_t s_w0[HW_WORDS] PSB_ALIGN64, s_w1[HW_WORDS] PSB_ALIGN64, s_c0, s_u0;
static void begin(void) { s_u0 = psb_us(); s_c0 = psb_emulator ? 0 : psb_count(); psb_hw_snap(s_w0); }
static void end(Smp *o)
{
	psb_hw_snap(s_w1);
	uint32_t c = psb_emulator ? 0 : psb_count(), u = psb_us();
	o->cyc = s_hw ? s_w1[HW_CPUCK] - s_w0[HW_CPUCK] : psb_emulator ? (u - s_u0) * 333u : c - s_c0;
	o->stall = s_w1[HW_STALL] - s_w0[HW_STALL];
	o->imiss = s_w1[HW_I_MISS] - s_w0[HW_I_MISS];
	o->dmiss = s_w1[HW_D_MISS] - s_w0[HW_D_MISS];
}
static int cmp_u(const void *a, const void *b)
{
	uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
	return x < y ? -1 : x > y;
}
static Smp median(const Smp *s, uint32_t *lo, uint32_t *hi)
{
	Smp m;
	for (int f = 0; f < 4; f++) {
		uint32_t v[ROUNDS];
		for (int i = 0; i < ROUNDS; i++) v[i] = ((const uint32_t *)&s[i])[f];
		qsort(v, ROUNDS, 4, cmp_u);
		((uint32_t *)&m)[f] = v[ROUNDS / 2];
		if (!f) { *lo = v[0]; *hi = v[ROUNDS - 1]; }
	}
	return m;
}
static Case s_ctl;
static void walk(Smp *o)
{
	walk_fn f = (walk_fn)(uintptr_t)s_ctl.entry;
	if (f(s_data, 1, NULL) != s_ctl.sum) s_wrong++;
	begin();
	uint32_t v = f(s_data, 8, NULL);
	end(o);
	if (v != 8 * s_ctl.sum) s_wrong++;
}
static double cell(const char *name, const Frame *fr, const Order *o, uint32_t model)
{
	static Smp s[3][ROUNDS];
	uint32_t instr, sum = table(fr, o, &instr), lo, hi, passes = 4000000u / instr + 1, blocks = 0;
	for (uint32_t i = 0; i < fr->n; i++) blocks += fr->seg[i] & 0xFF;
	sceKernelDcacheWritebackInvalidateAll();
	sceKernelIcacheInvalidateAll();
	for (int k = 0; k < ROUNDS; k++) {
		walk(&s[0][k]);
		if (replay() != sum) s_wrong++;                    /* warm: a frame follows a frame */
		uint32_t v = 0;
		begin();
		for (uint32_t p = 0; p < passes; p++) v += replay();
		end(&s[1][k]);
		if (v != passes * sum) s_wrong++;
		walk(&s[2][k]);
	}
	Smp a = median(s[0], &lo, &hi), c = median(s[2], &lo, &hi), b = median(s[1], &lo, &hi);
	double ac = a.cyc ? 100.0 * ((double)c.cyc - a.cyc) / a.cyc : 0;
	psb_log("P,%s,%s,%.0f,%.0f,%.0f,%.2f,%u,%u,%.0f,%.0f,%.0f,%u,%s\n", fr->name, name, (double)b.cyc / passes, (double)lo / passes, (double)hi / passes,
	        ac, (unsigned)instr, (unsigned)blocks, (double)b.stall / passes, (double)b.imiss / passes, (double)b.dmiss / passes, (unsigned)model,
	        ac > 1 || ac < -1 ? "noisy" : "");
	scePowerTick(0);
	return (double)b.cyc / passes;
}

/* ---- the file */
static uint32_t mallinfo_free(void)                        /* the largest block malloc still gives, to 256 KB */
{
	uint32_t n = 56u << 20;
	for (; n; n -= 256u << 10) { void *p = malloc(n); if (p) { free(p); break; } }
	return n;
}
static int load(const char *path)
{
	SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
	if (fd < 0) return 0;
	int32_t n = sceIoLseek32(fd, 0, PSP_SEEK_END);
	sceIoLseek32(fd, 0, PSP_SEEK_SET);
	uint32_t *b = n > 24 ? memalign(64, (size_t)n) : NULL;
	int ok = b && sceIoRead(fd, b, (SceSize)n) == n;
	sceIoClose(fd);
	if (!ok || memcmp(b, "RPL1", 4)) return 0;
	uint32_t h = 2166136261u;
	for (int32_t i = 0; i < n / 4; i++) h = (h ^ b[i]) * 16777619u;
	const uint32_t *p = b + 6, *e = b + n / 4;
	F.nf = b[1]; F.no = b[2]; F.nfr = b[3]; F.maxcode = b[4]; F.full = b[5];
	if (!F.nf || F.nf > 16384 || !F.no || F.no > 16 || !F.nfr || F.nfr > 8 || F.maxcode > 12u << 20) return 0;
	F.size = p;
	p += F.nf;
	uint32_t most = 0;
	for (uint32_t i = 0; i < F.no; i++) {
		F.ord[i] = (const Order *)(const void *)p;
		p += 7 + F.nf;
		if (p > e) return 0;
		for (uint32_t f = 0; f < F.nf; f++)
			if (F.size[f] < 32 || F.size[f] & 3 || F.ord[i]->pos[f] & 3 || F.ord[i]->pos[f] > F.maxcode || F.size[f] > F.maxcode - F.ord[i]->pos[f]) return 0;
	}
	for (uint32_t i = 0; i < F.nfr; i++) {
		if (p + 5 + F.no > e) return 0;
		memcpy(F.fr[i].name, p, 16);
		F.fr[i].name[15] = 0;
		F.fr[i].n = p[4];
		F.fr[i].miss = p + 5;
		F.fr[i].seg = p + 5 + F.no;
		if (!F.fr[i].n || F.fr[i].n > 1000000 || F.fr[i].seg + F.fr[i].n > e) return 0;
		p = F.fr[i].seg + F.fr[i].n;
		if (F.fr[i].n > most) most = F.fr[i].n;
		for (uint32_t k = 0; k < F.fr[i].n; k++) {
			uint32_t s = F.fr[i].seg[k], c = s & 0xFF;
			if (s >> 18 >= F.nf || !c || c > MAXRUN || (s >> 8 & 0x3FF) + c > blocks_of(s >> 18)) return 0;
		}
	}
	psb_say("memory: %u KB needed, %u KB free\n", (unsigned)((F.maxcode + (most + 1) * 8) >> 10), (unsigned)(mallinfo_free() >> 10));
	s_code = memalign(16384, F.maxcode + 64 < IDEAL * 64 ? IDEAL * 64 : F.maxcode + 64);
	s_tab = memalign(64, (most + 1) * 8);
	psb_log("%s: %d bytes, sum %08X, %u functions, %u orders, %u frames, code %u KB, body %s\n", path, (int)n, (unsigned)h, (unsigned)F.nf, (unsigned)F.no,
	        (unsigned)F.nfr, (unsigned)(F.maxcode >> 10), F.full ? "full" : "sites");
	return s_code && s_tab;
}

int main(int argc, char **argv)
{
	psb_start(argc, argv, "replaybench");
	psb_fpu_init(1);
	psb_say("REPLAYBENCH b%d - link order on a recorded frame\n", BUILD_NUM);
	psb_log("model %d\n", kuKernelGetModel());
	psb_ark_report();
	int ok = psb_clock_report("start") || psb_emulator;
	if (!ok) psb_say("Set the CPU clock to 333 MHz in ARK and start again. Nothing was measured.\n");
	else if (!load("replay.bin")) { psb_say("replay.bin is missing, damaged or too big for the memory\n"); ok = 0; }
	if (!ok) { psb_log("END,INCOMPLETE\n"); psb_finish(); return 0; }
	psb_say("Do not press HOME, do not sleep. One to several minutes.\n");
	uint32_t t0 = psb_us();
	s_exit[0] = R(8, 31, 0, 0, 0);                         /* jr ra */
	walk_build(64 * 1024, s_walk, (uint32_t)(uintptr_t)s_walk, &s_ctl);
	s_hw = psb_hw_open();
	psb_say("counter window: %s\n", s_hw ? "open" : psb_emulator ? "emulator, skipped" : "NOT OPEN");
	psb_log("H,frame,order,cycles a frame,least,most,AC %%,instructions,blocks,stall,I misses,D misses,model I misses,note\n");
	double before[8][2] = { { 0 } };
	for (uint32_t i = 0; i <= F.no + 2 && !psb_exit; i++) {     /* "no misses", the orders, the first order and "no misses" again */
		const Order *o = i == 0 || i == F.no + 2 ? NULL : F.ord[i <= F.no ? i - 1 : 0];
		char name[40];
		snprintf(name, sizeof name, "%.23s%s", o ? o->name : "no misses", i > F.no ? " (control)" : "");
		if (o) build(o); else build_ideal();
		for (uint32_t k = 0; k < F.nfr && !psb_exit; k++) {
			double c = cell(name, &F.fr[k], o, o ? F.fr[k].miss[i <= F.no ? i - 1 : 0] : 0);
			if (i < 2) before[k][i] = c;
			if (i > F.no) psb_log("control,%s,%s: %.2f %% from the first time\n", F.fr[k].name, name, 100.0 * (c / before[k][o != NULL] - 1.0));
		}
		pspDebugScreenPrintf(".");
	}
	int still = psb_hw_ok();
	psb_hw_close();
	psb_hw_report();
	if (s_hw && !still) psb_say("THE COUNTER WINDOW CLOSED DURING THE RUN: discard it\n");
	ok = psb_clock_report("end") || psb_emulator;
	psb_say("\ntotal %u s, wrong results: %d\n", (unsigned)((psb_us() - t0) / 1000000), s_wrong);
	psb_log("END,%s\n", !s_wrong && !psb_exit && ok && still == s_hw ? "complete" : "INCOMPLETE");
	psb_finish();
	return 0;
}
