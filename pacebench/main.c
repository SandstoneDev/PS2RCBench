/*
 * PACEBENCH: time and pace of a recompiled PS2 game. A game counts virtual time (EE cycles), the PSP has a real clock and a
 * 59.94 Hz display. All work is a timed loop of a fixed number of turns, all "guest" code is synthetic. MIT licence.
 * Parts: clock (cost of keeping time), wait (how to wait for a moment), loop (guest wait loops), frame (how to show
 * frames), logic (60 steps a second and fewer pictures), boot (virtual time while loading).
 */
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include "psb_ku.h"
#include <stdlib.h>
#include <string.h>
#include "psb.h"

#define BUILD_NUM 1
#ifndef ROUNDS
#define ROUNDS 5
#endif
#define SMOKE (ROUNDS == 1)
#define STR2(x) #x
#define STR(x) STR2(x)
PSP_MODULE_INFO("PACEBENCH", 0, 1, BUILD_NUM);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
PSP_MAIN_THREAD_PRIORITY(0x20);
PSP_HEAP_SIZE_KB(256);

#define EE_HZ 294912000ull
#define VB_US 16683.35                                     /* 1 / 59.94 s, the display and an NTSC game */

static int s_bad;
static uint32_t now(void) { return psb_emulator ? psb_us() * 333u : psb_count(); }
static int cmp_u(const void *a, const void *b)
{
	uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
	return x < y ? -1 : x > y;
}
/* a fixed number of turns, 5.04 cycles each: other threads and interrupts make it longer, never shorter */
static PSB_NOIPA void work(uint32_t us)
{
	uint32_t n = us * 66u + 1;
	__asm__ volatile(".set push\n\t.set noreorder\n\t.p2align 6\n1:\taddiu %0, %0, -1\n\tbnez %0, 1b\n\tnop\n\t.set pop" : "+r"(n));
}

/* ---- virtual time as PS2RC keeps it: 64-bit cycles, a table of 64 alarms, the next event cached */
typedef struct { int used, pending; uint64_t when; } Alarm;
static struct { uint64_t vt, due, vb, frame; uint32_t frames, left, base; Alarm al[64]; } G;
static volatile uint32_t g_flag, g_where, g_edges;         /* guest memory and the back-edge state */

static uint64_t next_event(void)
{
	uint64_t t = G.vb;
	for (int i = 0; i < 64; i++) if (G.al[i].used && !G.al[i].pending && G.al[i].when < t) t = G.al[i].when;
	return t;
}
static PSB_NOIPA void events(void)
{
	while (G.vt >= G.vb) { G.frames++; G.vb += G.frame; }
	for (int i = 0; i < 64; i++)
		if (G.al[i].used && !G.al[i].pending && G.vt >= G.al[i].when) { G.al[i].pending = 1; g_flag = 1; }
	G.due = next_event();
}
static PSB_NOIPA void charge_scan(uint32_t c) { G.vt += c; events(); }
static PSB_NOIPA void charge_cached(uint32_t c) { G.vt += c; if (G.vt >= G.due) events(); }
static inline void charge_cached_in(uint32_t c) { G.vt += c; if (G.vt >= G.due) events(); }
/* the same with one 32-bit word that counts down to the next event; the 64-bit time only moves at events */
static PSB_NOIPA void down_event(void)
{
	G.vt += G.base - G.left;
	events();
	uint64_t d = G.due - G.vt;
	G.left = G.base = d > 0x7FFFFFFFu ? 0x7FFFFFFFu : (uint32_t)d;
}
static PSB_NOIPA void charge_down(uint32_t c)
{
	uint32_t l = G.left - c;
	G.left = l;
	if ((int32_t)l <= 0) down_event();
}
static inline void charge_down_in(uint32_t c)
{
	uint32_t l = G.left - c;
	G.left = l;
	if ((int32_t)l <= 0) down_event();
}
static void vt_reset(void)
{
	memset(&G, 0, sizeof G);
	G.frame = G.vb = EE_HZ * 1001 / 60000;
	G.due = G.vb;
	G.left = G.base = (uint32_t)G.vb;
	g_flag = g_edges = 0;
}
static PSB_NOIPA uint32_t us_div(uint64_t v) { return (uint32_t)(v / EE_HZ * 1000000ull + v % EE_HZ * 1000000ull / EE_HZ); }
static PSB_NOIPA uint32_t us_mul(uint32_t d) { return (uint32_t)(((uint64_t)d * 3728270222u) >> 40); }   /* distances up to 14 s */

