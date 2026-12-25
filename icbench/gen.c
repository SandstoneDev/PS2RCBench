/* ICBENCH code generator. MIT licence. See gen.h and README.md. */
#include <string.h>
#include "gen.h"

enum { V0 = 2, V1, A0, A1, A2, A3, T0, T1, T2, T3, T4, T5, T6, T7, T8 = 24, T9, RA = 31 };
#define I(op, rs, rt, imm) ((uint32_t)(op) << 26 | (uint32_t)(rs) << 21 | (uint32_t)(rt) << 16 | ((uint32_t)(imm) & 0xFFFFu))
#define R(fn, rs, rt, rd, sa) ((uint32_t)(rs) << 21 | (uint32_t)(rt) << 16 | (uint32_t)(rd) << 11 | (uint32_t)(sa) << 6 | (fn))
#define ADDIU(t, s, i) I(9, s, t, i)
#define LW(t, o, s) I(35, s, t, o)
#define LBU(t, o, s) I(36, s, t, o)
#define SW(t, o, s) I(43, s, t, o)
#define ADDU(d, s, t) R(33, s, t, d, 0)
#define MOVE(d, s) ADDU(d, s, 0)
#define JR(s) R(8, s, 0, 0, 0)
#define JALR(s) R(9, s, 0, RA, 0)
#define NOP 0u

static struct {
	uint32_t *buf, base, pos, end;       /* pos, end: byte offsets */
	uint32_t sum, n;                     /* of one pass */
	uint8_t line[CODE_BYTES / 64 / 8];   /* executed lines */
} g;

static uint32_t s_rnd;
static uint32_t rnd(void) { s_rnd = s_rnd * 1103515245u + 12345u; return s_rnd >> 8 & 0xFFFFFFu; }
static void shuffle(uint16_t *v, uint32_t n)
{
	for (uint32_t i = n - 1; i > 0; i--) { uint32_t j = rnd() % (i + 1); uint16_t t = v[i]; v[i] = v[j]; v[j] = t; }
}

static void start(uint32_t *buf, uint32_t base)
{
	memset(&g, 0, sizeof g);
	g.buf = buf;
	g.base = base;
	s_rnd = 20261224u;
}
static void at(uint32_t pos) { g.pos = pos; }
/* x: how often the word is executed in one pass */
static void w(uint32_t v, uint32_t x)
{
	g.buf[g.pos >> 2] = v;
	if (x) g.line[g.pos >> 9] |= (uint8_t)(1u << (g.pos >> 6 & 7));
	g.pos += 4;
	g.n += x;
	if (g.pos > g.end) g.end = g.pos;
}
static uint32_t addr(uint32_t pos) { return g.base + pos; }
static uint32_t J(uint32_t pos) { return 2u << 26 | (addr(pos) >> 2 & 0x3FFFFFFu); }
static uint32_t JAL(uint32_t pos) { return 3u << 26 | (addr(pos) >> 2 & 0x3FFFFFFu); }
static uint32_t BNE(int s, int t, uint32_t target) { return I(5, s, t, (int32_t)(target - g.pos - 4) >> 2); }
static uint32_t BEQ(int s, int t, uint32_t target) { return I(4, s, t, (int32_t)(target - g.pos - 4) >> 2); }

/* One unit = 8 instructions (32 bytes): 2 memory accesses in 256 bytes of data that stay in L1, 6 ALU. It adds its own
   number to v0, so a block that is skipped or run twice changes the result. */
static void unit(uint32_t id, uint32_t x)
{
	uint32_t k = (id * 37u & 0x3FFu) + 1u, o = id * 12u & 0xFCu;
	w(LW(T0, o, A0), x);
	w(ADDIU(V0, V0, k), x);
	w(ADDU(T1, T1, T0), x);
	w(R(0, 0, T1, T2, 3), x);                     /* sll t2, t1, 3 */
	w(R(38, T2, T0, T3, 0), x);                   /* xor t3, t2, t0 */
	if (id & 1) w(SW(T3, o ^ 0x40u, A0), x); else w(LBU(T4, o ^ 0x80u, A0), x);
	w(I(12, T3, T5, 0xFF), x);                    /* andi t5, t3, 0xff */
	w(ADDU(T6, T4, T5), x);
	g.sum += k * x;
}
/* the first n instructions of a unit; n = 4, or units of 8 */
static void part(uint32_t id, uint32_t n, uint32_t x)
{
	if (n >= 8) { for (uint32_t i = 0; i < n / 8; i++) unit(id + i, x); return; }
	uint32_t p = g.pos, n0 = g.n;
	unit(id, x);
	g.pos = p + 4 * n;
	g.n = n0 + n * x;
	if (g.end == p + 32) g.end = g.pos;
}

