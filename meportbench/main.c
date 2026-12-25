/*
 * MEPORTBENCH - what a port can give to the Media Engine, and what it costs.
 *   jobs      the same code on both CPUs, from cold caches: meshes, transform, texture, sound, unpacking, checksum, copy
 *   handover  a queue of small jobs: how small may a job be, four ways to keep the caches right
 *   share     128 units done by both CPUs together: halves, a queue, meeting in the middle
 *   together  main CPU, ME and GE all working: who slows down whom
 *   memory    (own log, last) which addresses of main RAM the ME can read
 * Main part without an ME (emulator): a thread plays the ME, for the logic only; its numbers mean nothing.
 */
#include <pspkernel.h>
#include <pspsysmem.h>
#include <pspdebug.h>
#include <psppower.h>
#include "psb_ku.h"
#include <string.h>
#include "psb.h"
#include "jobs.h"
#include "../sndbench/snd.h"
#define BUILD_NUM 1
#ifndef ROUNDS
#define ROUNDS 5
#endif
PSP_MODULE_INFO("MEPORTBENCH", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(128);
PSP_HEAP_SIZE_KB(256);
extern char end[];
static int s_bad, s_dead;
static uint8_t s_ref[J_N][OUTB / 2] PSB_ALIGN64;            /* the copy has its source */
static const char *const NAME[J_N + 2] = { "meshes to GE vertices", "transform (FPU)", "texture 256x256 GS order", "sound 24 voices", "unpack 128 KB", "checksum 128 KB", "copy 256 KB", "transform (VFPU)", "nothing" };

static inline uint32_t now(void) { return psb_emulator ? psb_us() * 333u : psb_count(); }
static double med(double *v)
{
	for (int i = 1; i < ROUNDS; i++) for (int j = i; j > 0 && v[j - 1] > v[j]; j--) { double t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; }
	return v[ROUNDS / 2];
}
static void fail(const char *what) { if (!s_dead) psb_say("THE MEDIA ENGINE DID NOT ANSWER: %s\n", what); s_dead = 1; }
static inline void pause(void) { for (int i = 0; i < 30; i++) __asm__ volatile("nop"); }      /* leaves the bus to the ME */
/* spins (the CPU's counter stands still in a sleeping thread) until *p == want; at most a second */
static int spin(volatile uint32_t *p, uint32_t want, const char *what)
{
	uint32_t t = psb_us();
	for (uint32_t i = 1; *p != want; i++) {
		pause();
		if (psb_emulator) sceKernelDelayThread(50);
		if (!(i & 1023) && (psb_us() - t > 1000000u || psb_me_faulted())) { fail(what); return 0; }
	}
	return 1;
}
static int send(uint32_t op, uint32_t job, uint32_t unc, uint32_t from, uint32_t to, uint32_t who)
{
	uint32_t a[6] = { op, job, unc, from, to, who };
	if (s_dead || !psb_me_send(a, 6)) { fail("send"); return 0; }
	return 1;
}
static int done(uint32_t *r0)
{
	uint32_t t = psb_us();
	for (uint32_t i = 1; !psb_me_done(); i++) {
		pause();
		if (psb_emulator) sceKernelDelayThread(50);
		if (!(i & 1023) && (psb_us() - t > 1000000u || psb_me_faulted())) { fail("command"); return 0; }
	}
	return psb_me_wait(1000, r0);
}

/* ---- results. The output is written back or uncached by whoever made it; nothing of it is dirty here */
static uint32_t wrong(uint32_t job, uint32_t who)
{
	uint32_t j = job == J_XFORM_VFPU ? J_XFORM : job, n = 0, b = job_bytes[j];
	const uint8_t *r = j == J_COPY ? g_from[who] : j == J_UNPACK ? g_plain : s_ref[j];
	sceKernelDcacheWritebackInvalidateAll();
	if (job == J_XFORM_VFPU) {                              /* rounds differently: one off is right, the clip code follows it */
		const int16_t *x = (const int16_t *)(const void *)g_o[who], *y = (const int16_t *)(const void *)r;
		for (uint32_t i = 0; i < b / 2; i++) { int d = x[i] - y[i]; if ((i & 3) != 3 && (d > 1 || d < -1)) n++; }
		for (uint32_t i = 0; i < b / 2; i += 4) {
			int c = (x[i] < 0) | (x[i] >= 480) << 1 | (x[i + 1] < 0) << 2 | (x[i + 1] >= 272) << 3;
			n += x[i + 3] != c;
		}
		return n;
	}
	for (uint32_t i = 0; i < b; i += 4) n += *(const uint32_t *)(const void *)(g_o[who] + i) != *(const uint32_t *)(const void *)(r + i);
	return n;
}
static void check(const char *part, uint32_t job, uint32_t who, uint32_t v)
{
	if (s_dead) return;
	uint32_t n = wrong(job, who);
	if (n) { psb_log("X,%s,%s,%u: %u wrong\n", part, NAME[job], (unsigned)v, (unsigned)n); s_bad++; }
}
static void clear(uint32_t who) { memset(g_o[who], 0x55, OUTB); sceKernelDcacheWritebackInvalidateAll(); }
void t8_gs_table(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h);
void gs_tables(uint32_t w);
static void references(void)
{
	for (uint32_t j = 0; j < J_N; j++) {
		if (j == J_COPY || j == J_UNPACK) continue;
		job_setup(j, 0);
		for (uint32_t i = 0; i < job_units[j]; i++) job_unit(j, i, 0, 0);
		memcpy(s_ref[j], g_o[0], job_bytes[j]);
	}
	gs_tables(256);                                         /* these two have a second opinion */
	t8_gs_table(s_ref[J_TEX], g_from[0], 256, 256);
	static Spu2 e;
	sn_voices(&e, 24, V_HOLD, 0x755);
	for (int i = 0; i < 4; i++) spu2_render48(&e, (int16_t *)(void *)(s_ref[J_SOUND] + i * 1024), 256);
	/* the check must see one wrong word */
	memcpy(g_o[0], s_ref[J_MESH], job_bytes[J_MESH]);
	g_o[0][1000] ^= 1;
	if (wrong(J_MESH, 0) != 1) { psb_log("X,the check is blind\n"); s_bad++; }
}

/* ---- jobs */
static double main_job(uint32_t j)
{
	job_setup(j, 0);
	clear(0);
	uint32_t n = job_units[j == J_XFORM_VFPU ? J_XFORM : j], t = now();
	for (uint32_t i = 0; i < n; i++) job_unit(j, i, 0, 0);
	t = now() - t;
	check("jobs", j, 0, 0);
	return t;
}
static void part_jobs(void)
{
	psb_log("H,job,output bytes,main A,ME,main C,ME stores uncached,main CPU to start it,start to finish   (cycles, all units, cold caches)\n");
	for (uint32_t j = 0; j <= J_XFORM_VFPU && !psb_exit && !s_dead; j++) {
		static double v[6][ROUNDS];
		int me = j < J_N;
		for (int r = 0; r < ROUNDS && !s_dead; r++) {
			uint32_t c = 0;
			v[0][r] = main_job(j);
			for (int unc = 0; me && unc < 2; unc++) {
				job_setup(j, 1);
				clear(1);
				uint32_t t = now(), s;
				if (!send(OP_JOB, j, unc ? 0x40000000u : 0, 0, job_units[j], 1)) break;
				s = now() - t;
				if (!done(&c)) break;
				if (!unc) { v[4][r] = s; v[5][r] = now() - t; }
				v[unc ? 3 : 1][r] = c;
				check("jobs, ME", j, 1, (uint32_t)unc);
			}
			v[2][r] = main_job(j);
		}
		if (s_dead) return;
		psb_log("J,%s,%u,%.0f,", NAME[j], (unsigned)job_bytes[me ? j : J_XFORM], med(v[0]));
		if (me) psb_log("%.0f,%.0f,%.0f,%.0f,%.0f\n", med(v[1]), med(v[2]), med(v[3]), med(v[4]), med(v[5]));
		else psb_log("-,%.0f,-,-,-\n", med(v[2]));
		pspDebugScreenPrintf(".");
	}
}

/* ---- the queue */
static uint32_t s_tail;
static int serve_begin(void)
{
	SH->tail = s_tail = 0;
	SH->stop = 0;
	SH->ready = 0;
	return send(OP_SERVE, 0, 0, 0, 0, 0) && spin(&SH->ready, 1, "queue");
}
static inline void push(uint32_t from, uint32_t to, uint32_t how)
{
	uint32_t k = s_tail & (RING - 1);
	SH->e[k].from = from;
	SH->e[k].to = to;
	SH->e[k].how = how;
	__asm__ volatile("sync" ::: "memory");
	SH->tail = ++s_tail;
}
static int serve_end(void) { push(END_ENTRY, 0, 0); return done(NULL); }
/* the game has just changed the first n meshes: one word of every line gets another value */
static uint8_t s_odd[NMESH], s_ref2[NMESH * MESH_OUT] PSB_ALIGN64;
static uint32_t s_work[2048] PSB_ALIGN64;                  /* 8 KB the game is busy with */
static void touch(uint32_t n)
{
	uint32_t *p = (uint32_t *)(uintptr_t)mesh_src(0);
	for (uint32_t i = 0; i < n * 256; i += 16) p[i] ^= 0x00010001u;
	for (uint32_t i = 0; i < n; i++) s_odd[i] ^= 1;
}
static void restore(void)                                  /* the meshes as they were */
{
	for (uint32_t m = 0; m < NMESH; m++) {
		uint32_t *p = (uint32_t *)(uintptr_t)mesh_src(m);
		for (uint32_t i = 0; s_odd[m] && i < 256; i += 16) p[i] ^= 0x00010001u;
		s_odd[m] = 0;
	}
	sceKernelDcacheWritebackInvalidateAll();
}
static void busy_cache(void) { for (uint32_t i = 0; i < 2048; i += 4) s_work[i] += i; }
static PSB_NOIPA uint32_t reread(void)
{
	uint32_t a = 0;
	for (uint32_t i = 0; i < 2048; i += 16) a += s_work[i];
	return a;
}
static void meshes_right(uint32_t n, const char *how, int x)
{
	sceKernelDcacheWritebackInvalidateAll();
	for (uint32_t i = 0; i < n; i++)
		if (memcmp(g_o[0] + i * MESH_OUT, (s_odd[i] ? s_ref2 : s_ref[J_MESH]) + i * MESH_OUT, MESH_OUT)) {
			psb_log("X,handover,%u,%s,%d: mesh %u\n", (unsigned)n, how, x, (unsigned)i);
			s_bad++;
			return;
		}
}
/* one job for the ME. The queue stays open between them, so the ME's cache holds what the last job left there */
static int hand(uint32_t n, uint32_t how, uint32_t *part, uint32_t *all, uint32_t *again)
{
	clear(0);
	busy_cache();
	if (how != M_STATIC) touch(n);
	uint32_t t = now(), u;
	if (how == M_ALL) sceKernelDcacheWritebackInvalidateAll();
	else if (how != M_STATIC) cl_wb(mesh_src(0), n * 1024);
	push(0, n, how);
	u = now();
	if (again) { reread(); *again = now() - u; }
	if (!spin(&SH->head, s_tail, "job")) return 0;
	if (all) { *all = now() - t; *part = u - t; }
	return 1;
}
static void part_handover(void)
{
	static const char *const HOW[4] = { "whole caches", "ranges", "ranges and uncached output", "input never changes" };
	psb_log("\nH,meshes in the job,caches,main CPU does it itself A,C,main CPU's part,push to done,main CPU reads its 8 KB again   (cycles)\n");
	touch(NMESH);
	for (uint32_t i = 0; i < NMESH; i++) job_unit(J_MESH, i, 0, 0);
	memcpy(s_ref2, g_o[0], sizeof s_ref2);
	touch(NMESH);
	if (!memcmp(s_ref2, s_ref[J_MESH], sizeof s_ref2)) { psb_log("X,handover: the change does not show\n"); s_bad++; }
	for (uint32_t n = 1; n <= NMESH && !psb_exit && !s_dead; n = n == 1 ? 2 : n == 2 ? 4 : n == 4 ? 16 : n * 8)
		for (uint32_t how = 0; how < 4 && !s_dead; how++) {
			static double v[5][ROUNDS];
			sceKernelDcacheWritebackInvalidateAll();
			if (!serve_begin() || !hand(n, how, NULL, NULL, NULL)) return;       /* the first one is not measured */
			for (int r = 0; r < ROUNDS; r++) {
				for (int x = 0; x < 3; x++) {
					uint32_t t, u, a;
					if (x == 1) {
						if (!hand(n, how, &u, &t, NULL)) return;
						meshes_right(n, HOW[how], x);
						if (!hand(n, how, NULL, NULL, &a)) return;
						v[2][r] = u;
						v[3][r] = t;
						v[4][r] = a;
					} else {
						clear(0);
						busy_cache();
						if (how != M_STATIC) touch(n);
						t = now();
						for (uint32_t i = 0; i < n; i++) job_unit(J_MESH, i, 0, 0);
						cl_wb(g_o[0], n * MESH_OUT);
						v[x ? 1 : 0][r] = now() - t;
					}
					meshes_right(n, HOW[how], x + 3);
				}
			}
			if (!serve_end()) return;
			psb_log("Q,%u,%s,%.0f,%.0f,%.0f,%.0f,%.0f\n", (unsigned)n, HOW[how], med(v[0]), med(v[1]), med(v[2]), med(v[3]), med(v[4]));
		}
	restore();
	pspDebugScreenPrintf(".");
}

/* ---- sharing. The input does not change; every result ends in RAM */
enum { S_MAIN, S_ME, S_QUEUE, S_HALF, S_MEET, S_N };
static void unit_wb(uint32_t j, uint32_t i)
{
	uint32_t b = job_bytes[j == J_XFORM_VFPU ? J_XFORM : j] / 128;
	job_unit(j, i, 0, 0);
	cl_wb(g_o[0] + i * b, b);
}
static double share(int how, uint32_t jm, uint32_t jme, uint32_t *own, uint32_t *by_me)
{
	uint32_t t, n = 0;
	clear(0);
	*by_me = how == S_MAIN ? 0 : 128;
	if (how == S_QUEUE && !serve_begin()) return 0;
	SH->lo = 0;
	SH->hi = 128;
	SH->stop = 0;
	t = now();
	if (how == S_MAIN) for (n = 0; n < 128; n++) unit_wb(jm, n);
	else if (how == S_ME) send(OP_JOB, jme, 0x40000000u, 0, 128, 0);
	else if (how == S_QUEUE) for (uint32_t i = 0; i < 128; i++) push(i, i + 1, M_STATIC);
	else if (how == S_HALF) {
		*by_me = 64;
		send(OP_JOB, jme, 0x40000000u, 64, 128, 0);
		for (n = 0; n < 64; n++) unit_wb(jm, n);
	} else {
		send(OP_MEET, jme, 0, 0, 0, 0);
		for (n = 0; n < 128; n++) {
			SH->lo = n + 1;
			__asm__ volatile("sync" ::: "memory");
			if (n > SH->hi) break;
			unit_wb(jm, n);
			if (psb_emulator && n % 8 == 7) sceKernelDelayThread(200);     /* the thread that plays the ME gets its turn */
		}
	}
	*own = now() - t;
	if (how == S_QUEUE) spin(&SH->head, 128, "queue of 128");
	else if (how != S_MAIN) done(how == S_MEET ? by_me : NULL);
	t = now() - t;
	if (how == S_QUEUE) serve_end();
	check("share", jm, 0, (uint32_t)how);
	return t;
}
static void part_share(void)
{
	static const char *const HOW[S_N] = { "main CPU alone", "ME alone", "ME: queue of 128 jobs", "half and half", "meet in the middle" };
	static const struct { uint8_t m, e; } P[] = { { J_MESH, J_MESH }, { J_XFORM, J_XFORM }, { J_XFORM_VFPU, J_XFORM } };
	psb_log("\nH,main CPU's code,ME's code,how,main alone A,this,main alone C,main CPU busy until,units by the ME   (cycles, 128 units, output in RAM)\n");
	for (int p = 0; p < 3 && !psb_exit; p++)
		for (int how = 0; how < S_N && !s_dead; how++) {
			static double v[5][ROUNDS];
			if (how == S_QUEUE && p) continue;             /* the queue knows only meshes */
			for (int r = 0; r < ROUNDS && !s_dead; r++) {
				uint32_t o, m;
				/* the VFPU transform may be off by one: every row is checked with the tolerance of its main CPU's code */
				v[0][r] = share(S_MAIN, P[p].m, P[p].e, &o, &m);
				v[1][r] = share(how, P[p].m, P[p].e, &o, &m);
				v[3][r] = o;
				v[4][r] = m;
				v[2][r] = share(S_MAIN, P[p].m, P[p].e, &o, &m);
			}
			if (s_dead) return;
			psb_log("S,%s,%s,%s,%.0f,%.0f,%.0f,%.0f,%.0f\n", NAME[P[p].m], NAME[P[p].e], HOW[how], med(v[0]), med(v[1]), med(v[2]), med(v[3]), med(v[4]));
		}
	pspDebugScreenPrintf(".");
}

/* ---- all at once: 20 ms, or as long as the GE's list takes */
typedef struct { double main, me, ge; } Cell;
static const uint8_t TM[] = { J_SPIN, J_MESH, J_XFORM_VFPU, J_COPY }, TE[] = { J_SPIN, J_SOUND, J_MESH, J_COPY };
static void cell(uint32_t jm, uint32_t je, int ge, Cell *o)
{
	uint32_t un = jm == J_SPIN ? 1 : job_units[jm == J_XFORM_VFPU ? J_XFORM : jm], n = 0, i = 0, c, u, d;
	int me = je != J_SPIN, busy;
	job_setup(je, 1);
	SH->stop = SH->ready = SH->go = 0;
	if (me) clear(1);
	if (me && (!send(OP_LOOP, je, je == J_COPY ? 0 : 0x40000000u, 0, 0, 1) || !spin(&SH->ready, 1, "loop"))) return;
	for (uint32_t k = 0; k < un; k++) job_unit(jm, k, 0, 0);
	u = psb_us();
	if (ge) ge_go();
	SH->go = 1;
	c = now();
	do {
		job_unit(jm, i, 0, 0);
		n++;
		if (++i == un) i = 0;
		busy = ge_busy();                                   /* the same two calls with and without the GE */
		d = psb_us() - u;
	} while (ge ? busy && d < 500000u : d < 20000u);
	c = now() - c;
	SH->stop = 1;
	o->main = (double)c / n;
	o->ge = d;
	if (ge && busy) { fail("the GE is not ready"); return; }
	if (me) {
		if (!done(NULL)) return;
		if (je == J_SOUND) {
			uint32_t x = 0;
			for (uint32_t i = 0; i < 1024; i++) x |= ((const uint32_t *)(const void *)g_o[1])[i] ^ 0x55555555u;
			if (!x) { psb_log("X,together: no sound\n"); s_bad++; }
		} else check("together", je, 1, (uint32_t)ge);
		o->me = SH->units ? (double)SH->cyc / SH->units : 0;
	} else o->me = 0;
}
static void part_together(void)
{
	static Cell k[4][4][2][ROUNDS];
	double v[ROUNDS];
	ge_init();
	for (int r = 0; r < ROUNDS; r++)
		for (int g = 0; g < 2; g++) for (int e = 0; e < 4; e++) for (int m = 0; m < 4 && !s_dead && !psb_exit; m++) cell(TM[m], TE[e], g, &k[m][e][g][r]);
	uint32_t px = ge_check();
	ge_term();
	pspDebugScreenInit();
	if (px) { psb_log("X,the GE drew %u wrong pixels\n", (unsigned)px); s_bad += !psb_emulator; }
	if (s_dead || psb_exit) return;
	psb_log("\nH,GE,ME,main CPU,main cycles a unit,ME cycles a unit,window us (with the GE: its time)\n");
	for (int g = 0; g < 2; g++) for (int e = 0; e < 4; e++) for (int m = 0; m < 4; m++) {
		psb_log("T,%s,%s,%s", g ? "draws" : "-", NAME[TE[e]], NAME[TM[m]]);
		for (int f = 0; f < 3; f++) {
			for (int r = 0; r < ROUNDS; r++) { Cell *c = &k[m][e][g][r]; v[r] = f == 0 ? c->main : f == 1 ? c->me : c->ge; }
			psb_log(",%.1f", med(v));
		}
		psb_log("\n");
	}
}

/* ---- the ME's view of main RAM: only addresses inside a block of our own. A bad one stops the ME, so each has its own start */
static int part_memory(void)
{
	static const uint32_t A[] = { 0x08FFFFC0u, 0x09000000u, 0x09200000u, 0x095F8200u };
	const uint32_t lo = 0x08FFF000u, size = 0x005FA000u;
	SceUID b = sceKernelAllocPartitionMemory(2, "above", PSP_SMEM_Addr, size, (void *)(uintptr_t)lo);
	if (b < 0 || (uint32_t)(uintptr_t)sceKernelGetBlockHeadAddr(b) != lo) {
		psb_log("memory: the block at %08x could not be had (%08x)\n", (unsigned)lo, (unsigned)b);
		return 0;
	}
	int ok = 1;
	for (unsigned i = 0; i < sizeof A / sizeof A[0] && !psb_exit; i++) {
		char why[96];
		uint32_t v = 0, want = 0xC0DE0000u + i, a[2] = { OP_READ, A[i] };
		*(volatile uint32_t *)(uintptr_t)A[i] = want;
		sceKernelDcacheWritebackInvalidateAll();
		if (!psb_me_start(why, sizeof why)) { psb_log("memory: %08x: no start, %s\n", (unsigned)A[i], why); ok = 0; break; }
		psb_log("memory: %08x: ", (unsigned)A[i]);
		int r = psb_me_send(a, 2) && psb_me_wait(100000, &v);
		psb_me_stop();
		psb_log(r ? v == want ? "the ME reads the right value\n" : "WRONG VALUE %08x\n" : "no answer\n", (unsigned)v);
		psb_me_log();
	}
	sceKernelFreePartitionMemory(b);
	return ok;
}

int main(int argc, char **argv)
{
	char why[96];
	psb_start(argc, argv, "meportbench");
	psb_fpu_init(1);
	psb_vfpu_init();
	psb_say("MEPORTBENCH b%d - work for the Media Engine\n", BUILD_NUM);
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
	uint32_t t0 = psb_us();
	psb_log("program ends at %08x\n", (unsigned)(uintptr_t)end);
	if ((uintptr_t)end >= 0x09000000u) { psb_say("the program is too large for the ME\n"); psb_finish(); return 0; }
	psb_say("%d rounds. Do not press HOME, do not sleep. Half a minute.\n", ROUNDS);
	jobs_init();
	references();
	psb_log("packed: %u of %u bytes\n", (unsigned)g_packed, (unsigned)sizeof g_plain);
	psb_me_sim = 1;
	if (!psb_me_start(why, sizeof why)) { psb_say("the Media Engine was not started: %s\n", why); s_dead = 1; }
	else {
		part_jobs();
		part_handover();
		part_share();
		part_together();
		psb_me_stop();
		psb_me_log();
	}
	int ok = psb_clock_report("end"), good = !s_dead && !s_bad && !psb_exit && (ok || psb_emulator);
	psb_say("total %u s, wrong results: %d\n", (unsigned)((psb_us() - t0) / 1000000), s_bad);
	psb_log("END,%s\n", good ? "complete" : "INCOMPLETE");
	if (psb_log_next("meport_mem") != 0) psb_say("THE LOG WAS NOT WRITTEN: the last part is skipped\n");
	else if (!s_dead && !psb_exit) {
		psb_say("The main log is saved. Last part: which memory the ME sees.\nIf the PSP hangs here, switch it off and tell me.\n");
		psb_log("MEPORTBENCH b%d, memory%s\n", BUILD_NUM, psb_emulator ? ", EMULATOR" : "");
		psb_log("END,%s\n", part_memory() ? "complete" : "INCOMPLETE");
	}
	psb_finish();
	return 0;
}
