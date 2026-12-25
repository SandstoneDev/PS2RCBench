/*
 * SNDBENCH - the PS2's sound chip (SPU2) in software on a PSP.
 *   adpcm    decoding: PS2RC's decoder, a faster one, one on the VFPU
 *   voices   8 to 48 voices: PS2RC's engine against a renderer that works voice by voice, integer and VFPU
 *   engine   what else changes the engine's price: moving volumes, chunk size, fewer mixed voices, no samples at all
 *   banks    (second log) reading from the Memory Stick beside the game's thread
 *   ME part  (second log, last) the same engine on the Media Engine, alone and with the main CPU loading the memory
 * A / B / C: A and C = the control of the group, B = the case. Every result is checked in every segment.
 */
#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <pspdebug.h>
#include "psb_ku.h"
#include <stdio.h>
#include <string.h>
#include "psb.h"
#include "snd.h"

#define BUILD_NUM 1
PSP_MODULE_INFO("SNDBENCH", PSP_MODULE_USER, 1, 0);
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

static uint32_t s_err[MAXCASES];
static uint8_t s_seen[MAXCASES];
static void segment(const Case *c, Smp *s)
{
	memset(s, 0, sizeof *s);
	sceKernelDcacheWritebackInvalidateAll();
	sn_setup(c);
	snap(s_a);
	sn_run(c, c->reps);
	snap(s_b);
	take(s);
	uint32_t worst;
	int bad = sn_verify(c, &worst);
	if (!bad && !s_seen[c - sn_case] && c->kern >= K_ENGINE) {      /* once a case: the check must notice one wrong sample */
		s_seen[c - sn_case] = 1;
		g_out[2 * FRAMES - 3] ^= 0x4000;
		if (!sn_verify(c, &worst)) { psb_log("X,%s,%s,%s,the check is blind\n", c->group, c->name, c->var); s_bad++; }
		g_out[2 * FRAMES - 3] ^= 0x4000;
		bad = sn_verify(c, &worst);
	}
	if (worst > s_err[c - sn_case]) s_err[c - sn_case] = worst;
	if (bad) {
		psb_log("X,%s,%s,%s,wrong %d, largest difference %u\n", c->group, c->name, c->var, bad, (unsigned)worst);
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

static void part(void)
{
	static Smp s[3][ROUNDS];
	double e[5] = { 0 };
	psb_log("H,group,name,variant,voices,pitch,chunk,A,B,C,Bmin,Bmax,AC%%,stall,imiss,dmiss,dwb,largest error,note   (per 48 kHz frame or decoded sample: cycles, then counters)\n");
	for (int i = 0; i < sn_count && !psb_exit; i++) {
		const Case *c = &sn_case[i], *ctl = &sn_case[c->ctl];
		int before = s_bad;
		for (int r = 0; r < ROUNDS; r++)
			for (int x = 0; x < 3; x++) segment(x == 1 ? c : ctl, &s[x][r]);
		if (s_bad != before) continue;
		if (c->kern == K_EMPTY) {
			for (int f = 0; f < 5; f++) e[f] = median(s[1], f, NULL, NULL);
			psb_log("E,%.0f\n", e[0]);
			continue;
		}
		double v[3], n = (double)c->reps * c->items;
		uint32_t l, u;
		for (int x = 0; x < 3; x++) v[x] = (median(s[x], 0, NULL, NULL) - e[0]) / n;   /* a control has the same reps and items */
		median(s[1], 0, &l, &u);
		double ac = 100.0 * (v[2] - v[0]) / v[0];
		psb_log("R,%s,%s,%s,%u,%u,%u,%.3f,%.3f,%.3f,%.3f,%.3f,%.2f,", c->group, c->name, c->var, c->voices, (unsigned)c->pitch, (unsigned)c->chunk,
		        v[0], v[1], v[2], (l - e[0]) / n, (u - e[0]) / n, ac);
		if (s_hw) for (int f = 1; f < 5; f++) psb_log("%.4f,", (median(s[1], f, NULL, NULL) - e[f]) / n);
		else psb_log("-,-,-,-,");
		psb_log("%u,%s\n", (unsigned)s_err[i], ac > 1.0 || ac < -1.0 ? "noisy" : "");
		pspDebugScreenPrintf(".");
		scePowerTick(0);
	}
}

/* ---- sound banks from the Memory Stick: this program's own EBOOT.PBP is read again and again, 1 MB in all */
#define BANK (1024 * 1024)
static uint8_t s_bank[64 * 1024] PSB_ALIGN64;
static const char *s_self;
static volatile int s_left, s_io_err;
static uint32_t s_piece;
static void bank_read(void)
{
	SceUID f = sceIoOpen(s_self, PSP_O_RDONLY, 0);
	if (f < 0) { s_io_err = 1; s_left = 0; return; }
	while (s_left > 0 && !psb_exit) {
		int n = sceIoRead(f, s_bank, s_piece);
		if (n < 0) { s_io_err = 1; break; }
		if (n < (int)s_piece && sceIoLseek32(f, 0, PSP_SEEK_SET) != 0) { s_io_err = 1; break; }
		s_left -= n;
	}
	sceIoClose(f);
	s_left = 0;
}
static int bank_thread(SceSize n, void *p) { (void)n; (void)p; bank_read(); return 0; }
/* work until the reading is done (or `us`); returns the loops done, *gap = the longest time the thread did not run */
static PSB_NOIPA uint32_t busy(uint32_t us, int idle_ok, uint32_t *gap)
{
	uint32_t n = 0, t0 = psb_us(), last = t0, now = t0;
	*gap = 0;
	while (us && now - t0 >= us ? 0 : idle_ok || s_left > 0) {
		for (volatile int i = 0; i < 100; i++) {}
		n++;
		now = psb_us();
		if (now - last > *gap) *gap = now - last;
		last = now;
	}
	return n;
}
static void bank_part(void)
{
	static const uint32_t P[] = { 4096, 16384, 65536 };
	int prio = sceKernelGetThreadCurrentPriority();
	uint32_t gap, n = busy(300000, 1, &gap);
	double rate = n / 300000.0;
	psb_log("H,piece,how,ms for 1 MB,MB/s,main thread's share of the CPU %% (without its own waits),longest pause us,1 ms waits lasted at most us\nB,-,no reading,-,-,100,%u,-\n", (unsigned)gap);
	for (int i = 0; i < 3 && !psb_exit; i++)
		for (int how = 0; how < 3 && !psb_exit; how++) {     /* 0: main waits, 1: thread below main, 2: above */
			s_piece = P[i];
			s_left = BANK;
			s_io_err = 0;
			n = gap = 0;
			uint32_t slept = 0, late = 1000;
			uint32_t t = psb_us();
			if (how == 0) bank_read();
			else {
				SceUID th = sceKernelCreateThread("bank", bank_thread, prio + (how == 1 ? 1 : -1), 0x2000, PSP_THREAD_ATTR_USER, NULL);
				if (th < 0 || sceKernelStartThread(th, 0, NULL) < 0) { s_io_err = 1; s_left = 0; }
				while (how == 1 && s_left > 0) {
					/* a thread below main runs only while main waits: here 1 ms after every 15 */
					uint32_t g, z;
					n += busy(15000, 0, &g);
					if (g > gap) gap = g;
					if (s_left <= 0) break;
					z = psb_us();
					sceKernelDelayThread(1000);
					z = psb_us() - z;
					slept += z;
					if (z > late) late = z;
				}
				if (how == 2) n = busy(0, 0, &gap);
				if (th >= 0) { sceKernelWaitThreadEnd(th, NULL); sceKernelDeleteThread(th); }
			}
			t = psb_us() - t;
			if (s_io_err) { psb_log("B,%u,%d,READ ERROR\n", (unsigned)s_piece, how); continue; }
			psb_log("B,%u,%s,%.1f,%.2f,%.1f,%u,%u\n", (unsigned)s_piece, how == 0 ? "main waits" : how == 1 ? "thread below main" : "thread above main",
			        t / 1000.0, BANK / 1.048576 / t, 100.0 * n / rate / (t - slept), (unsigned)gap, (unsigned)late);
		}
}

/* ---- the Media Engine. The main CPU's load: a chain of loads that miss, over 256 KB */
#define LINES 4096
static uint32_t s_chain[LINES * 16] PSB_ALIGN64;
static void chain_init(void)
{
	static uint16_t o[LINES];
	uint32_t r = 1;
	for (int i = 0; i < LINES; i++) o[i] = (uint16_t)i;
	for (int i = LINES - 1; i > 0; i--) { r = r * 1664525u + 1013904223u; int j = (int)((r >> 8) % (uint32_t)i); uint16_t t = o[i]; o[i] = o[j]; o[j] = t; }
	for (int i = 0; i < LINES; i++) s_chain[o[i] * 16] = (uint32_t)(uintptr_t)&s_chain[o[(i + 1) % LINES] * 16];
}
/* batches of 64 loads until the ME is done (until_me) or `max` batches; returns the batches */
static PSB_NOIPA uint32_t load(int until_me, uint32_t max)
{
	const uint32_t *p = s_chain;
	uint32_t n = 0;
	while (n < max) {
		for (int i = 0; i < 16; i++) { p = *(const uint32_t *const *)p; p = *(const uint32_t *const *)p; p = *(const uint32_t *const *)p; p = *(const uint32_t *const *)p; }
		n++;
		if (psb_me_done() && until_me) break;
	}
	__asm__ volatile("" : : "r"(p));
	return n;
}
/* *side: what a command costs the main CPU, cycles; *wall: the command from start to end, us, only with the load */
static int me_run(const Case *c, int loaded, uint32_t *cyc, double *per_load, double *side, double *wall)
{
	sn_voices(&g_spu, c->voices, c->kind, c->pitch);
	uint32_t a[3] = { (uint32_t)(uintptr_t)&g_spu, (uint32_t)(uintptr_t)g_out, c->chunk };
	memset(g_out, 0x55, 4 * FRAMES);                   /* else the main CPU's right samples would hide a silent ME */
	uint32_t q = psb_count(), w = psb_us();
	if (!psb_me_send(a, 3)) return 0;
	q = psb_count() - q;
	if (loaded) {
		uint32_t t = psb_count(), n = load(1, 100000);
		*per_load = (psb_count() - t) / (64.0 * n);
		*wall = psb_us() - w;
	}
	if (!psb_me_wait(500000, cyc)) return 0;
	uint32_t t = psb_count();
	sceKernelDcacheInvalidateRange(g_out, 4 * FRAMES);
	*side = q + (psb_count() - t);
	sceKernelDcacheWritebackInvalidateAll();
	return 1;
}
static double med(double *v)
{
	for (int i = 1; i < ROUNDS; i++) for (int j = i; j > 0 && v[j - 1] > v[j]; j--) { double t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; }
	return v[ROUNDS / 2];
}
static int me_part(void)
{
	static const struct { uint8_t voices, kind; uint16_t chunk; } T[] = { { 8, V_HOLD, 256 }, { 24, V_HOLD, 256 }, { 48, V_HOLD, 256 }, { 24, V_HOLD, 64 }, { 24, V_SWEEP, 256 } };
	char why[96];
	if (!psb_me_start(why, sizeof why)) {
		psb_say("the Media Engine was not started: %s\n", why);
		return psb_emulator;
	}
	psb_say("the Media Engine runs\n");
	chain_init();
	psb_log("H,voices,volumes,chunk,main A,ME,ME while the main CPU loads memory,main C,load alone,load while the ME renders,main CPU per command,whole command us,ME cycles per us of it   (cycles per 48 kHz frame; per load)\n");
	int ok = 1;
	for (unsigned i = 0; i < sizeof T / sizeof T[0] && ok && !psb_exit; i++) {
		/* the case of the engine with these numbers: its check knows the right samples */
		const Case *c = NULL;
		for (int k = 0; k < sn_count && !c; k++)
			if (sn_case[k].kern == K_ENGINE && sn_case[k].voices == T[i].voices && sn_case[k].kind == T[i].kind && sn_case[k].chunk == T[i].chunk && sn_case[k].pitch == 0x755 && !sn_case[k].opt) c = &sn_case[k];
		if (!c) { ok = 0; break; }
		static double v[8][ROUNDS], x;
		for (int r = 0; r < ROUNDS && ok; r++) {
			uint32_t m, l, w1, w2, t;
			sceKernelDcacheWritebackInvalidateAll();
			sn_setup(c);
			t = psb_count(); sn_run(c, 1); v[0][r] = psb_count() - t;
			ok = me_run(c, 0, &m, NULL, &v[6][r], &x);
			int bad = sn_verify(c, &w1);
			ok = ok && me_run(c, 1, &l, &v[5][r], &x, &v[7][r]);
			bad += sn_verify(c, &w2);
			sceKernelDcacheWritebackInvalidateAll();
			sn_setup(c);
			t = psb_count(); sn_run(c, 1); v[3][r] = psb_count() - t;
			sceKernelDcacheWritebackInvalidateAll();
			t = psb_count(); load(0, 1000); v[4][r] = (psb_count() - t) / 64000.0;
			v[1][r] = m;
			v[2][r] = l;
			if (ok && bad) { psb_log("X,ME,%u,%u,wrong %d, largest difference %u %u\n", T[i].voices, T[i].chunk, bad, (unsigned)w1, (unsigned)w2); s_bad++; }
		}
		if (!ok) break;
		psb_log("M,%u,%s,%u,%.3f,%.3f,%.3f,%.3f,%.2f,%.2f,%.0f,%.0f,%.1f\n", T[i].voices, T[i].kind == V_SWEEP ? "sweeping" : "constant", T[i].chunk,
		        med(v[0]) / FRAMES, med(v[1]) / FRAMES, med(v[2]) / FRAMES, med(v[3]) / FRAMES, med(v[4]), med(v[5]), med(v[6]), med(v[7]), med(v[2]) * (FRAMES + WARM) / FRAMES / med(v[7]));
	}
	if (!ok) psb_say("THE MEDIA ENGINE DID NOT ANSWER\n");
	psb_me_stop();
	psb_me_log();
	return ok;
}

int main(int argc, char **argv)
{
	psb_start(argc, argv, "sndbench");
	s_self = argc > 0 ? argv[0] : "";
	psb_fpu_init(1);
	psb_vfpu_init();
	psb_say("SNDBENCH b%d - SPU2 sound\n", BUILD_NUM);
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
	sn_make_ram();
	sn_build();
	psb_say("%d cases, %d rounds. Do not press HOME, do not sleep.\nAbout a minute.\n\n", sn_count, ROUNDS);
	uint32_t t0 = psb_us();
	s_hw = psb_hw_open();
	psb_say("counter window: %s\n", s_hw ? "open" : psb_emulator ? "emulator, skipped" : "NOT OPEN, cycles from CP0 Count only");
	part();
	int still = psb_hw_ok(), bad = s_bad;
	psb_say("\nwrong results: %d\n", bad);
	/* closed before the Memory Stick is used; the last part has cycles only (CP0 Count) */
	psb_hw_close();
	psb_hw_report();
	if (s_hw && !still) psb_say("THE COUNTER WINDOW CLOSED DURING THE RUN: discard it\n");
	psb_log("main part %u ms\nEND,%s\n", (unsigned)((psb_us() - t0) / 1000), !bad && !psb_exit && still == s_hw ? "complete" : "INCOMPLETE");
	s_hw = 0;
	int me = 0;
	int saved = psb_log_next("sndbench_me") == 0;
	if (!saved) psb_say("THE LOG WAS NOT WRITTEN (memory stick?): the last part is skipped\n");
	else {
		psb_say("The main log is saved. Last part: the Media Engine.\nIf the PSP hangs here, switch it off and tell me.\n");
		psb_log("SNDBENCH b%d, Media Engine%s\n", BUILD_NUM, psb_emulator ? ", EMULATOR" : "");
		bank_part();
		me = me_part();
	}
	int ok = psb_clock_report("end");
	psb_say("total %u s, wrong results: %d\n", (unsigned)((psb_us() - t0) / 1000000), s_bad);
	psb_log("END,%s\n", saved && me && !s_bad && !psb_exit && (ok || psb_emulator) ? "complete" : "INCOMPLETE");
	psb_finish();
	return 0;
}