/* ---- part 1: cycles of one operation */
#define TURNS 1000
#define COST(name, expr) do { \
	uint32_t b = ~0u; \
	for (int r = 0; r < 4 * ROUNDS + 1; r++) { \
		vt_reset(); \
		uint32_t t = now(); \
		for (uint32_t i = 0; i < TURNS; i++) { expr; __asm__ volatile("" : : "r"(i) : "memory"); } \
		t = now() - t; if (t < b) b = t; } \
	psb_log("C,%s,%.1f\n", name, (double)b / TURNS - empty); } while (0)
static volatile uint32_t s_sink;
static void part_clock(void)
{
	double empty = 0;
	uint32_t b = ~0u;
	psb_log("\nH,operation,cycles\n");
	for (int r = 0; r < 4 * ROUNDS + 1; r++) {
		uint32_t t = now();
		for (uint32_t i = 0; i < TURNS; i++) __asm__ volatile("" : : "r"(i) : "memory");
		t = now() - t;
		if (t < b) b = t;
	}
	empty = (double)b / TURNS;
	COST("charge: look at 64 alarms every time", charge_scan(8));
	COST("charge: the same with 8 alarms in use", if (!i) for (int k = 0; k < 8; k++) { G.al[k * 8].used = 1; G.al[k * 8].when = 1ull << 40; } charge_scan(8));
	COST("charge: 64-bit time and cached next event, a call", charge_cached(8));
	COST("charge: 32-bit countdown to the next event, a call", charge_down(8));
	COST("charge: 64-bit time and cached next event, inline", charge_cached_in(8));
	COST("charge: 32-bit countdown to the next event, inline", charge_down_in(8));
	COST("back-edge: counter in memory", if (++g_edges >= 1u << 30) charge_cached(8));
	COST("back-edge: counter and address in memory", g_where = 0x123456; if (++g_edges >= 1u << 30) charge_cached(8));
	COST("cycles to us: 64-bit divisions", s_sink = us_div(EE_HZ * 100 + i));
	COST("cycles to us: one multiplication", s_sink = us_mul(1000000 + i));
	COST("sceKernelGetSystemTimeWide", s_sink = (uint32_t)sceKernelGetSystemTimeWide());
	COST("sceKernelGetSystemTimeLow", s_sink = sceKernelGetSystemTimeLow());
	COST("sceDisplayGetVcount", s_sink = sceDisplayGetVcount());
	for (uint32_t d = 1; d < 4000000000u; d = d * 3 + 7) {
		int32_t e = (int32_t)(us_mul(d) - us_div(d));
		if (e > 1 || e < -1) { psb_log("X,us_mul: %u off by %d\n", (unsigned)d, (int)e); s_bad++; }
		if (d > 1300000000u) break;
	}
	/* all three ways of counting must see the same events */
	uint32_t f[3];
	for (int k = 0; k < 3; k++) {
		vt_reset();
		for (int i = 0; i < 20000; i++) if (k == 0) charge_scan(1000); else if (k == 1) charge_cached(1000); else charge_down(1000);
		f[k] = G.frames;
	}
	if (f[0] != f[1] || f[0] != f[2] || !f[0]) { psb_log("X,charge: %u %u %u frames\n", (unsigned)f[0], (unsigned)f[1], (unsigned)f[2]); s_bad++; }
	pspDebugScreenPrintf(".");
}