/* driver: v0 = 0; do { call entry; } while (--passes). Fills c->entry, fixed. */
static void driver(uint32_t pos, uint32_t entry, Case *c)
{
	at(pos);
	c->entry = addr(pos);
	w(MOVE(A3, RA), 0);
	w(MOVE(V0, 0), 0);
	uint32_t loop = g.pos;
	w(JAL(entry), 1);
	w(NOP, 1);
	w(ADDIU(A1, A1, -1), 1);
	w(BNE(A1, 0, loop), 1);
	w(NOP, 1);
	w(JR(A3), 0);
	w(NOP, 0);
	c->fixed = 4;
}

/* The same for code that ends with a slot of a chain (bytes): the loop itself sits in the unused end of the last
   function's last line, so the driver adds no cache line to the pass. */
static void driver_in(uint32_t bytes, uint32_t entry, Case *c)
{
	uint32_t loop = bytes - 24u;
	at(loop);
	w(JAL(entry), 1);
	w(NOP, 1);
	w(ADDIU(A1, A1, -1), 1);
	w(BNE(A1, 0, loop), 1);
	w(NOP, 1);
	w(NOP, 0);
	w(JR(A3), 0);
	w(NOP, 0);
	c->entry = addr(g.pos);
	w(MOVE(A3, RA), 0);
	w(MOVE(V0, 0), 0);
	w(J(loop), 0);
	w(NOP, 0);
	c->fixed = 7;
}

static void finish(Case *c, uint32_t bytes)
{
	c->per_pass = g.n;
	c->sum = g.sum;
	c->bytes = bytes;
	c->end = g.end;
	uint32_t l = 0;
	for (uint32_t i = 0; i < sizeof g.line; i++) for (uint32_t v = g.line[i]; v; v &= v - 1) l++;
	c->touched = 64 * l;
	uint32_t p = 200000u / g.n;
	c->passes = p < 1 ? 1 : p;
}

static uint16_t s_ord[8192];
#define FN 512u                              /* bytes of a plain function: 15 units, a jump to the next one, padding */

/* n functions of FN bytes at stride `step`, run in the order s_ord; loops: how often each body runs per visit */
static void chain(uint32_t n, uint32_t step, uint32_t loops)
{
	for (uint32_t i = 0; i < n; i++) {
		uint32_t f = s_ord[i];
		at(f * step);
		uint32_t units = loops > 1 ? 14u : 15u;
		if (loops > 1) w(ADDIU(A2, 0, loops), 1);
		uint32_t top = g.pos;
		for (uint32_t u = 0; u < units; u++) unit(f * 16u + u, loops);
		if (loops > 1) { w(ADDIU(A2, A2, -1), loops); w(BNE(A2, 0, top), loops); w(NOP, loops); }
		w(i + 1 < n ? J(s_ord[i + 1] * step) : JR(RA), 1);
		w(NOP, 1);
	}
}
static void order(uint32_t n, int random)
{
	for (uint32_t i = 0; i < n; i++) s_ord[i] = (uint16_t)i;
	if (random) shuffle(s_ord, n);
}

void walk_build(uint32_t bytes, uint32_t *buf, uint32_t base, Case *c)
{
	memset(c, 0, sizeof *c);
	c->group = "walk"; c->name = "seq"; c->p = bytes;
	start(buf, base);
	order(bytes / FN, 0);
	chain(bytes / FN, FN, 1);
	driver_in(bytes, 0, c);
	finish(c, bytes);
}

/* ---------------------------------------------------------------- the cases */
static const uint32_t KB[] = { 4, 8, 12, 14, 16, 18, 20, 24, 32, 48, 64, 128, 256, 512, 1024, 2048, 4096 };
#define NKB (sizeof KB / sizeof KB[0])
static const uint32_t RW[] = { 64, 512 }, RL[] = { 1, 2, 4, 8, 16 };
static const uint32_t CS[] = { 4096, 8192, 8192 + 512 };
static const uint32_t OW[] = { 8, 24, 96 }, OC[] = { 0, 0, 8, 16, 32 };
static const uint32_t IW[] = { 4, 12, 64 }, IL[] = { 4, 8, 16, 32 };
static const char *const LAY[] = { "random", "source", "source64", "hot", "phasehot", "phasehot64", "firstuse" };

