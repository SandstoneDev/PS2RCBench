/*
 * GSGEBENCH - what it costs to turn PS2 graphics data into the PSP's.
 *   tex, clut  textures and palettes: linear or in the GS's own order -> the GE's blocks
 *   mesh       vertices as the VIF unpacks them -> GE vertices, four forms
 *   frame      128 meshes a frame: converted every time, cached, called as ready lists
 *   GE part    (own log, last) the GE's time for the same meshes and for full-screen passes
 * A / B / C: A and C = the control of the group, B = the case. Every result is checked in every segment.
 */
#include <pspkernel.h>
#include <psppower.h>
#include <pspdebug.h>
#include "psb_ku.h"
#include <stdio.h>
#include <string.h>
#include "psb.h"
#include "gsge.h"
#include "ge.h"

#define BUILD_NUM 1
PSP_MODULE_INFO("GSGEBENCH", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_SIZE_KB(-4096);
PSP_HEAP_THRESHOLD_SIZE_KB(4096);
#ifndef ROUNDS
#define ROUNDS 5
#endif

static int s_hw, s_bad;
static uint32_t s_a[HW_WORDS] PSB_ALIGN64, s_b[HW_WORDS] PSB_ALIGN64;
typedef struct { uint32_t v[5]; } Smp;                    /* cycles, stall, I-miss, D-miss, D-writeback */

/* a call of its own: tools/check_gsge.py replaces it */
PSB_NOIPA void gs_writeback(const void *p, uint32_t n) { sceKernelDcacheWritebackRange(p, n); }

static void snap(uint32_t *w)
{
	psb_hw_snap(w);
	if (!s_hw) w[HW_CPUCK] = psb_emulator ? psb_us() * 333u : psb_count();
}
static void take(Smp *s)
{
	static const uint8_t F[5] = { HW_CPUCK, HW_STALL, HW_I_MISS, HW_D_MISS, HW_D_WB };
	for (int i = 0; i < 5; i++) s->v[i] += s_b[F[i]] - s_a[F[i]];
}

/* The data of one case is the memory of the others: every segment prepares its own */
static void segment(const Case *c, Smp *s)
{
	gs_setup(c);
	sceKernelDcacheWritebackInvalidateAll();
	memset(s, 0, sizeof *s);
	gs_run(c, 1);
	if (c->cold) {
		for (int i = 0; i < c->reps; i++) {
			sceKernelDcacheWritebackInvalidateAll();
			snap(s_a);
			gs_run(c, 1);
			sceKernelDcacheWritebackAll();        /* the GE reads memory: the write-back is part of the price */
			snap(s_b);
			take(s);
		}
	} else {
		snap(s_a);
		gs_run(c, c->reps);
		snap(s_b);
		take(s);
	}
	sceKernelDcacheWritebackInvalidateAll();
	uint32_t bad = gs_verify(c);
	if (bad) {
		psb_log("X,%s,%s,%s,%u,wrong %u\n", c->group, c->name, c->var, (unsigned)c->w, (unsigned)bad);
		s_bad++;
	}
}

static uint32_t median(const Smp *s, int f, uint32_t *lo, uint32_t *hi)
{
	uint32_t v[ROUNDS];
	for (int i = 0; i < ROUNDS; i++) {
		uint32_t x = s[i].v[f];
		int j = i;
		for (; j > 0 && v[j - 1] > x; j--) v[j] = v[j - 1];
		v[j] = x;
	}
	if (lo) { *lo = v[0]; *hi = v[ROUNDS - 1]; }
	return v[ROUNDS / 2];
}

static void part(int from, int to)
{
	static Smp s[3][ROUNDS];
	static double empty[2][5];
	psb_log("H,group,name,variant,w,h,strip,mode,A,B,C,Bmin,Bmax,AC%%,stall,imiss,dmiss,dwb,note   (per item: cycles, then counters; empty pass subtracted)\n");
	for (int i = from; i < to && !psb_exit; i++) {
		const Case *c = &gs_case[i], *ctl = &gs_case[c->ctl];
		int before = s_bad;
		for (int r = 0; r < ROUNDS; r++)
			for (int x = 0; x < 3; x++) segment(x == 1 ? c : ctl, &s[x][r]);
		if (s_bad != before) continue;
		double v[3], h[5], lo, hi;
		uint32_t l, u;
		/* the empty pass: hot, subtracted once a segment; cold, once a pass */
		double times = c->cold ? c->reps : 1, n = (double)c->reps * c->items;
		if (c->kern == K_EMPTY) {
			for (int f = 0; f < 5; f++) empty[c->cold][f] = median(s[1], f, NULL, NULL) / times;
			psb_log("E,%s,%.0f,%.0f,%.0f\n", c->var, median(s[0], 0, NULL, NULL) / times, empty[c->cold][0], median(s[2], 0, NULL, NULL) / times);
			continue;
		}
		const double *e = empty[c->cold];
		for (int x = 0; x < 3; x++) {
			double nn = x == 1 ? n : (double)ctl->reps * ctl->items;
			v[x] = (median(s[x], 0, NULL, NULL) - times * e[0]) / nn;
		}
		median(s[1], 0, &l, &u);
		lo = (l - times * e[0]) / n;
		hi = (u - times * e[0]) / n;
		for (int f = 1; f < 5; f++) h[f] = (median(s[1], f, NULL, NULL) - times * e[f]) / n;
		double ac = v[0] > 0 ? 100.0 * (v[2] - v[0]) / v[0] : 0;
		psb_log("R,%s,%s,%s,%u,%u,%u,%s,%.3f,%.3f,%.3f,%.3f,%.3f,%.2f,", c->group, c->name, c->var, (unsigned)c->w, (unsigned)c->h, (unsigned)c->strip,
		        c->cold ? "cold" : "hot", v[0], v[1], v[2], lo, hi, ac);
		if (s_hw) psb_log("%.3f,%.4f,%.4f,%.4f,%s\n", h[1], h[2], h[3], h[4], ac > 1.0 || ac < -1.0 ? "noisy" : "");
		else psb_log("-,-,-,-,%s\n", ac > 1.0 || ac < -1.0 ? "noisy" : "");
		if (i % 8 == 0) pspDebugScreenPrintf(".");
		scePowerTick(0);
	}
}

static double med(double *v)
{
	for (int i = 1; i < ROUNDS; i++) for (int j = i; j > 0 && v[j - 1] > v[j]; j--) { double t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; }
	return v[ROUNDS / 2];
}
static void ge_part(void)
{
	static double e0[ROUNDS];
	for (int r = 0; r < ROUNDS; r++) e0[r] = ge_empty();
	double none = med(e0);
	psb_log("E,empty list,%.3f us a pass, subtracted below\n", none);
	psb_log("H,name,variant,p,bits,A,B,C,Bmin,Bmax,AC%%,pixels,control pixels,note   (GE microseconds a pass; p = vertices a strip or pixels a column)\n");
	for (int i = 0; i < ge_count && !psb_exit; i++) {
		static double v[3][ROUNDS];
		const GeCase *c = &ge_case[i], *ctl = &ge_case[c->ctl];
		uint32_t px[2] = { 0, 0 }, bad = 0, b;
		for (int r = 0; r < ROUNDS; r++)
			for (int x = 0; x < 3; x++) { v[x][r] = ge_run(x == 1 ? c : ctl, &px[x == 1], &b); bad += b; }
		if (bad) { psb_log("X,%s,%s,%u,%d,wrong pixels %u\n", c->name, c->var, (unsigned)c->p, c->bpp, (unsigned)bad); s_bad++; }
		/* the forms of a mesh draw the same triangles */
		uint32_t gap = px[0] > px[1] ? px[0] - px[1] : px[1] - px[0];
		int same = strcmp(c->name, "full screen") != 0;
		if (same && gap > px[0] / 100) { psb_log("X,%s,%s,%u,%d,pixels %u control %u\n", c->name, c->var, (unsigned)c->p, c->bpp, (unsigned)px[1], (unsigned)px[0]); s_bad++; }
		double a = med(v[0]) - none, m = med(v[1]) - none, e = med(v[2]) - none, ac = 100.0 * (e - a) / a;
		psb_log("G,%s,%s,%u,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%u,%u,%s\n", c->name, c->var, (unsigned)c->p, c->bpp, a, m, e, v[1][0] - none, v[1][ROUNDS - 1] - none, ac,
		        (unsigned)px[1], (unsigned)px[0], ac > 1.0 || ac < -1.0 ? "noisy" : "");
		if (i % 4 == 0) pspDebugScreenPrintf(".");
		scePowerTick(0);
	}
}

int main(int argc, char **argv)
{
	psb_start(argc, argv, "gsgebench");
	psb_fpu_init(1);
	psb_vfpu_init();
	psb_say("GSGEBENCH b%d - PS2 graphics to the GE\n", BUILD_NUM);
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
	gs_build_table();
	ge_build();
	psb_say("%d + %d cases, %d rounds. Do not press HOME, do not sleep.\nAbout a minute.\n\n", gs_count, ge_count, ROUNDS);
	uint32_t t0 = psb_us();
	s_hw = psb_hw_open();
	psb_say("counter window: %s\n", s_hw ? "open" : psb_emulator ? "emulator, skipped" : "NOT OPEN, cycles from CP0 Count only");
	part(0, gs_count);
	int still = psb_hw_ok(), bad = s_bad;
	psb_say("\nwrong results: %d\n", bad);
	/* closed before the Memory Stick is used; the last part has cycles only (CP0 Count) */
	psb_hw_close();
	psb_hw_report();
	if (s_hw && !still) psb_say("THE COUNTER WINDOW CLOSED DURING THE RUN: discard it\n");
	psb_log("main part %u ms\nEND,%s\n", (unsigned)((psb_us() - t0) / 1000), !bad && !psb_exit && still == s_hw ? "complete" : "INCOMPLETE");
	s_hw = 0;
	int saved = psb_log_next("gsgebench_ge") == 0;
	if (!saved) psb_say("THE LOG WAS NOT WRITTEN (memory stick?): the last part is skipped\n");
	else {
		psb_say("The main log is saved. Last part: the GE.\n");
		psb_log("GSGEBENCH b%d, GE%s\n", BUILD_NUM, psb_emulator ? ", EMULATOR" : "");
		ge_init();
		ge_part();
		ge_term();
	}
	int ok = psb_clock_report("end");
	psb_say("total %u s, wrong results: %d\n", (unsigned)((psb_us() - t0) / 1000000), s_bad);
	psb_log("END,%s\n", saved && !s_bad && !psb_exit && (ok || psb_emulator) ? "complete" : "INCOMPLETE");
	psb_finish();
	return 0;
}