/* ---- part 2: waiting for a moment. A thread of low priority counts what is left of the CPU */
static volatile uint32_t s_bg, s_bg_run;
static SceUID s_ev;
static uint32_t s_margin = 300;                            /* how much too early DelayThread is asked for; part 2 sets it */
static int bg_thread(SceSize n, void *p)
{
	(void)n; (void)p;
	while (s_bg_run && !psb_exit) { work(10); s_bg++; }
	return 0;
}
static SceUInt on_alarm(void *p) { (void)p; sceKernelSignalSema(s_ev, 1); return 0; }
static const char *const WAIT[4] = { "DelayThread", "DelayThread cut short, then spin", "alarm and semaphore", "spin" };
static void part_wait(void)
{
	static const uint32_t D[6] = { 100, 500, 1000, 2000, 5000, 16000 };
	static uint32_t late[40];
	int n = SMOKE ? 4 : 40;
	s_bg_run = 1;
	SceUID th = sceKernelCreateThread("bg", bg_thread, 0x60, 0x1000, PSP_THREAD_ATTR_USER, NULL);
	if (th < 0) { psb_log("X,no thread\n"); s_bad++; return; }
	sceKernelStartThread(th, 0, NULL);
	uint32_t b0 = s_bg, t0 = psb_us();
	sceKernelDelayThread(SMOKE ? 20000 : 200000);
	double full = (double)(s_bg - b0) / (psb_us() - t0);
	if (full < 0.05) { psb_log("X,the background thread does not run\n"); s_bad++; full = 0.1; }
	psb_log("\nbackground thread alone: %.3f of the expected speed\nH,wait us,how,late us: median,90 %%,most,CPU left %%\n", full * 10);
	for (int d = 0; d < 6 && !psb_exit; d++)
		for (int how = 0; how < 4; how++) {
			uint32_t total = 0, units = 0;
			if (how == 1 && D[d] <= s_margin) continue;  /* nothing left to sleep */
			for (int i = 0; i < n; i++) {
				b0 = s_bg;
				t0 = psb_us();
				uint32_t due = t0 + D[d];
				if (how == 0) sceKernelDelayThread(D[d]);
				else if (how == 1) sceKernelDelayThread(D[d] - s_margin);
				else if (how == 2) {
					if (sceKernelSetAlarm(D[d], on_alarm, NULL) < 0) { psb_log("X,no alarm\n"); s_bad++; how = 9; break; }
					sceKernelWaitSema(s_ev, 1, NULL);
				}
				if (how == 1 || how == 3) while ((int32_t)(psb_us() - due) < 0) ;
				t0 = psb_us() - t0;
				total += t0;
				units += s_bg - b0;
				int32_t l = (int32_t)(t0 - D[d]);
				late[i] = l < 0 ? 0 : (uint32_t)l;
				work(40 + (uint32_t)i * 7);                /* no fixed phase to the system's own timers */
			}
			if (how > 3) break;
			double left = 100.0 * units / full / total;
			qsort(late, (size_t)n, sizeof late[0], cmp_u);
			psb_log("W,%u,%s,%u,%u,%u,%.1f\n", (unsigned)D[d], WAIT[how], (unsigned)late[n / 2], (unsigned)late[n * 9 / 10],
			        (unsigned)late[n - 1], left);
			if (!how && late[n * 9 / 10] + 50 > s_margin) s_margin = late[n * 9 / 10] + 50 < 1000 ? late[n * 9 / 10] + 50 : 1000;
		}
	s_bg_run = 0;
	sceKernelWaitThreadEnd(th, NULL);
	sceKernelDeleteThread(th);
	int v = SMOKE ? 10 : 120;
	sceDisplayWaitVblankStart();
	t0 = psb_us();
	for (int i = 0; i < v; i++) sceDisplayWaitVblankStart();
	double f = (double)(psb_us() - t0) / v;
	psb_log("display: %.2f us a frame, %.4f Hz\nDelayThread is asked for %u us less in what follows\n", f, 1e6 / f, (unsigned)s_margin);
	if (f < 16600 || f > 16770) { psb_log("X,display rate\n"); s_bad++; }
	pspDebugScreenPrintf(".");
}

