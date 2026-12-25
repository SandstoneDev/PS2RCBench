/* MEPORTBENCH: the Media Engine's side. psb_me.c writes back and invalidates the ME's D-cache before and after a command;
   inside a command the cache is handled here. */
#include "psb.h"
#include "jobs.h"
Shared g_shared PSB_ALIGN64;
static inline void me_sync(void) { __asm__ volatile("sync" ::: "memory"); }
static inline uint32_t count(uint32_t sim) { uint32_t c = 0; if (!sim) __asm__ volatile("mfc0 %0, $9" : "=r"(c)); return c; }
static __attribute__((noinline)) void cl_all(void)
{
	me_sync();
	for (uint32_t i = 0; i < 8192u; i += 64u) __asm__ volatile("cache 0x14, 0(%0)\n\tcache 0x14, 0(%0)" : : "r"(i) : "memory");
	me_sync();
}

/* a queue of mesh ranges. The input may have been changed by the main CPU, the output is for the GE: it has to be in RAM.
   M_ALL    whole D-cache before and after            M_RANGE  the input's lines invalidated, the output's written back
   M_UNC    input as M_RANGE, output stored uncached  M_STATIC the input never changes, output uncached */
static void serve(volatile PsbMeCtl *c, uint32_t sim)
{
	uint32_t h = 0;
	SH->head = 0;
	me_sync();
	SH->ready = 1;
	for (;;) {
		while (SH->tail == h) if (c->exit_req) return;
		uint32_t k = h & (RING - 1), from = SH->e[k].from, to = SH->e[k].to, how = SH->e[k].how;
		if (from == END_ENTRY) return;
		uint32_t n = to - from;
		if (how == M_ALL && !sim) cl_all();
		if (how == M_RANGE || how == M_UNC) cl_inv(mesh_src(from), n * 1024);
		for (uint32_t i = from; i < to; i++) job_unit(J_MESH, i, 0, how >= M_UNC ? 0x40000000u : 0);
		if (how == M_ALL && !sim) cl_all();
		if (how == M_RANGE) cl_wb(g_o[0] + from * MESH_OUT, n * MESH_OUT);
		me_sync();                                        /* the stores first, then the news */
		SH->head = ++h;
	}
}
/* from the last unit down, until the main CPU, which comes from the first one up, has claimed the next. The main CPU does a
   unit both have claimed; one unit may be done twice, none is left out. No atomic operation is needed */
static uint32_t meet(volatile PsbMeCtl *c, uint32_t job)
{
	uint32_t j = job_units[job], n = 0;
	while (j && !c->exit_req) {
		j--;
		SH->hi = j;
		me_sync();
		if (j < SH->lo) break;
		job_unit(job, j, 0, 0x40000000u);
		n++;
	}
	me_sync();
	return n;
}

uint32_t psb_me_work(volatile PsbMeCtl *c)
{
	uint32_t op = c->a[0], job = c->a[1], unc = c->a[2], sim = c->magic, t;
	me_fpu();
	if (op == OP_JOB) {
		uint32_t to = c->a[4];
		t = count(sim);
		for (uint32_t i = c->a[3]; i < to && !c->exit_req; i++) job_unit(job, i, c->a[5], unc);
		return count(sim) - t;
	}
	if (op == OP_SERVE) { serve(c, sim); return 0; }
	if (op == OP_MEET) return meet(c, job);
	if (op == OP_LOOP) {
		uint32_t n = 0, i = 0, u = job_units[job];
		for (int k = 0; k < 2; k++) for (i = 0; i < u && !c->exit_req; i++) job_unit(job, i, 1, unc);     /* warm */
		SH->ready = 1;
		me_sync();
		i = 0;
		/* works on until the main CPU's window opens, then counts */
		while (!SH->go && !c->exit_req) { job_unit(job, i, 1, unc); if (++i == u) i = 0; }
		t = count(sim);
		while (!SH->stop && !c->exit_req) {
			job_unit(job, i, 1, unc);
			n++;
			if (++i == u) i = 0;
		}
		SH->cyc = count(sim) - t;
		SH->units = n;
		me_sync();
		return n;
	}
	/* OP_READ: one word, uncached, then through the cache */
	{
		uint32_t v = *(volatile uint32_t *)(uintptr_t)(c->a[1] | 0x40000000u);
		return v == *(volatile uint32_t *)(uintptr_t)c->a[1] ? v : ~v;
	}
}
