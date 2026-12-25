/*
 * GMEMBENCH - where the memory of a recompiled PS2 game should lie on a PSP, and how to walk through it.
 *   window     the same guest code over RAM, volatile memory, VRAM and the PSP scratchpad, cached and uncached
 *   spr        code that works in the PS2 scratchpad: five ways to map it, and no scratchpad at all
 *   layout     structures scattered over cache lines, grouped, split into arrays; arrays that share cache sets
 *   copy, set  16 bytes to 256 KB: libc, words, VFPU, DMAC
 *   prefetch   CACHE Fill ahead of a load (last, in its own log)
 * A / B / C: A and C = the control of the group, B = the case. Every result is checked before and after the measurement.
 */
#include <pspkernel.h>
#include <psppower.h>
#include <pspdebug.h>
#include <pspdmac.h>
#include <pspsuspend.h>
#include "psb_ku.h"
#include <stdio.h>
#include <string.h>
#include "psb.h"
#include "gmem.h"

#define BUILD_NUM 1
PSP_MODULE_INFO("GMEMBENCH", PSP_MODULE_USER, 1, 0);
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

void gm_dmac(uint8_t *d, const uint8_t *s, uint32_t n)
{
	/* the DMAC does not see the D-cache */
	sceKernelDcacheWritebackRange(s, n);
	sceKernelDcacheWritebackInvalidateRange(d, n);
	sceDmacMemcpy(d, s, n);
}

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
	uint32_t want, got = 0;
	sceKernelDcacheWritebackInvalidateAll();
	want = gm_setup(c);
	sceKernelDcacheWritebackInvalidateAll();
	memset(s, 0, sizeof *s);
	gm_run(c, 1);
	if (c->cold) {
		for (int i = 0; i < c->reps; i++) {
			sceKernelDcacheWritebackInvalidateAll();
			snap(s_a);
			got = gm_run(c, 1);
			sceKernelDcacheWritebackAll();        /* what the pass left dirty is part of its price */
			snap(s_b);
			take(s);
		}
	} else {
		snap(s_a);
		got = gm_run(c, c->reps);
		snap(s_b);
		take(s);
	}
	sceKernelDcacheWritebackInvalidateAll();
	uint32_t bad = gm_verify(c);
	if (got != want || bad) {
		psb_log("X,%s,%s,%s,%u,sum %08x want %08x wrong words %u\n", c->group, c->name, c->var, (unsigned)c->size, (unsigned)got, (unsigned)want, (unsigned)bad);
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
	psb_log("H,group,name,variant,size,p,q,mode,A,B,C,Bmin,Bmax,AC%%,stall,imiss,dmiss,dwb,note   (per item: cycles, then counters; empty pass subtracted)\n");
	for (int i = from; i < to && !psb_exit; i++) {
		const Case *c = &gm_case[i], *ctl = &gm_case[c->ctl];
		if (!gm_usable(c)) {
			psb_log("S,%s,%s,%s,%u,volatile memory not available\n", c->group, c->name, c->var, (unsigned)c->size);
			continue;
		}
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
		psb_log("R,%s,%s,%s,%u,%u,%u,%s,%.3f,%.3f,%.3f,%.3f,%.3f,%.2f,", c->group, c->name, c->var, (unsigned)c->size, (unsigned)c->p, (unsigned)c->q,
		        c->cold ? "cold" : "hot", v[0], v[1], v[2], lo, hi, ac);
		if (s_hw) psb_log("%.3f,%.4f,%.4f,%.4f,%s\n", h[1], h[2], h[3], h[4], ac > 1.0 || ac < -1.0 ? "noisy" : "");
		else psb_log("-,-,-,-,%s\n", ac > 1.0 || ac < -1.0 ? "noisy" : "");
		if (i % 8 == 0) pspDebugScreenPrintf(".");
		scePowerTick(0);
	}
}

int main(int argc, char **argv)
{
	void *vol = NULL;
	int volsize = 0;
	psb_start(argc, argv, "gmembench");
	psb_fpu_init(1);
	psb_vfpu_init();
	psb_say("GMEMBENCH b%d - guest memory\n", BUILD_NUM);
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
	int r = sceKernelVolatileMemTryLock(0, &vol, &volsize);
	gm_have_vol = r == 0 && (uint32_t)(uintptr_t)vol == 0x08400000u && volsize >= 0x100000;
	psb_say("volatile memory: %s (%08x, %p, %d KB)\n", gm_have_vol ? "ours" : "not available", (unsigned)r, vol, volsize / 1024);
	gm_build();
	psb_say("%d cases, %d rounds. Do not press HOME, do not sleep.\nAbout a minute.\n\n", gm_count, ROUNDS);
	psb_log("guest RAM at %p\n", (void *)g_ram);
	uint32_t t0 = psb_us();
	s_hw = psb_hw_open();
	psb_say("counter window: %s\n", s_hw ? "open" : psb_emulator ? "emulator, skipped" : "NOT OPEN, cycles from CP0 Count only");
	part(0, gm_late);
	int still = psb_hw_ok(), bad = s_bad;
	psb_say("\nwrong results: %d\n", bad);
	/* closed before the Memory Stick is used; the last part has cycles only (CP0 Count) */
	psb_hw_close();
	psb_hw_report();
	if (s_hw && !still) psb_say("THE COUNTER WINDOW CLOSED DURING THE RUN: discard it\n");
	psb_log("main part %u ms\nEND,%s\n", (unsigned)((psb_us() - t0) / 1000), !bad && !psb_exit && still == s_hw ? "complete" : "INCOMPLETE");
	s_hw = 0;
	int saved = psb_log_next("gmembench_fill") == 0;
	if (!saved) psb_say("THE LOG WAS NOT WRITTEN (memory stick?): the last part is skipped\n");
	else {
		psb_say("The main log is saved. Last part: the CACHE Fill instruction.\nIf the PSP hangs here, switch it off and tell me.\n");
		psb_log("GMEMBENCH b%d, prefetch%s\n", BUILD_NUM, psb_emulator ? ", EMULATOR" : "");
		part(gm_late, gm_count);
	}
	if (gm_have_vol) sceKernelVolatileMemUnlock(0);
	int ok = psb_clock_report("end");
	psb_say("total %u s, wrong results: %d\n", (unsigned)((psb_us() - t0) / 1000000), s_bad);
	psb_log("END,%s\n", saved && !s_bad && !psb_exit && (ok || psb_emulator) ? "complete" : "INCOMPLETE");
	psb_finish();
	return 0;
}