/* ---- part 3: the guest turns in a loop and reads a word that an interrupt handler will change */
static PSB_NOIPA uint32_t guest_wait(uint32_t period, int skip)
{
	uint32_t turns = 0, last = 0;
	while (!g_flag) {
		turns++;
		g_where = 0x34DEE8;
		if (++g_edges >= period) {
			g_edges = 0;
			charge_cached(8 * period);
			if (skip && last == g_where && !g_flag && G.due > G.vt) { G.vt = G.due; events(); }
			last = g_where;
		}
	}
	return turns;
}
static void part_loop(void)
{
	static const uint32_t MS10[3] = { 5, 20, 80 };
	static const struct { const char *name; uint32_t period; int skip; } M[4] = {
		{ "every turn counted, 64 turns a check", 64, 0 }, { "every turn counted, 1024 turns a check", 1024, 0 },
		{ "jump to the next event, 64 turns a check", 64, 1 }, { "jump to the next event, 1024 turns a check", 1024, 1 } };
	psb_log("\nH,guest waits us,how,real us,turns\n");
	for (int w = 0; w < 3; w++)
		for (int m = 0; m < 4; m++) {
			uint32_t t[ROUNDS], turns = 0;
			for (int r = 0; r < ROUNDS; r++) {
				vt_reset();
				G.al[5].used = 1;
				G.al[5].when = EE_HZ / 10000 * MS10[w];
				G.due = next_event();
				uint32_t a = now();
				turns = guest_wait(M[m].period, M[m].skip);
				t[r] = now() - a;
				if (G.vt < G.al[5].when) { psb_log("X,loop: early\n"); s_bad++; }
			}
			qsort(t, ROUNDS, sizeof t[0], cmp_u);
			psb_log("L,%u,%s,%.1f,%u\n", (unsigned)MS10[w] * 100, M[m].name, t[ROUNDS / 2] / 333.0, (unsigned)turns);
		}
	pspDebugScreenPrintf(".");
}

/* ---- showing frames. The vblank handler shows a finished frame when the last one stood for min_vb vblanks */
#define MAXF 256
static volatile uint32_t p_post, p_show, p_vb, p_last, p_min, p_time;
static volatile uint32_t p_when[MAXF], p_vbl[MAXF];        /* time and vblank number a frame came on the screen */
static uint32_t p_begin[MAXF];
static void on_vblank(int sub, void *arg)
{
	(void)sub; (void)arg;
	uint32_t v = ++p_vb, s = p_show;
	p_time = psb_us();
	if (s != p_post && v - p_last >= p_min) {
		p_when[s % MAXF] = p_time;
		p_vbl[s % MAXF] = v;
		p_last = v;
		p_show = s + 1;
		sceKernelSignalSema(s_ev, 1);
	}
}
/* gives the finished frame to the display, returns when at most `ahead` frames wait there. 0: two buffers, 1: three */
static void present(uint32_t ahead)
{
	p_post++;
	while (p_post - p_show > ahead) sceKernelWaitSema(s_ev, 1, NULL);
}
static void show_reset(uint32_t min_vb)
{
	while (p_post != p_show) sceKernelDelayThread(1000);
	while (sceKernelPollSema(s_ev, 1) >= 0) ;
	sceDisplayWaitVblankStart();
	int k = sceKernelCpuSuspendIntr();
	p_min = min_vb;
	p_post = p_show = 0;
	p_last = p_vb;
	sceKernelCpuResumeIntr(k);
}
static uint32_t s_spun;                                    /* us spent spinning */
/* sleeps until a moment of the real clock: too short by the margin of part 2, then spins */
static void until(uint32_t due)
{
	int32_t d = (int32_t)(due - psb_us());
	if (d > (int32_t)s_margin + 50) sceKernelDelayThread((uint32_t)d - s_margin);
	uint32_t t = psb_us();
	while ((int32_t)(psb_us() - due) < 0) ;
	s_spun += psb_us() - t;
}