enum { N_SIZE = 2 * NKB, N_REUSE = 10, N_CONF = 18, N_ALIGN = 4, N_OUT = 15, N_INL = 24, N_LAY = 7 };
int case_count(void) { return N_SIZE + N_REUSE + N_CONF + N_ALIGN + N_OUT + N_INL + N_LAY; }

/* cold paths: `units` executed units, each followed by a guard (branch + slot). cold = instructions of the cold block:
   inline: the guard is taken, over the cold block; cold = 0: outlined, the guard falls through, the block is elsewhere.
   taken: cold = 0 with a taken guard, which separates the cost of the taken branch from that of the code size */
static void outline(uint32_t kb, uint32_t cold, int taken, Case *c)
{
	uint32_t units = kb * 1024u / 40u;
	for (uint32_t u = 0; u < units; u++) {
		unit(u, 1);
		if (cold) {
			w(BEQ(0, 0, g.pos + 8 + 4 * cold), 1);
			w(NOP, 1);
			for (uint32_t k = 0; k < cold; k++) w(ADDIU(V0, V0, 1), 0);
		} else {
			w(taken ? BEQ(0, 0, g.pos + 8) : BNE(0, 0, g.pos + 8), 1);
			w(NOP, 1);
		}
	}
	w(JR(RA), 1);
	w(NOP, 1);
	uint32_t e = g.pos;
	driver((e + 63u) & ~63u, 0, c);
	finish(c, e);
}

/* n call sites, 16 instructions of the caller each, and a leaf of `leaf` instructions: called or inlined */
static void inlining(uint32_t kb, uint32_t leaf, int inl, Case *c)
{
	uint32_t sites = kb * 1024u / 64u, lf = 0, e;
	if (!inl) {
		part(5, leaf, sites);
		w(JR(RA), sites);
		w(NOP, sites);
		lf = (g.pos + 63u) & ~63u;
	}
	at(lf);
	w(MOVE(V1, RA), 1);
	for (uint32_t s = 0; s < sites; s++) {
		unit(2 * s, 1);
		if (inl) part(5, leaf, 1); else { w(JAL(0), 1); w(NOP, 1); }
		unit(2 * s + 1, 1);
	}
	w(JR(V1), 1);
	w(NOP, 1);
	e = g.pos;
	driver((e + 63u) & ~63u, lf, c);
	finish(c, e);
}

/* A "frame": 8 phases (subsystems) of 128 functions, 256 calls each, a few functions called often (weight 1 / rank),
   some never. 128-1024 bytes a function. The same calls for every layout; only the addresses differ. */
#define NF 1024u
static uint16_t s_call[TABLE_WORDS], s_cnt[NF], s_first[NF];
static uint8_t s_units[NF];
static uint32_t s_pos[NF];
static int before(uint32_t a, uint32_t b, int lay)
{
	if (lay == 4 || lay == 5) if (a / 128 != b / 128) return a / 128 < b / 128;
	if (lay == 6) return s_first[a] != s_first[b] ? s_first[a] < s_first[b] : a < b;
	return s_cnt[a] != s_cnt[b] ? s_cnt[a] > s_cnt[b] : a < b;
}
static void layout(int lay, uint32_t *table, Case *c)
{
	static uint16_t rank[128];
	uint32_t cum[128], tot;
	memset(s_cnt, 0, sizeof s_cnt);
	memset(s_first, 0xFF, sizeof s_first);
	for (uint32_t f = 0; f < NF; f++) s_units[f] = (uint8_t)(4u + rnd() % 28u);
	for (uint32_t p = 0; p < 8; p++) {
		for (uint32_t i = 0; i < 128; i++) rank[i] = (uint16_t)i;
		shuffle(rank, 128);
		tot = 0;
		for (uint32_t i = 0; i < 128; i++) cum[i] = tot += 65536u / (i + 1u);
		for (uint32_t k = 0; k < 256; k++) {
			uint32_t r = rnd() % tot, i = 0;
			while (cum[i] <= r) i++;
			uint32_t f = p * 128u + rank[i], t = p * 256u + k;
			s_call[t] = (uint16_t)f;
			s_cnt[f]++;
			if (s_first[f] == 0xFFFF) s_first[f] = (uint16_t)t;
		}
	}
	order(NF, lay == 0);
	if (lay >= 3)                                    /* insertion sort: a few hundred thousand steps, once a case */
		for (uint32_t i = 1; i < NF; i++) {
			uint16_t x = s_ord[i];
			uint32_t j = i;
			for (; j > 0 && before(x, s_ord[j - 1], lay); j--) s_ord[j] = s_ord[j - 1];
			s_ord[j] = x;
		}
	int align = lay == 2 || lay == 5;
	at(64);
	for (uint32_t i = 0; i < NF; i++) {
		uint32_t f = s_ord[i], n = s_cnt[f];
		if (align) at((g.pos + 63u) & ~63u);
		s_pos[f] = g.pos;
		for (uint32_t u = 0; u < s_units[f]; u++) unit(f * 32u + u, n);
		w(JR(RA), n);
		w(NOP, n);
		if (f & 1) w(NOP, 0);                        /* odd functions: 4 bytes more, so packed starts vary by a word */
	}
	uint32_t e = g.pos;
	for (uint32_t t = 0; t < TABLE_WORDS; t++) table[t] = addr(s_pos[s_call[t]]);
	at(0);
	c->entry = addr(0);
	w(MOVE(A3, RA), 0);
	w(MOVE(V0, 0), 0);
	w(MOVE(V1, A2), 1);                              /* loop: */
	w(ADDIU(T8, 0, TABLE_WORDS), 1);
	w(LW(T9, 0, V1), TABLE_WORDS);                   /* call: */
	w(ADDIU(V1, V1, 4), TABLE_WORDS);
	w(JALR(T9), TABLE_WORDS);
	w(ADDIU(T8, T8, -1), TABLE_WORDS);
	w(BNE(T8, 0, 16), TABLE_WORDS);
	w(NOP, TABLE_WORDS);
	w(ADDIU(A1, A1, -1), 1);
	w(BNE(A1, 0, 8), 1);
	w(NOP, 1);
	w(JR(A3), 0);
	w(NOP, 0);
	c->fixed = 4;
	finish(c, e);
}

