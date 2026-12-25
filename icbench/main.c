/*
 * ICBENCH - how the amount and the placement of code set the speed of a PSP program: the 16 KB instruction cache.
 *
 * Part 1: synthetic code, generated in memory by gen.c (every address and instruction count is known).
 * Part 2: PS2RC output from TRANSBENCH (synthetic guest code): -O2 against -Os for a growing number of functions, and the
 *         64 clones of the cells whose clones differed in speed there.
 * Part 3: code executed from scratchpad, eDRAM and uncached RAM. This may hang the console, so it runs last: the counter
 *         window is closed and the main log is written before it.
 * A / B / C: A and C are a control (a 64 KB walk in part 1, four clones at -O2 in part 2), B is the case.
 */
#include <pspkernel.h>
#include <psppower.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include "psb_ku.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "psb.h"
#include "gen.h"
#include "r5900_rt.h"
#include "../transbench/gen/expect.h"

#define BUILD_NUM 1
PSP_MODULE_INFO("ICBENCH", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_SIZE_KB(-4096);
PSP_HEAP_THRESHOLD_SIZE_KB(4096);

#ifndef ROUNDS
#define ROUNDS 5
#endif
#define STACK_TOP 0xF000u

static uint32_t g_code[CODE_BYTES / 4] __attribute__((aligned(16384)));
static uint32_t g_walk[(64 * 1024 + 256) / 4] __attribute__((aligned(16384)));
static uint32_t g_table[TABLE_WORDS] PSB_ALIGN64;
static uint32_t g_data[64] PSB_ALIGN64;
typedef uint32_t (*code_fn)(uint32_t *data, uint32_t passes, const uint32_t *table);

/* ------------------------------------------------------------------ measuring */
typedef struct { uint32_t cyc, stall, imiss, dmiss, wb; } Smp;
typedef struct { uint32_t cyc, lo, hi, stall, imiss, dmiss, wb; } Res;
static int s_hw, s_wrong;

typedef struct { uint32_t w[HW_WORDS]; uint32_t cnt, us; } Snap;
static void snap_begin(Snap *s)
{
	s->us = psb_us();
	s->cnt = psb_emulator ? 0 : psb_count();
	psb_hw_snap(s->w);
}
static void snap_end(const Snap *a, Smp *o)
{
	static uint32_t w[HW_WORDS] PSB_ALIGN64;
	psb_hw_snap(w);
	uint32_t cnt = psb_emulator ? 0 : psb_count(), us = psb_us();
	o->cyc = s_hw ? w[HW_CPUCK] - a->w[HW_CPUCK] : psb_emulator ? (us - a->us) * 333u : cnt - a->cnt;
	o->stall = w[HW_STALL] - a->w[HW_STALL];
	o->imiss = w[HW_I_MISS] - a->w[HW_I_MISS];
	o->dmiss = w[HW_D_MISS] - a->w[HW_D_MISS];
	o->wb = w[HW_D_WB] - a->w[HW_D_WB];
}

static uint32_t median(uint32_t *v, int n, uint32_t *lo, uint32_t *hi)
{
	for (int i = 1; i < n; i++) {
		uint32_t x = v[i];
		int j = i;
		for (; j > 0 && v[j - 1] > x; j--) v[j] = v[j - 1];
		v[j] = x;
	}
	if (lo) *lo = v[0];
	if (hi) *hi = v[n - 1];
	return v[n / 2];
}
static void reduce(const Smp *s, Res *r)
{
	uint32_t v[ROUNDS];
#define MED(f, lo, hi) (__extension__({ for (int i = 0; i < ROUNDS; i++) v[i] = s[i].f; median(v, ROUNDS, lo, hi); }))
	r->cyc = MED(cyc, &r->lo, &r->hi);
	r->stall = MED(stall, NULL, NULL);
	r->imiss = MED(imiss, NULL, NULL);
	r->dmiss = MED(dmiss, NULL, NULL);
	r->wb = MED(wb, NULL, NULL);
#undef MED
}

static Snap s_snap PSB_ALIGN64;

/* one warm-up pass, then c->passes passes */
static void run_case(const Case *c, uint32_t passes, Smp *o)
{
	code_fn f = (code_fn)(uintptr_t)c->entry;
	if (f(g_data, 1, g_table) != c->sum) s_wrong++;
	snap_begin(&s_snap);
	uint32_t v = f(g_data, passes, g_table);
	snap_end(&s_snap, o);
	if (v != passes * c->sum) s_wrong++;
}

static void row(const char *g, const char *n, uint32_t p, uint32_t q, const Res r[3], double instr, uint32_t bytes, uint32_t touched)
{
	double ac = r[0].cyc ? 100.0 * ((double)r[2].cyc - r[0].cyc) / r[0].cyc : 0.0;
	char hw[64] = "-,-,-,-";                         /* not measured: no counter window */
	if (s_hw) snprintf(hw, sizeof hw, "%u,%u,%u,%u", (unsigned)r[1].stall, (unsigned)r[1].imiss, (unsigned)r[1].dmiss, (unsigned)r[1].wb);
	psb_log("R,%s,%s,%u,%u,%u,%u,%u,%u,%u,%.2f,%.0f,%u,%u,%s,%s\n", g, n, (unsigned)p, (unsigned)q, (unsigned)r[0].cyc,
	        (unsigned)r[1].cyc, (unsigned)r[2].cyc, (unsigned)r[1].lo, (unsigned)r[1].hi, ac, instr, (unsigned)bytes,
	        (unsigned)touched, hw,
	        ac > 1.0 || ac < -1.0 ? "noisy" : "");
}

/* ------------------------------------------------------------------ part 1 */
static void sync_code(void)
{
	sceKernelDcacheWritebackInvalidateAll();
	sceKernelIcacheInvalidateAll();
}

static void part1(void)
{
	static Case ctl, c;
	static Smp s[3][ROUNDS];
	Res r[3];
	walk_build(64 * 1024, g_walk, (uint32_t)(uintptr_t)g_walk, &ctl);
	ctl.passes = 6;
	for (int i = 0; i < case_count() && !psb_exit; i++) {
		case_build(i, g_code, (uint32_t)(uintptr_t)g_code, g_table, &c);
		sync_code();
		for (int k = 0; k < ROUNDS; k++) {
			run_case(&ctl, ctl.passes, &s[0][k]);
			run_case(&c, c.passes, &s[1][k]);
			run_case(&ctl, ctl.passes, &s[2][k]);
		}
		for (int x = 0; x < 3; x++) reduce(s[x], &r[x]);
		row(c.group, c.name, c.p, c.q, r, (double)c.fixed + (double)c.passes * c.per_pass, c.bytes, c.touched);
		if (i % 4 == 0) pspDebugScreenPrintf(".");
		scePowerTick(0);
	}
}

/* ------------------------------------------------------------------ part 2: PS2RC code */
#define T(v, k) extern void *const v##_##k##_##k##_tab[NCLONES];
#define ALL10(v) T(v, list) T(v, upd) T(v, copy) T(v, mmi) T(v, mtx) T(v, fpb) T(v, call) T(v, ind) T(v, sw) T(v, i64)
ALL10(L4) ALL10(Os)
T(L3, copy) T(L2, mmi) T(L5, ind) T(tramp, call)
#undef T
#define T(v, k) v##_##k##_##k##_tab,
static void *const *const TABS[2][NKERN] = { { ALL10(L4) }, { ALL10(Os) } };
#undef T
static uint8_t g_ram[0x10000] PSB_ALIGN64;
static R5900Ctx g_ctx PSB_ALIGN64;
extern volatile uint32_t tb_fatal;

static void guest_reset(void)
{
	memset(g_ram, 0, sizeof g_ram);
	memcpy(g_ram, guest_init, sizeof guest_init);
	memset(&g_ctx, 0, sizeof g_ctx);
	g_ctx.ram = g_ram;
	g_ctx.ram_mask = 0x01FFFFFFu;
}

static inline uint32_t guest_call(void *f, const Kern *k, uint32_t clone, int host)
{
	R5900Ctx *c = &g_ctx;
	uint32_t a1 = k->a1 + k->a1step * clone;
	c->r[29].d[0] = STACK_TOP;
	if (host) return ((uint32_t (*)(R5900Ctx *, uint32_t, uint32_t, uint32_t, uint32_t))f)(c, k->a0, a1, k->a2, 0);
	c->r[4].d[0] = k->a0;
	c->r[5].d[0] = a1;
	c->r[6].d[0] = k->a2;
	((void (*)(R5900Ctx *))f)(c);
	return c->r[2].w[0];
}

/* kernels first..last of clones 0..n-1, each function once a pass: list, upd, ... of clone 0, then of clone 1, ... */
static PSB_NOIPA void frame(int os, int wide, uint32_t n, uint32_t passes)
{
	do
		for (uint32_t i = 0; i < n; i++)
			for (int k = 0; k < NKERN; k++) {
				if (!wide && (k == 2 || k == 3)) continue;        /* copy, mmi: 128-bit code */
				if (guest_call(TABS[os][k][i], &KERN[k], i, 0) != KERN[k].v0) s_wrong++;
			}
	while (--passes);
}

static void part2_flags(void)
{
	static const uint8_t N[] = { 1, 2, 3, 4, 6, 8, 12, 16, 32, 64 };
	static Smp s[3][ROUNDS];
	Res r[3];
	for (int wide = 0; wide < 2; wide++) {
		uint32_t gi = 0;
		for (int k = 0; k < NKERN; k++) if (wide || (k != 2 && k != 3)) gi += KERN[k].dyn;
		for (unsigned j = 0; j < sizeof N && !psb_exit; j++)
			for (int os = 0; os < 2; os++) {
				uint32_t n = N[j], p = 64u / n;
				for (int i = 0; i < ROUNDS; i++)
					for (int x = 0; x < 3; x++) {
						int o = x == 1 ? os : 0;
						uint32_t m = x == 1 ? n : 4, q = x == 1 ? p : 8;
						frame(o, wide, m, 1);
						snap_begin(&s_snap);
						frame(o, wide, m, q);
						snap_end(&s_snap, &s[x][i]);
					}
				for (int x = 0; x < 3; x++) reduce(s[x], &r[x]);
				row(wide ? "flags128" : "flags", os ? "Os" : "O2", n, p, r, (double)gi * n * p, 0, 0);   /* guest instructions */
				scePowerTick(0);
			}
		pspDebugScreenPrintf(".");
	}
}

/* every clone of a cell, hot: which ones are slow, and do they miss? */
static PSB_NOIPA void repeat(void *f, const Kern *k, uint32_t clone, int host, uint32_t n)
{
	do if (guest_call(f, k, clone, host) != k->v0) s_wrong++; while (--n);
}
static void part2_clones(void)
{
	static const struct { const char *name; void *const *tab; uint8_t kern, host; } C[] = {
		{ "L4_copy", L4_copy_copy_tab, 2, 0 }, { "L3_copy", L3_copy_copy_tab, 2, 0 }, { "L2_mmi", L2_mmi_mmi_tab, 3, 0 },
		{ "L4_ind", L4_ind_ind_tab, 7, 0 }, { "L5_ind", L5_ind_ind_tab, 7, 1 }, { "tramp_call", tramp_call_call_tab, 6, 0 },
	};
	static Smp s[ROUNDS];
	Res r;
	for (unsigned j = 0; j < sizeof C / sizeof C[0] && !psb_exit; j++)
		for (uint32_t i = 0; i < NCLONES; i++) {
			for (int k = 0; k < ROUNDS; k++) {
				repeat(C[j].tab[i], &KERN[C[j].kern], i, C[j].host, 3);
				snap_begin(&s_snap);
				repeat(C[j].tab[i], &KERN[C[j].kern], i, C[j].host, 64);
				snap_end(&s_snap, &s[k]);
			}
			reduce(s, &r);
			psb_log("K,%s,%u,%08x,%u,", C[j].name, (unsigned)i, (unsigned)(uintptr_t)C[j].tab[i], (unsigned)r.cyc);
			if (s_hw) psb_log("%u,%u,%u\n", (unsigned)r.imiss, (unsigned)r.dmiss, (unsigned)r.stall);
			else psb_log("-,-,-\n");
		}
}

/* ------------------------------------------------------------------ part 3: other memories, CP0 Count only */
static int part3(void)
{
	static const struct { const char *name; uint32_t base, buf, bytes; } M[] = {
		{ "ram", 0, 0, 12 * 1024 }, { "ram", 0, 0, 256 * 1024 }, { "ram_uncached", 1, 0, 12 * 1024 },
		{ "scratchpad", 0x00010000u, 0x00010000u, 12 * 1024 },
		{ "edram", 0x04100000u, 0x44100000u, 12 * 1024 }, { "edram", 0x04100000u, 0x44100000u, 256 * 1024 },
	};
	static Case c;
	int wrong = 0;
	psb_say("\nLast test: code in scratchpad and eDRAM. The main log is saved.\nIf the PSP hangs here, switch it off and tell the line below.\n");
	for (unsigned i = 0; i < sizeof M / sizeof M[0] && !psb_exit; i++) {
		uint32_t ram = (uint32_t)(uintptr_t)g_code;
		uint32_t *buf = M[i].buf ? (uint32_t *)(uintptr_t)M[i].buf : g_code;
		uint32_t base = M[i].base == 1 ? ram | 0x40000000u : M[i].base ? M[i].base : ram;
		uint32_t v[3][ROUNDS], bad = 0, passes = M[i].bytes > 16384 ? 4 : 1;
		psb_say("%s %u KB ... ", M[i].name, (unsigned)(M[i].bytes / 1024));
		sceDisplayWaitVblankStart();
		walk_build(M[i].bytes, buf, base, &c);
		sync_code();
		code_fn f = (code_fn)(uintptr_t)c.entry;
		for (int k = 0; k < ROUNDS; k++) {
			/* 0: every line comes from the memory; 1: the same with the code in L1 where it fits */
			sceKernelIcacheInvalidateAll();
			for (int x = 0; x < 2; x++) {
				uint32_t t = psb_emulator ? psb_us() : psb_count();
				uint32_t s = f(g_data, passes, g_table);
				v[x][k] = (psb_emulator ? psb_us() : psb_count()) - t;
				bad += s != passes * c.sum;
			}
		}
		psb_log("\nM,%s,%u,%u,%u,%u,%s\n", M[i].name, (unsigned)M[i].bytes, (unsigned)(c.fixed + passes * c.per_pass),
		        (unsigned)median(v[0], ROUNDS, NULL, NULL), (unsigned)median(v[1], ROUNDS, NULL, NULL), bad ? "WRONG RESULT" : "ok");
		wrong += bad != 0;
		pspDebugScreenPrintf("%s\n", bad ? "WRONG RESULT" : "ok");
		psb_log_next("icbench_exec");                 /* a file per memory: a hang loses nothing already measured */
	}
	psb_say("\n");
	return wrong;
}

int main(int argc, char **argv)
{
	psb_start(argc, argv, "icbench");
	psb_fpu_init(1);
	psb_vfpu_init();
	psb_say("ICBENCH b%d - code size and placement\n", BUILD_NUM);
	if (!psb_emulator) {
		psb_log("model %d\n", kuKernelGetModel());
		psb_ark_report();
		scePowerSetClockFrequency(333, 333, 166);
		sceKernelDelayThread(200000);
	}
	if (!psb_clock_report("start") && !psb_emulator) {
		psb_say("Set the CPU clock to 333 MHz in ARK and start again. Nothing was measured.\n");
		psb_finish();
		return 0;
	}
	psb_say("Do not press HOME, do not sleep. About a minute.\n\n");
	uint32_t t0 = psb_us();
	s_hw = psb_hw_open();
	psb_say("counter window: %s\n", s_hw ? "open" : psb_emulator ? "emulator, skipped" : "NOT OPEN, cycles from CP0 Count only");
	psb_log("%d cases, %d rounds\nH,group,name,p,q,A,B,C,Bmin,Bmax,AC%%,instructions,bytes,touched,stall,imiss,dmiss,dwb,note\n",
	        case_count(), ROUNDS);
	psb_say("generated code \n");
	part1();
	int wrong1 = s_wrong;
	psb_say("\nPS2RC code \n");
	guest_reset();
	part2_flags();
	psb_log("H,clone,cell,number,address,cycles,imiss,dmiss,stall   (64 calls)\n");
	part2_clones();
	psb_say("\nwrong results: %d generated, %d PS2RC, fatal %u\n", wrong1, s_wrong - wrong1, (unsigned)tb_fatal);
	int still = psb_hw_ok();
	psb_hw_close();
	psb_hw_report();
	if (s_hw && !still) psb_say("THE COUNTER WINDOW CLOSED DURING THE RUN: discard it\n");
	int ok = psb_clock_report("end");
	psb_say("main part %u s\n", (unsigned)((psb_us() - t0) / 1000000));
	psb_log("END,%s\n", !s_wrong && !tb_fatal && !psb_exit && (ok || psb_emulator) && still == s_hw ? "complete" : "INCOMPLETE");
	if (psb_log_next("icbench_exec") != 0) {
		psb_say("THE LOG WAS NOT WRITTEN (memory stick?): the last test is skipped\n");
		psb_finish();
		return 0;
	}
	psb_log("ICBENCH b%d, code in other memories%s\nM,memory,bytes,instructions,cycles after an I-cache invalidate,cycles again,result\n",
	        BUILD_NUM, psb_emulator ? ", EMULATOR" : "");
	int wrong3 = part3();
	ok = psb_clock_report("end of the last test");
	psb_log("END,%s\n", !wrong3 && (ok || psb_emulator) ? "complete" : "INCOMPLETE");
	psb_finish();
	return 0;
}