/* ---- part 4: 48 frames of one series of loads, every way sees the same one */
enum { P_FREE, P_VSYNC, P_TWO, P_CLOCK30, P_QUEUE, P_EDGE, P_CLOCK25, NPOL };
static const char *const POL[NPOL] = { "no waiting (tears)", "next vblank, 2 buffers", "2 vblanks at least, 2 buffers",
	"33.37 ms by the clock, 3 buffers", "2 vblanks at least, 3 buffers", "33.37 ms by the clock, due at the vblank",
	"40 ms by the clock, 3 buffers (PAL)" };
static const char *const LOAD[5] = { "12 +- 2 ms", "28 +- 2 ms", "30 +- 8 ms", "38 +- 4 ms", "26 ms and 60 ms every 16th" };
static uint32_t load_us(int l, uint32_t i)
{
	uint32_t h = (i + 1) * 2654435761u;
	h = (h ^ h >> 15) % 1001;                              /* 0..1000 */
	static const uint32_t MID[4] = { 12000, 28000, 30000, 38000 }, VAR[4] = { 2, 2, 8, 4 };
	if (l == 4) return i % 16 == 15 ? 60000 : 26000;
	return MID[l] - VAR[l] * 1000 + 2 * VAR[l] * h;
}
static void frames(int l, int p, const char *mark)
{
	int n = SMOKE ? 8 : 48;
	uint32_t period = p == P_CLOCK25 ? 40000 : 33367, hist[6] = { 0 }, cpu = 0, sum = 0;
	s_spun = 0;
	double lat = 0, dev = 0;
	show_reset(p == P_TWO || p == P_QUEUE ? 2 : 1);
	uint32_t due = p_time + (p == P_EDGE ? 0 : 8000);      /* 8 ms: far from a vblank */
	for (int i = 0; i < n && !psb_exit; i++) {
		uint32_t a = p_begin[i] = psb_us();
		work(load_us(l, (uint32_t)i));
		cpu += psb_us() - a;
		if (p == P_FREE) { p_when[i] = psb_us(); continue; }
		if (p == P_CLOCK30 || p == P_CLOCK25 || p == P_EDGE) {
			due += period;
			if ((int32_t)(psb_us() - due) > (int32_t)period) due = psb_us();        /* far behind: do not catch up */
			until(due);
		}
		present(p == P_VSYNC || p == P_TWO ? 0 : 1);
	}
	while (p_post != p_show && !psb_exit) sceKernelDelayThread(500);
	if (psb_exit) return;
	double all = (double)(p_when[n - 1] - p_when[2]) / (n - 3);                /* two frames to settle */
	for (int i = 0; i < n; i++) {
		lat += p_when[i] - p_begin[i];
		if (i < 3) continue;
		double d = (double)(p_when[i] - p_when[i - 1]) - all;
		dev += d < 0 ? -d : d;
		uint32_t v = p == P_FREE ? 0 : p_vbl[i] - p_vbl[i - 1];
		hist[v > 5 ? 5 : v]++;
		if (p != P_FREE && (!v || v < p_min)) sum = 1000;
		sum++;
	}
	if (sum != (uint32_t)n - 3 || (p != P_FREE && p_show != (uint32_t)n)) { psb_log("X,frames lost or shown too early\n"); s_bad++; }
	psb_log("F,%s,%s%s,%.2f,%.2f,%.2f,%.2f,%.2f,%u,%u,%u,%u,%u\n", LOAD[l], POL[p], mark, 1e6 / all, dev / (n - 3) / 1000, lat / n / 1000,
	        cpu / 1000.0 / n, s_spun / 1000.0 / n, (unsigned)hist[1], (unsigned)hist[2], (unsigned)hist[3], (unsigned)hist[4], (unsigned)hist[5]);
}
static void part_frame(void)
{
	psb_log("\nH,load,how,frames a second,mean deviation ms,start to screen ms,work ms,spun ms,stood 1 vblank,2,3,4,5 or more\n");
	for (int l = 0; l < 5 && !psb_exit; l++) {
		for (int p = 0; p < NPOL && !psb_exit; p++)
			if ((p != P_CLOCK25 && p != P_EDGE) || l < 2) frames(l, p, "");
		frames(l, P_TWO, " (control)");
		pspDebugScreenPrintf(".");
	}
}

