/*
 * TRANSBENCH - what a guest (PS2 EE) instruction costs on a real PSP, per code-generation strategy.
 *
 * Ten synthetic guest functions, translated by PS2RC at five back-end levels (L0-L4), plus L5 (arguments in host
 * registers), native C (N) and single substitutions relative to L4. Every cell is measured
 *   hot   one function called repeatedly: code and data in L1; 8 clones at different addresses (placement spread)
 *   cold  64 clones called once each right after both caches were emptied: all code comes from DRAM
 * as A / B / C: A and C are the control (L4 of the same kernel), B is the cell.
 * Numbers: CPU cycles (counter window), instruction / data misses, memory-stall cycles. See README.md.
 */
#include <pspkernel.h>
#include <psppower.h>
#include <pspdebug.h>
#include "psb_ku.h"
#include <stddef.h>
#include <string.h>
#include "psb.h"
#include "r5900_rt.h"
#include "gen/expect.h"

#define BUILD_NUM 1
PSP_MODULE_INFO("TRANSBENCH", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_SIZE_KB(-4096);
PSP_HEAP_THRESHOLD_SIZE_KB(4096);

#ifndef ROUNDS
#define ROUNDS 5
#endif
#define HOT_CLONES 8
#define HOT_CALLS 128
#define WARM_CALLS 3
#define STACK_TOP 0xF000u
#define HASH_BYTES 0xE000u

enum { K_CTX, K_HOST, K_NATIVE };
typedef struct { const char *group, *variant; uint8_t kern, kind; void *const *tab; } Cell;
#define CELL(g, v, k, n, kind) extern void *const v##_##k##_##k##_tab[NCLONES];
#include "gen/cells.h"
#undef CELL
#define CELL(g, v, k, n, kind) { #g, #v, n, kind, v##_##k##_##k##_tab },
static const Cell CELLS[] = {
#include "gen/cells.h"
};
#undef CELL
#define NCELLS ((int)(sizeof CELLS / sizeof CELLS[0]))

/* the PC tools (tools/check_elf.py) set up the context by these offsets */
_Static_assert(offsetof(R5900Ctx, ram) == 684 && offsetof(R5900Ctx, ram_mask) == 688, "context layout");
uint8_t g_ram[0x10000] PSB_ALIGN64;
R5900Ctx g_ctx PSB_ALIGN64;
extern volatile uint32_t tb_fatal;
void tb_empty(void);
void flat_ind_disp_init(void);

static void guest_reset(void)
{
	memset(g_ram, 0, sizeof g_ram);
	memcpy(g_ram, guest_init, sizeof guest_init);
	memset(&g_ctx, 0, sizeof g_ctx);
	g_ctx.ram = g_ram;
	g_ctx.ram_mask = 0x01FFFFFFu;
}

static uint32_t guest_hash(void)
{
	const uint32_t *p = (const uint32_t *)g_ram;
	uint32_t h = 0x811C9DC5u;
	for (uint32_t i = 0; i < HASH_BYTES / 4; i++) h = (h ^ p[i]) * 0x01000193u;
	return h;
}

/* n calls: clone i, i + st, ...; the guest arguments are set for every call as a translated caller would */
typedef void (*fn_ctx)(R5900Ctx *);
typedef uint32_t (*fn_host)(R5900Ctx *, uint32_t, uint32_t, uint32_t, uint32_t);
typedef uint32_t (*fn_nat)(uint8_t *, uint32_t, uint32_t, uint32_t);

static PSB_NOIPA uint32_t run_ctx(void *const *tab, const Kern *k, uint32_t i, uint32_t st, uint32_t n)
{
	R5900Ctx *c = &g_ctx;
	uint32_t a1 = k->a1 + k->a1step * i;
	void *const *f = tab + i;
	do {
		c->r[4].d[0] = k->a0;
		c->r[5].d[0] = a1;
		c->r[6].d[0] = k->a2;
		c->r[29].d[0] = STACK_TOP;
		((fn_ctx)*f)(c);
		f += st;
		a1 += st ? k->a1step : 0;
	} while (--n);
	return c->r[2].w[0];
}

static PSB_NOIPA uint32_t run_host(void *const *tab, const Kern *k, uint32_t i, uint32_t st, uint32_t n)
{
	R5900Ctx *c = &g_ctx;
	uint32_t a1 = k->a1 + k->a1step * i, r;
	void *const *f = tab + i;
	do {
		c->r[29].d[0] = STACK_TOP;
		r = ((fn_host)*f)(c, k->a0, a1, k->a2, 0);
		f += st;
		a1 += st ? k->a1step : 0;
	} while (--n);
	return r;
}

static PSB_NOIPA uint32_t run_nat(void *const *tab, const Kern *k, uint32_t i, uint32_t st, uint32_t n)
{
	uint32_t a1 = k->a1 + k->a1step * i, r;
	void *const *f = tab + i;
	do {
		r = ((fn_nat)*f)(g_ram, k->a0, a1, k->a2);
		f += st;
		a1 += st ? k->a1step : 0;
	} while (--n);
	return r;
}

static inline uint32_t run(const Cell *c, void *const *tab, uint32_t i, uint32_t st, uint32_t n)
{
	const Kern *k = &KERN[c->kern];
	return c->kind == K_CTX ? run_ctx(tab, k, i, st, n) : c->kind == K_HOST ? run_host(tab, k, i, st, n) : run_nat(tab, k, i, st, n);
}

/* ------------------------------------------------------------------ one measured segment */
typedef struct { uint32_t w[HW_WORDS]; uint32_t cnt, us; } Seg;      /* cnt: CP0 Count, us: system time */
static int s_hw;

static void segment(const Cell *c, void *const *tab, int cold, uint32_t clone, Seg *s)
{
	static uint32_t a[HW_WORDS] PSB_ALIGN64, b[HW_WORDS] PSB_ALIGN64;
	uint32_t n = cold ? NCLONES : HOT_CALLS;
	if (cold) {
		/* the data cache too: else each segment starts with what the one before it left (A after C, B after A) */
		sceKernelDcacheWritebackInvalidateAll();
		sceKernelIcacheInvalidateAll();
	} else run(c, tab, clone, 0, WARM_CALLS);
	uint32_t c0 = psb_emulator ? 0 : psb_count(), t0 = psb_us();
	psb_hw_snap(a);
	run(c, tab, clone, (uint32_t)cold, n);
	psb_hw_snap(b);
	uint32_t t1 = psb_us(), c1 = psb_emulator ? 0 : psb_count();
	for (int i = 0; i < HW_WORDS; i++) s->w[i] = b[i] - a[i];
	s->us = t1 - t0;
	s->cnt = c1 - c0;
	if (!s_hw) s->w[HW_CPUCK] = psb_emulator ? s->us * 333u : s->cnt;
}

static uint32_t median(uint32_t *v, int n)
{
	for (int i = 1; i < n; i++) {
		uint32_t x = v[i];
		int j = i;
		for (; j > 0 && v[j - 1] > x; j--) v[j] = v[j - 1];
		v[j] = x;
	}
	return v[n / 2];
}

/* counters reported per call, in this order */
static const uint8_t REP[] = { HW_STALL, HW_INTERNAL, HW_COPZ, HW_I_MISS, HW_D_MISS, HW_D_WB, HW_C_LOAD, HW_C_STORE, HW_FPU, HW_VFPU_INS };
#define NREP ((int)sizeof REP)
#define MAXS (HOT_CLONES * ROUNDS)

typedef struct { uint32_t med, lo, hi; double rep[NREP]; double cnt, us; } Res;   /* cycles of a segment */

static void reduce(const Seg *s, int clones, Res *r)       /* s[clone][round] */
{
	static uint32_t v[MAXS];
	uint32_t pc[HOT_CLONES];
	for (int k = 0; k < clones; k++) {
		for (int j = 0; j < ROUNDS; j++) v[j] = s[k * ROUNDS + j].w[HW_CPUCK];
		pc[k] = median(v, ROUNDS);
	}
	r->med = median(pc, clones);
	r->lo = pc[0];
	r->hi = pc[clones - 1];
	for (int i = 0; i < NREP; i++) {
		for (int j = 0; j < clones * ROUNDS; j++) v[j] = s[j].w[REP[i]];
		r->rep[i] = median(v, clones * ROUNDS);
	}
	for (int j = 0; j < clones * ROUNDS; j++) v[j] = s[j].cnt;
	r->cnt = median(v, clones * ROUNDS);
	for (int j = 0; j < clones * ROUNDS; j++) v[j] = s[j].us;
	r->us = median(v, clones * ROUNDS);
}

static Seg s_seg[3][MAXS];
static void *s_empty[NCLONES];

/* empty[kind][cold]: the harness itself (call loop, argument stores, snapshots) around an empty function */
static Res s_empty_res[3][2];

static void measure(const Cell *b, const Cell *ctl, int cold, Res out[3])
{
	int clones = cold ? 1 : HOT_CLONES;
	for (int k = 0; k < clones; k++)
		for (int r = 0; r < ROUNDS; r++)
			for (int x = 0; x < 3; x++) {
				const Cell *c = x == 1 ? b : ctl;
				segment(c, c->tab, cold, cold ? 0 : (uint32_t)(k * (NCLONES / HOT_CLONES) + 3), &s_seg[x][k * ROUNDS + r]);
			}
	for (int x = 0; x < 3; x++) reduce(s_seg[x], clones, &out[x]);
}

static void report(const Cell *b, const Cell *ctl, int cold, const Res r[3])
{
	const Res *eb = &s_empty_res[b->kind][cold], *ec = &s_empty_res[ctl->kind][cold];
	double n = cold ? NCLONES : HOT_CALLS;
	double a = (r[0].med - (double)ec->med) / n, c = (r[2].med - (double)ec->med) / n, v = (r[1].med - (double)eb->med) / n;
	double ac = a > 0 ? 100.0 * (c - a) / a : 0.0;
	psb_log("R,%s,%s,%s,%s,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f", cold ? "cold" : "hot", b->group, b->variant, KERN[b->kern].name,
	        a, v, c, (r[1].lo - (double)eb->med) / n, (r[1].hi - (double)eb->med) / n, ac);
	for (int i = 0; i < NREP; i++) psb_log(",%.3f", (r[1].rep[i] - eb->rep[i]) / n);
	psb_log(",%.0f,%.0f,%.0f%s\n", (double)r[1].med, r[1].cnt, r[1].us, ac > 1.0 || ac < -1.0 ? ",noisy" : ",");
}

/* the guest's callee-saved registers and stack pointer in the context: a variant must leave them as they were */
static void guest_saved_set(void)
{
	for (uint32_t r = 16; r < 24; r++)
		for (uint32_t k = 0; k < 4; k++) g_ctx.r[r].w[k] = 0x01010101u * r + k;
}
static int guest_saved_ok(int kind)
{
	int ok = kind == K_NATIVE || g_ctx.r[29].w[0] == STACK_TOP;
	for (uint32_t r = 16; r < 24; r++)
		for (uint32_t k = 0; k < 4; k++) ok &= g_ctx.r[r].w[k] == 0x01010101u * r + k;
	return ok;
}

static int check(const Cell *c)
{
	const Kern *k = &KERN[c->kern];
	int bad = 0;
	for (uint32_t i = 0; i < NCLONES; i++) {
		guest_reset();
		guest_saved_set();
		tb_fatal = 0;
		uint32_t v = 0;
		for (int j = 0; j < 2; j++) v = run(c, c->tab, i, 0, 1);
		uint32_t h = guest_hash();
		int saved = guest_saved_ok(c->kind);
		if (v != k->v0 || h != k->hash || tb_fatal || !saved) {
			if (!bad) psb_log("BAD,%s,%s,%s,clone %u,v0 %08x want %08x,mem %08x want %08x,fatal %08x,saved registers %s\n", c->group, c->variant,
			                  k->name, (unsigned)i, (unsigned)v, (unsigned)k->v0, (unsigned)h, (unsigned)k->hash, (unsigned)tb_fatal, saved ? "ok" : "CHANGED");
			bad++;
		}
	}
	return bad;
}

int main(int argc, char **argv)
{
	static uint8_t bad[NCELLS];
	Res r[3];
	psb_start(argc, argv, "transbench");
	psb_fpu_init(1);
	psb_vfpu_init();
	psb_say("TRANSBENCH b%d - guest instruction cost per codegen strategy\n", BUILD_NUM);
	psb_log("%d cells, %d rounds, hot %d clones x %d calls, cold %d clones\n", NCELLS, ROUNDS, HOT_CLONES, HOT_CALLS, NCLONES);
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
	flat_ind_disp_init();

	int nbad = 0;
	uint32_t t0 = psb_us();
	for (int i = 0; i < NCELLS; i++) {
		int b = check(&CELLS[i]);
		bad[i] = b != 0;
		nbad += b != 0;
		scePowerTick(0);
	}
	psb_say("checksums: %d of %d cells correct (%u ms)\n", NCELLS - nbad, NCELLS, (unsigned)((psb_us() - t0) / 1000));

	s_hw = psb_hw_open();
	psb_say("counter window: %s\n", s_hw ? "open" : psb_emulator ? "emulator, skipped" : "NOT OPEN, cycles from CP0 Count only");
	guest_reset();
	for (int i = 0; i < NCLONES; i++) s_empty[i] = (void *)tb_empty;
	for (int kind = 0; kind < 3; kind++) {
		Cell e = { "empty", "empty", 0, (uint8_t)kind, s_empty };
		for (int cold = 0; cold < 2; cold++) {
			measure(&e, &e, cold, r);
			s_empty_res[kind][cold] = r[1];
			psb_log("E,%s,kind %d,%u,%u,%u,stall %.0f,imiss %.0f,dmiss %.0f\n", cold ? "cold" : "hot", kind, (unsigned)r[0].med,
			        (unsigned)r[1].med, (unsigned)r[2].med, r[1].rep[0], r[1].rep[3], r[1].rep[4]);
		}
	}
	psb_log("H,mode,group,variant,kernel,A,B,C,Bmin,Bmax,AC%%,stall,internal,copz,imiss,dmiss,dwb,cload,cstore,fpu,vfpu,"
	        "raw_cpuck,raw_count,raw_us,note   (per call, the empty call subtracted)\n");
	for (int cold = 0; cold < 2 && !psb_exit; cold++) {
		psb_say(cold ? "cold " : "hot  ");
		for (int i = 0; i < NCELLS && !psb_exit; i++) {
			const Cell *c = &CELLS[i], *ctl = NULL;
			for (int j = 0; j < NCELLS; j++)
				if (CELLS[j].kern == c->kern && !strcmp(CELLS[j].variant, "L4")) ctl = &CELLS[j];
			if (bad[i] || !ctl || bad[ctl - CELLS]) { psb_log("X,%s,%s,%s,%s,checksum\n", cold ? "cold" : "hot", c->group, c->variant, KERN[c->kern].name); continue; }
			measure(c, ctl, cold, r);
			report(c, ctl, cold, r);
			if (i % 4 == 0) pspDebugScreenPrintf(".");
			scePowerTick(0);
		}
		psb_say("\n");
	}
	int still = psb_hw_ok();
	psb_hw_close();
	psb_hw_report();
	if (s_hw && !still) psb_say("THE COUNTER WINDOW CLOSED DURING THE RUN: discard it\n");
	int ok = psb_clock_report("end");
	psb_say("total %u s\n", (unsigned)((psb_us() - t0) / 1000000));
	psb_log("END,%s\n", nbad == 0 && (ok || psb_emulator) && still == s_hw ? "complete" : "INCOMPLETE");
	psb_finish();
	return 0;
}