void case_build(int i, uint32_t *buf, uint32_t base, uint32_t *table, Case *c)
{
	memset(c, 0, sizeof *c);
	start(buf, base);
	if (i < (int)N_SIZE) {
		uint32_t b = KB[i / 2] * 1024u;
		c->group = "size"; c->name = i & 1 ? "random" : "seq"; c->p = KB[i / 2];
		order(b / FN, i & 1);
		uint32_t first = s_ord[0];
		chain(b / FN, FN, 1);
		driver_in(b, first * FN, c);
		finish(c, b);
		return;
	}
	i -= N_SIZE;
	if (i < N_REUSE) {
		c->group = "reuse"; c->name = "loops"; c->p = RW[i / 5]; c->q = RL[i % 5];
		uint32_t b = c->p * 1024u;
		order(b / FN, 0);
		chain(b / FN, FN, c->q);
		driver_in(b, 0, c);
		finish(c, b);
		return;
	}
	i -= N_REUSE;
	if (i < N_CONF) {                                /* q functions, p bytes apart, run in turn */
		c->group = "conflict"; c->name = "stride"; c->p = CS[i / 6]; c->q = (uint32_t)i % 6u + 1u;
		order(c->q, 0);
		chain(c->q, c->p, 1);
		driver(60928, 0, c);                           /* cache set 56: used by none of the functions, for every stride */
		finish(c, c->q * FN);
		return;
	}
	i -= N_CONF;
	if (i < N_ALIGN) {                               /* a 24-instruction loop starting p bytes after a line start */
		c->group = "align"; c->name = "loop"; c->p = 16u * (uint32_t)i;
		at(60u + c->p);
		w(ADDIU(A2, 0, 1000), 1);
		uint32_t top = g.pos;
		for (uint32_t u = 0; u < 3; u++) unit(u, 1000);
		w(ADDIU(A2, A2, -1), 1000);
		w(BNE(A2, 0, top), 1000);
		w(NOP, 1000);
		w(JR(RA), 1);
		w(NOP, 1);
		driver(512, 60u + c->p, c);
		finish(c, 116);
		return;
	}
	i -= N_ALIGN;
	if (i < N_OUT) {
		c->group = "coldpath"; c->p = OW[i / 5]; c->q = OC[i % 5]; c->name = c->q ? "inline" : i % 5 ? "taken" : "outlined";
		outline(c->p, c->q, i % 5 == 1, c);
		return;
	}
	i -= N_OUT;
	if (i < N_INL) {
		c->group = "leaf"; c->name = i & 1 ? "inlined" : "called"; c->p = IW[i / 8]; c->q = IL[i / 2 % 4];
		inlining(c->p, c->q, i & 1, c);
		return;
	}
	i -= N_INL;
	c->group = "layout"; c->name = LAY[i];
	layout(i, table, c);
}