/* ---- part 5: a game that steps 60 times a second. L = one step, R = one picture */
static const char *const LOG[4] = { "a picture after every step", "2 steps a picture", "steps by the clock, 1 to 4, 30 pictures at most",
	"1 step of double length a picture" };
static void part_logic(void)
{
	static const uint16_t C[5][2] = { { 3, 8 }, { 4, 14 }, { 6, 18 }, { 10, 12 }, { 14, 20 } };
	psb_log("\nH,step ms,picture ms,how,game speed %%,pictures a second,most steps for one picture\n");
	for (int c = 0; c < 5 && !psb_exit; c++) {
		for (int m = 0; m < 4 && !psb_exit; m++) {
			uint32_t steps = 0, pics = 0, most = 0, all = 0, len = SMOKE ? 200000 : 1200000;
			show_reset(m == 0 ? 1 : 2);
			uint32_t t0 = psb_us(), t = 0, done = 0;
			double debt = 1;
			for (int k = 0; (k < 6 || t < len) && all < MAXF && !psb_exit; k++) {
				uint32_t n = m == 1 ? 2 : 1;
				if (m == 2) {
					t = psb_us();
					debt += (t - t0 - done) / VB_US;
					done = t - t0;
					n = (uint32_t)debt;
					if (n > 4) { n = 4; debt = 4; }        /* the rest is slow motion, not a longer frame */
					debt -= n;
				}
				if (n > most) most = n;
				for (uint32_t i = 0; i < n; i++) work(C[c][0] * 1000u);
				work(C[c][1] * 1000u);
				present(1);
				if (k > 4) steps += m == 3 ? 2 : n;        /* from picture 4 on the screen to the last one */
				all++;
				t = psb_us() - t0;
			}
			while (p_post != p_show && !psb_exit) sceKernelDelayThread(500);
			if (psb_exit) return;
			pics = all - 5;
			t = p_when[all - 1] - p_when[4];
			psb_log("G,%u,%u,%s,%.1f,%.2f,%u\n", C[c][0], C[c][1], LOG[m], 100.0 * steps * VB_US / t, 1e6 * pics / t, (unsigned)most);
		}
		pspDebugScreenPrintf(".");
	}
}

/* ---- part 6: loading. Virtual time in us. A loader that charges a fifth of what it costs, and a loading screen that draws at
   every guest vblank; three logos that only wait */
