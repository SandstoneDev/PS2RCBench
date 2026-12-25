/*
 * VUBENCH - PS2 VU0 / VU1 code on the PSP: what each way to run it costs and how exact it is.
 *   macro   five VU0 macro-mode functions: PS2RC output (FPU, lane by lane) in four forms, VFPU in three, plain C
 *   micro   a VCALLMS micro program: PS2RC's translation in two forms, an interpreter, VFPU; and an empty program
 *   ops     cycles of single VFPU / FPU instructions
 *   accuracy  VFPU results against the VU0 model, bit by bit
 *   vu1     64 vertices: transform on the CPU (FPU, VFPU) or copy them for the GE
 * Every cell's output is compared with the reference first. FPU cells must match it in every bit; for VFPU cells the
 * number of equal words and the largest distance in ulp are logged (that is a result, not an error).
 * A / B / C: A and C = the control (PS2RC's current form, "loc"), B = the cell.
 */
#include <pspkernel.h>
#include <psppower.h>
#include <pspdebug.h>
#include "psb_ku.h"
#include <stdio.h>
#include <string.h>
#include "psb.h"
#include "r5900_rt.h"
#include "vubench.h"
#include "gen/expect.h"

#define BUILD_NUM 1
PSP_MODULE_INFO("VUBENCH", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_SIZE_KB(-4096);
PSP_HEAP_THRESHOLD_SIZE_KB(4096);

#ifndef ROUNDS
#define ROUNDS 5
#endif
#define HOT_CALLS 32
#define WARM_CALLS 3
#define OUT_AT 0x8000u
#define OUT_END 0x8B00u

typedef struct { const char *group, *variant; uint8_t kern; void *const *tab; rt_vu0_callms_fn hook; } Cell;
#define hook_none NULL
#define CELL(g, v, k, n, o, h) extern void *const o##_tab[NCL];
#include "gen/cells.h"
#undef CELL
#define CELL(g, v, k, n, o, h) { #g, #v, n, o##_tab, hook_##h },
static const Cell CELLS[] = {
#include "gen/cells.h"
};
#define NCELLS ((int)(sizeof CELLS / sizeof CELLS[0]))

static uint8_t g_ram[0x10000] PSB_ALIGN64;
static R5900Ctx g_ctx PSB_ALIGN64;
static uint32_t s_micro[1024] PSB_ALIGN64;                /* VU0 micro memory, 4 KB */
const uint32_t *vu_micro_mem = s_micro;
void tb_empty(void);
static int s_hw, s_bad;

static void guest_reset(void)
{
	memset(g_ram, 0, sizeof g_ram);
	memcpy(g_ram + INIT_AT, guest_init, sizeof guest_init);
	memset(&g_ctx, 0, sizeof g_ctx);
	g_ctx.ram = g_ram;
	g_ctx.ram_mask = 0x01FFFFFFu;
}

static PSB_NOIPA uint32_t run(void *const *tab, const Kern *k, uint32_t step, uint32_t n)
{
	R5900Ctx *c = &g_ctx;
	do {
		c->r[4].d[0] = k->a0;
		c->r[5].d[0] = k->a1;
		c->r[6].d[0] = k->a2;
		((void (*)(R5900Ctx *))*tab)(c);
		tab += step;
	} while (--n);
	return c->r[2].w[0];
}

/* ------------------------------------------------------------------ results against the reference */
typedef struct { uint32_t same, total, max, special; int bad; } Cmp;
static int32_t ord(uint32_t x) { return x >> 31 ? -(int32_t)(x & 0x7FFFFFFFu) : (int32_t)x; }

/* outside the kernel's output nothing may change; tb_fatal and v0 are checked too */
static void compare(const Kern *k, uint32_t v0, Cmp *r)
{
	const uint32_t *m = (const uint32_t *)g_ram;
	r->total = k->bytes / 4;
	r->bad |= v0 != k->v0 || tb_fatal;
	for (uint32_t a = 0; a < sizeof g_ram; a += 4) {
		uint32_t v = m[a / 4];
		if (a >= k->a1 && a < k->a1 + k->bytes) {
			uint32_t w = k->want[(a - k->a1) / 4];
			if (v == w) { r->same++; continue; }
			if ((v & 0x7F800000u) == 0x7F800000u) { r->special++; continue; }
			int64_t d = (int64_t)ord(v) - ord(w);
			uint32_t u = (uint32_t)(d < 0 ? -d : d);
			if (u > r->max) r->max = u;
		} else {
			uint32_t w = a >= INIT_AT && a < INIT_AT + sizeof guest_init ? guest_init[(a - INIT_AT) / 4] : 0;
			r->bad |= v != w;
		}
	}
}
static int is_vfpu(const Cell *c)
{
	return !strcmp(c->variant, "vop") || !strcmp(c->variant, "vopc") || !strcmp(c->variant, "vidiom") || !strcmp(c->variant, "vfpu");
}
/* every clone, cold caches included: the worst clone is kept */
static void check(const Cell *c, Cmp *r)
{
	const Kern *k = &KERN[c->kern];
	memset(r, 0, sizeof *r);
	for (int cold = 0; cold < 2; cold++)
		for (uint32_t i = 0; i < NCL; i++) {
			Cmp one = { 0, 0, 0, 0, 0 };
			guest_reset();
			tb_fatal = 0;
			rt_vu0_callms_hook = c->hook;
			uint32_t v = run(c->tab + i, k, 0, 1);
			/* the last call is the one compared: it has to be the cold one */
			if (cold) { sceKernelDcacheWritebackInvalidateAll(); sceKernelIcacheInvalidateAll(); }
			v = run(c->tab + i, k, 0, 1);
			compare(k, v, &one);
			if (!cold && !i) r->same = one.same;
			if (one.same < r->same) r->same = one.same;
			if (one.max > r->max) r->max = one.max;
			r->special += one.special;
			r->total = one.total;
			r->bad |= one.bad;
		}
	/* a VFPU cell may differ in the last bits only */
	if (is_vfpu(c) ? r->max > 4096 || r->special : r->same != r->total) r->bad = 1;
}

/* ------------------------------------------------------------------ measuring */
typedef struct { uint32_t cyc, stall, imiss, dmiss; } Smp;
typedef struct { double cyc, lo, hi, stall, imiss, dmiss; } Res;

static void snap(uint32_t *w)
{
	psb_hw_snap(w);
	if (!s_hw) w[HW_CPUCK] = psb_emulator ? psb_us() * 333u : psb_count();
}
static void delta(const uint32_t *a, const uint32_t *b, Smp *s)
{
	s->cyc = b[HW_CPUCK] - a[HW_CPUCK];
	s->stall = b[HW_STALL] - a[HW_STALL];
	s->imiss = b[HW_I_MISS] - a[HW_I_MISS];
	s->dmiss = b[HW_D_MISS] - a[HW_D_MISS];
}
static uint32_t s_a[HW_WORDS] PSB_ALIGN64, s_b[HW_WORDS] PSB_ALIGN64;

static void segment(const Cell *c, int cold, uint32_t clone, Smp *s)
{
	const Kern *k = &KERN[c->kern];
	rt_vu0_callms_hook = c->hook;
	if (cold) {
		/* every call starts with empty caches: code shared by the clones (the micro programs) and the data too */
		Smp one;
		memset(s, 0, sizeof *s);
		for (uint32_t i = 0; i < NCL; i++) {
			sceKernelDcacheWritebackInvalidateAll();
			sceKernelIcacheInvalidateAll();
			snap(s_a);
			run(c->tab + i, k, 0, 1);
			snap(s_b);
			delta(s_a, s_b, &one);
			s->cyc += one.cyc;
			s->stall += one.stall;
			s->imiss += one.imiss;
			s->dmiss += one.dmiss;
		}
		return;
	}
	run(c->tab + clone, k, 0, WARM_CALLS);
	snap(s_a);
	run(c->tab + clone, k, 0, HOT_CALLS);
	snap(s_b);
	delta(s_a, s_b, s);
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
static uint32_t med_of(const Smp *s, int n, int f)
{
	static uint32_t v[NCL * ROUNDS];
	for (int i = 0; i < n; i++) v[i] = f == 0 ? s[i].cyc : f == 1 ? s[i].stall : f == 2 ? s[i].imiss : s[i].dmiss;
	return median(v, n);
}

static void measure(const Cell *b, const Cell *ctl, int cold, Res out[3])
{
	static Smp s[3][NCL][ROUNDS];
	int clones = cold ? 1 : NCL;
	double calls = cold ? NCL : HOT_CALLS;
	for (int k = 0; k < clones; k++)
		for (int r = 0; r < ROUNDS; r++)
			for (int x = 0; x < 3; x++) segment(x == 1 ? b : ctl, cold, (uint32_t)k, &s[x][k][r]);
	for (int x = 0; x < 3; x++) {
		uint32_t pc[NCL];
		for (int k = 0; k < clones; k++) pc[k] = med_of(s[x][k], ROUNDS, 0);
		out[x].cyc = median(pc, clones) / calls;
		out[x].lo = pc[0] / calls;
		out[x].hi = pc[clones - 1] / calls;
		out[x].stall = med_of(s[x][0], clones * ROUNDS, 1) / calls;
		out[x].imiss = med_of(s[x][0], clones * ROUNDS, 2) / calls;
		out[x].dmiss = med_of(s[x][0], clones * ROUNDS, 3) / calls;
	}
}

static void hw_text(char *o, size_t n, double st, double im, double dm)
{
	if (s_hw) snprintf(o, n, "%.2f,%.3f,%.3f", st, im, dm);
	else snprintf(o, n, "-,-,-");                         /* not measured: no counter window */
}

static const Cell *control(const Cell *c)
{
	for (int j = 0; j < NCELLS; j++)
		if (CELLS[j].kern == c->kern && !strcmp(CELLS[j].variant, "loc")) return &CELLS[j];
	return NULL;
}

static void part_cells(void)
{
	static Cmp cmp[NCELLS];
	static void *empty[NCL];
	Res r[3], e[2];
	for (int i = 0; i < NCELLS; i++) {
		check(&CELLS[i], &cmp[i]);
		const Cmp *x = &cmp[i];
		s_bad += x->bad;
		psb_log("V,%s,%s,%s,%u,%u,%u,%u,%s\n", CELLS[i].group, CELLS[i].variant, KERN[CELLS[i].kern].name, (unsigned)x->same,
		        (unsigned)x->total, (unsigned)x->max, (unsigned)x->special, x->bad ? "BAD" : "ok");
		scePowerTick(0);
	}
	psb_say("results: %d of %d cells as expected\n", NCELLS - s_bad, NCELLS);
	guest_reset();
	for (int i = 0; i < NCL; i++) empty[i] = (void *)tb_empty;
	for (int cold = 0; cold < 2; cold++) {
		Cell ec = { "empty", "empty", 0, empty, NULL };
		measure(&ec, &ec, cold, r);
		e[cold] = r[1];
		psb_log("E,%s,%.2f,%.2f,%.2f\n", cold ? "cold" : "hot", r[0].cyc, r[1].cyc, r[2].cyc);
	}
	psb_log("H,mode,group,variant,kernel,A,B,C,Bmin,Bmax,AC%%,stall,imiss,dmiss,note   (cycles per call, the empty call subtracted)\n");
	for (int cold = 0; cold < 2 && !psb_exit; cold++) {
		for (int i = 0; i < NCELLS && !psb_exit; i++) {
			const Cell *c = &CELLS[i], *ctl = control(c);
			if (cmp[i].bad || cmp[ctl - CELLS].bad) {
				psb_log("X,%s,%s,%s,%s\n", cold ? "cold" : "hot", c->group, c->variant, KERN[c->kern].name);
				continue;
			}
			measure(c, ctl, cold, r);
			double z = e[cold].cyc, a = r[0].cyc - z, b = r[1].cyc - z, d = r[2].cyc - z, ac = a > 0 ? 100.0 * (d - a) / a : 0.0;
			char hw[64];
			hw_text(hw, sizeof hw, r[1].stall - e[cold].stall, r[1].imiss - e[cold].imiss, r[1].dmiss - e[cold].dmiss);
			psb_log("R,%s,%s,%s,%s,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%s,%s\n", cold ? "cold" : "hot", c->group, c->variant, KERN[c->kern].name,
			        a, b, d, r[1].lo - z, r[1].hi - z, ac, hw, ac > 1.0 || ac < -1.0 ? "noisy" : "");
			if (i % 4 == 0) pspDebugScreenPrintf(".");
			scePowerTick(0);
		}
	}
}

static void part_ops(void)
{
	static uint8_t buf[256] PSB_ALIGN64;
	psb_log("H,op,form,cycles per turn (32 instructions + addiu bnez nop),operations per turn\n");
	for (int i = 0; i < NOPS && !psb_exit; i++) {
		uint32_t v[ROUNDS], w[ROUNDS];
		Smp s;
		memset(buf, 0, sizeof buf);
		for (int k = 0; k < ROUNDS; k++) {
			OPS[i].f(buf, 2);
			/* two lengths: the difference has neither the set-up nor the snapshots in it */
			snap(s_a); OPS[i].f(buf, 8); snap(s_b); delta(s_a, s_b, &s); v[k] = s.cyc;
			snap(s_a); OPS[i].f(buf, 72); snap(s_b); delta(s_a, s_b, &s); w[k] = s.cyc;
		}
		/* a turn = 32 instructions + addiu, bnez, nop: the turn of the nop row less its 32 nops is the loop's cost */
		psb_log("O,%s,%s,%.3f,%u\n", OPS[i].name, OPS[i].form, (median(w, ROUNDS) - (double)median(v, ROUNDS)) / 64.0, (unsigned)OPS[i].per);
	}
}

static void part_accuracy(void)
{
	psb_log("H,accuracy,op,operands,clamp,n,same bits,same value,1 ulp,max ulp,same as FPU nearest,inf or nan\n");
	for (int op = 0; op < ACC_NOP && !psb_exit; op++)
		for (int cl = 0; cl < ACC_NCLASS; cl++)
			for (int c = 0; c < 2; c++) {
				Acc a;
				accuracy(op, cl, c, &a);
				psb_log("A,%s,%s,%d,%u,%u,%u,%u,%u,%u,%u\n", ACC_OP[op], ACC_CLASS[cl], c, (unsigned)a.n, (unsigned)a.same, (unsigned)a.value,
				        (unsigned)a.one, (unsigned)a.max, (unsigned)a.nearest, (unsigned)a.special);
			}
}

static void part_vu1(void)
{
	static const struct { const char *name; void (*f)(const float *, const float *, int16_t *, uint32_t); } F[] = {
		{ "scalar", vu1_scalar }, { "vfpu", vu1_vfpu }, { "copy", vu1_copy } };
	static int16_t out[3][64 * 8] PSB_ALIGN64;
	const float *v = (const float *)(g_ram + 0x2000), *m = (const float *)(g_ram + 0x2400);
	int worst = 0;
	guest_reset();
	psb_log("H,vu1,variant,mode,cycles per vertex,min,max,stall,imiss,dmiss   (64 vertices)\n");
	for (int i = 0; i < 3; i++)
		for (int cold = 0; cold < 2; cold++) {
			Smp s[ROUNDS];
			char hw[64];
			for (int k = 0; k < ROUNDS; k++) {
				if (cold) { sceKernelDcacheWritebackInvalidateAll(); sceKernelIcacheInvalidateAll(); }
				else F[i].f(v, m, out[i], 64);
				snap(s_a);
				F[i].f(v, m, out[i], 64);
				snap(s_b);
				delta(s_a, s_b, &s[k]);
			}
			uint32_t c = med_of(s, ROUNDS, 0), lo = s[0].cyc, hi = lo;
			for (int k = 1; k < ROUNDS; k++) { if (s[k].cyc < lo) lo = s[k].cyc; if (s[k].cyc > hi) hi = s[k].cyc; }
			hw_text(hw, sizeof hw, med_of(s, ROUNDS, 1) / 64.0, med_of(s, ROUNDS, 2) / 64.0, med_of(s, ROUNDS, 3) / 64.0);
			psb_log("U,%s,%s,%.2f,%.2f,%.2f,%s\n", F[i].name, cold ? "cold" : "hot", c / 64.0, lo / 64.0, hi / 64.0, hw);
		}
	for (int i = 0; i < 256; i++) {
		int d = out[0][i] - out[1][i];
		if (i % 4 == 3) d = 0;
		if (d < 0) d = -d;
		if (d > worst) worst = d;
	}
	int copied = 1;
	for (int i = 0; i < 64; i++) copied &= !memcmp((const uint32_t *)out[2] + 3 * i, v + 4 * i, 12);
	psb_say("vu1: largest screen difference VFPU - FPU %d (1/16 pixel or 1 z step), copy %s\n", worst, copied ? "ok" : "WRONG");
	s_bad += worst > 2 || !copied;
}

int main(int argc, char **argv)
{
	psb_start(argc, argv, "vubench");
	psb_fpu_init(1);
	psb_vfpu_init();
	psb_say("VUBENCH b%d - VU0 / VU1 code: FPU, VFPU, interpreter\n", BUILD_NUM);
	psb_log("%d cells, %d rounds, hot %d clones x %d calls, cold %d clones, caches emptied before every call\n", NCELLS, ROUNDS, NCL, HOT_CALLS, NCL);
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
	memcpy(s_micro, micro_code, sizeof micro_code);
	for (int i = 0; i < NKERN; i++)
		psb_log("N,%s,%s,%u,%u\n", KERN[i].name, KERN[i].unit, (unsigned)KERN[i].items, (unsigned)KERN[i].dyn);
	uint32_t t0 = psb_us();
	s_hw = psb_hw_open();
	psb_say("counter window: %s\n", s_hw ? "open" : psb_emulator ? "emulator, skipped" : "NOT OPEN, cycles from CP0 Count only");
	part_cells();
	psb_say("\n");
	part_ops();
	part_accuracy();
	part_vu1();
	int still = psb_hw_ok();
	psb_hw_close();
	psb_hw_report();
	if (s_hw && !still) psb_say("THE COUNTER WINDOW CLOSED DURING THE RUN: discard it\n");
	int ok = psb_clock_report("end");
	psb_say("total %u s\n", (unsigned)((psb_us() - t0) / 1000000));
	psb_log("END,%s\n", !s_bad && !psb_exit && (ok || psb_emulator) && still == s_hw ? "complete" : "INCOMPLETE");
	psb_finish();
	return 0;
}