static uint64_t b_vt, b_vb;
static uint32_t b_draws, b_t0;
static int b_mode;                                         /* 0 free, 1 idle waits for the clock, 2 also pulled up to the clock */
static void b_events(void)
{
	while (b_vt >= b_vb && !psb_exit) {
		b_vb += 16683;
		work(4000);                                        /* the loading screen */
		b_vt += 400;
		b_draws++;
	}
}
static void b_charge(uint32_t us)
{
	b_vt += us;
	if (b_mode == 2 && psb_us() - b_t0 > b_vt) b_vt = psb_us() - b_t0;
	b_events();
}
static void b_idle(uint64_t t)                             /* every guest thread sleeps until t */
{
	while (b_vt < t && !psb_exit) {
		uint64_t e = b_vb < t ? b_vb : t;
		if (b_mode && (int32_t)((uint32_t)e - (psb_us() - b_t0)) > 0) until(b_t0 + (uint32_t)e);
		if (e > b_vt) b_vt = e;
		b_events();
	}
}
static const char *const BOOT[3] = { "virtual time runs free", "idle time waits for the clock", "virtual time follows the clock" };
static void part_boot(void)
{
	psb_log("\nH,loading,real ms,guest ms,loading screens drawn\n");
	for (int k = 0; k < 4 && !psb_exit; k++) {             /* the first one again at the end */
		b_mode = k % 3;
		b_vt = 0;
		b_vb = 16683;
		b_draws = 0;
		b_t0 = psb_us();
		for (int i = 0; i < 3; i++) b_idle(b_vt + (SMOKE ? 50000 : 300000));
		for (int i = 0; i < (SMOKE ? 40 : 400); i++) {
			work(3000);
			b_charge(600);
			if (i % 8 == 7) b_idle(b_vb);                  /* waits for the next vblank */
		}
		psb_log("B,%s%s,%.1f,%.1f,%u\n", BOOT[b_mode], k == 3 ? " (control)" : "", (psb_us() - b_t0) / 1000.0, (double)b_vt / 1000,
		        (unsigned)b_draws);
	}
	/* the first frames of the game after loading: 10 ms of work, 2 guest vblanks, paced; the clocks are off by `d` */
	psb_log("\nH,virtual clock ahead ms,at the first frame,first 30 frames ms (1001 is right),longest frame ms,shortest ms\n");
	for (int k = 0; k < 5 && !psb_exit; k++) {
		int32_t d = k == 0 ? 0 : k < 3 ? 400000 : -400000;
		int fix = k == 2 || k == 4;
		uint32_t most = 0, least = ~0u, t0 = psb_us();
		uint32_t base = t0 + (uint32_t)d;                  /* real moment that belongs to the guest's "now" */
		if (fix) base = t0;
		for (int i = 0; i < (SMOKE ? 10 : 30) && !psb_exit; i++) {
			uint32_t a = psb_us();
			work(10000);
			uint32_t due = base + (uint32_t)((i + 1) * 2 * VB_US);
			if ((int32_t)(due - psb_us()) > 0) until(due);
			a = psb_us() - a;
			if (a > most) most = a;
			if (a < least) least = a;
		}
		psb_log("R,%d,%s,%.1f,%.1f,%.1f\n", (int)d / 1000, fix ? "clocks set equal" : "as it is", (psb_us() - t0) / 1000.0, most / 1000.0,
		        least / 1000.0);
	}
	pspDebugScreenPrintf(".");
}

int main(int argc, char **argv)
{
	psb_start(argc, argv, "pacebench");
	psb_say("PACEBENCH b" STR(BUILD_NUM) " - virtual time, waiting, frame pace\n");
	psb_log("model %d\n", kuKernelGetModel());
	psb_ark_report();
	if (!psb_clock_report("start") && !psb_emulator) s_bad++;
	psb_fpu_init(0);
	psb_say("Do not press HOME, do not sleep. A minute and a half.\n");
	s_ev = sceKernelCreateSema("ev", 0, 0, 1000, NULL);
	uint32_t t0 = psb_us();
	int rc = sceKernelRegisterSubIntrHandler(PSP_VBLANK_INT, 0, on_vblank, NULL);
	if (s_ev < 0 || rc < 0 || (rc = sceKernelEnableSubIntr(PSP_VBLANK_INT, 0)) < 0) {
		psb_say("no vblank handler (%08X)\n", (unsigned)rc);
		s_bad++;
	} else {
		part_clock();
		if (!psb_exit) part_wait();
		if (!psb_exit) part_loop();
		if (!psb_exit) part_frame();
		if (!psb_exit) part_logic();
		if (!psb_exit) part_boot();
		sceKernelDisableSubIntr(PSP_VBLANK_INT, 0);
		sceKernelReleaseSubIntrHandler(PSP_VBLANK_INT, 0);
	}
	if (!psb_clock_report("end") && !psb_emulator) s_bad++;
	psb_say("\ntotal %u s, wrong results: %d\n", (unsigned)((psb_us() - t0) / 1000000), s_bad);
	psb_log("END,%s\n", psb_exit ? "aborted" : "complete");
	psb_finish();
	return 0;
}
