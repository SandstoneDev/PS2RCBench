/* SNDBENCH: a renderer that works voice by voice in three steps - decode what the chunk needs, resample, add - instead of
   testing for the end of a block after every sample. mx_render gives the engine's samples bit for bit; mx_render_vfpu does
   the arithmetic in floats (its error is measured). Only voices with constant volumes and envelope, and looped sounds. */
#include "psb.h"
#include "snd.h"
#define K PSB_NOIPA __attribute__((aligned(64)))
#define MASK (SPU2_RAM_SIZE - 1u)
static const int16_t F[5][2] = { { 0, 0 }, { 60, 0 }, { 115, -52 }, { 98, -55 }, { 122, -60 } };

static inline int32_t sat16(int32_t x)
{
	__asm__("max %0, %0, %1\n\tmin %0, %0, %2" : "+r"(x) : "r"(-32768), "r"(32767));
	return x;
}
K void mx_adpcm(const uint8_t *src, int16_t *dst, int32_t *h1, int32_t *h2)
{
	uint32_t sh = src[0] & 15, fl = src[0] >> 4;
	if (sh > 12) sh = 9;
	if (fl > 4) fl = 0;
	sh += 16;
	const int32_t f0 = F[fl][0], f1 = F[fl][1];
	int32_t a = *h1, b = *h2;
	const uint8_t *e = src + 16;
	src += 2;
	if (!fl) {
		do {
			uint32_t w = *src++;
			b = (int32_t)(w << 28) >> sh;
			a = (int32_t)(w >> 4 << 28) >> sh;
			dst[0] = (int16_t)b;
			dst[1] = (int16_t)a;
			dst += 2;
		} while (src != e);
	} else {
		do {
			uint32_t w = *src++;
			b = sat16(((int32_t)(w << 28) >> sh) + ((a * f0 + b * f1 + 32) >> 6));
			dst[0] = (int16_t)b;
			a = sat16(((int32_t)(w >> 4 << 28) >> sh) + ((b * f0 + a * f1 + 32) >> 6));
			dst[1] = (int16_t)a;
			dst += 2;
		} while (src != e);
	}
	*h1 = a;
	*h2 = b;
}

/* four samples at once: y = T x + U0 old + U1 older; row i of T is in column i, for vtfm4 */
static struct { float t[4][4], u0[4], u1[4]; } s_t[5] PSB_ALIGN64;
static float s_scale[16];
void mx_tables(void)
{
	for (int f = 0; f < 5; f++) {
		float a = F[f][0] / 64.0f, b = F[f][1] / 64.0f, h[5];
		h[0] = 1;
		h[1] = a;
		for (int i = 2; i < 5; i++) h[i] = a * h[i - 1] + b * h[i - 2];
		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 4; j++) s_t[f].t[i][j] = j <= i ? h[i - j] : 0;
			s_t[f].u0[i] = h[i + 1];
			s_t[f].u1[i] = h[i] * b;
		}
	}
	for (int i = 0; i < 16; i++) s_scale[i] = 1.0f / (float)(1 << (i > 12 ? 9 : i));
}
K void mx_adpcm_vfpu(const uint8_t *src, float *dst, float *hist)
{
	uint32_t fl = src[0] >> 4, w, t, k;
	const float *m = s_t[fl > 4 ? 0 : fl].t[0], *sc = &s_scale[src[0] & 15];
	__asm__ volatile(
		".set push\n .set noreorder\n"
		"lv.q C000, 0(%5)\n lv.q C010, 16(%5)\n lv.q C020, 32(%5)\n lv.q C030, 48(%5)\n lv.q C100, 64(%5)\n lv.q C110, 80(%5)\n"
		"lv.s S200, 0(%6)\n lv.s S122, 0(%7)\n lv.s S123, 4(%7)\n li %4, 7\n"
		"1: lhu %2, 2(%0)\n addiu %0, %0, 2\n addiu %4, %4, -1\n"
		"sll %3, %2, 8\n or %2, %2, %3\n and %2, %2, %8\n sll %3, %2, 4\n or %2, %2, %3\n and %2, %2, %9\n sll %2, %2, 4\n"
		"mtv %2, S130\n vc2i.s C130, S130\n vi2f.q C130, C130, 16\n vscl.q C130, C130, S200\n vtfm4.q C210, M000, C130\n"
		"vscl.q C130, C100, S123\n vadd.q C210, C210, C130\n vscl.q C130, C110, S122\n vadd.q C120, C210, C130\n"
		"sv.q C120, 0(%1)\n bnez %4, 1b\n addiu %1, %1, 16\n"
		"sv.s S122, 0(%7)\n sv.s S123, 4(%7)\n .set pop"
		: "+r"(src), "+r"(dst), "=&r"(w), "=&r"(t), "=&r"(k) : "r"(m), "r"(sc), "r"(hist), "r"(0x00FF00FF), "r"(0x0F0F0F0F) : "memory");
}

/* the block the hardware would go to; the engine's enter_block / end_of_block */
static inline uint32_t next_block(Spu2 *s, Spu2Voice *v, uint32_t vi)
{
	uint32_t a = v->blk + 16;
	if (v->flags & 1) { s->endx |= 1ull << vi; a = v->lsa; }
	a &= MASK & ~15u;
	v->blk = a;
	v->flags = s->ram[a + 1];
	if ((v->flags & 4) && !v->lsa_written) v->lsa = a;
	if (s->irq_enable && (s->irqa & ~15u) == a) { s->irq_latched = 1; s->irq_enable = 0; }
	return a;
}
static void env_run(Spu2Voice *v, uint32_t n)              /* fast_env_cinc + env_counter_advance */
{
	uint32_t sh = v->adsr2 >> 8 & 31, inc = 0x8000u >> (sh > 11 ? sh - 11 : 0), c = v->env_counter, k, p;
	if (v->adsr2 >> 15) inc >>= 2;
	if (!inc) inc = 1;
	k = (0x8000u - c + inc - 1) / inc;
	if (n < k) { v->env_counter = c + n * inc; return; }
	p = (0x8000u + inc - 1) / inc;
	v->env_counter = (n - k) % p * inc;
}
/* a stopped voice: its position still runs, as spu2_lite's skip */
static void idle(Spu2 *s, Spu2Voice *v, uint32_t vi, uint32_t n)
{
	uint32_t total = v->counter + (v->pitch > 0x3FFF ? 0x3FFF : v->pitch) * n;
	v->counter = total & 0xFFF;
	for (n = total >> 12; n;) {
		uint32_t k = 28u - v->idx;
		if (k > n) k = n;
		v->idx = (uint8_t)(v->idx + k);
		n -= k;
		if (v->idx >= 28) { next_block(s, v, vi); v->idx = 0; }
		if (v->flags == 7 && v->lsa == v->blk) break;       /* the silent block that loops on itself */
	}
	v->s_prev = v->s_cur = 0;
}
#define MOVE(T, d, s, n) do { const T *s_ = (s); T *d_ = (d); for (uint32_t q_ = (n); q_; q_--) *d_++ = *s_++; } while (0)

static int32_t s_acc[2][2][256] PSB_ALIGN64;
static K void resample(const int16_t *b, int32_t *al, int32_t *ar, uint32_t n, uint32_t pos, uint32_t pitch, int32_t gl, int32_t gr)
{
	do {
		const int16_t *p = b + (pos >> 12);
		int32_t a = p[0], o = a + (((p[1] - a) * (int32_t)(pos & 0xFFF)) >> 12);
		o = (o * 0x7FFF) >> 15;
		*al++ += (o * gl) >> 15;
		*ar++ += (o * gr) >> 15;
		pos += pitch;
	} while (--n);
}
K void mx_render(Spu2 *s, int16_t *out, uint32_t n)
{
	static int16_t buf[2 + 28 + 4 * 256 + 28] PSB_ALIGN64;
	for (int c = 0; c < 2; c++) for (int h = 0; h < 2; h++) for (uint32_t i = 0; i < n; i++) s_acc[c][h][i] = 0;
	for (uint32_t vi = 0; vi < SPU2_VOICES; vi++) {
		Spu2Voice *v = &s->v[vi];
		if (v->phase >= SPU2_ENV_STOPPED) { idle(s, v, vi, n); continue; }
		uint32_t pitch = v->pitch > 0x3FFF ? 0x3FFF : v->pitch, end = v->counter + pitch * n, adv = end >> 12;
		uint32_t have = 28u - v->idx;
		buf[0] = (int16_t)v->s_prev;
		buf[1] = (int16_t)v->s_cur;
		if (adv < have) {
			MOVE(int16_t, buf + 2, v->dec + v->idx, adv);
			v->idx = (uint8_t)(v->idx + adv);
		} else {
			int16_t *q = buf + 2;
			MOVE(int16_t, q, v->dec + v->idx, have);
			q += have;
			for (uint32_t left = adv - have;; left -= 28) {
				mx_adpcm(s->ram + next_block(s, v, vi), q, &v->h1, &v->h2);
				if (left < 28) { v->idx = (uint8_t)left; break; }
				q += 28;
			}
			MOVE(int16_t, v->dec, q, 28);
		}
		if (v->vl.value | v->vr.value)
			resample(buf, s_acc[vi / 24][0], s_acc[vi / 24][1], n, v->counter, pitch, v->vl.value, v->vr.value);
		v->s_prev = buf[adv];
		v->s_cur = buf[adv + 1];
		v->counter = end & 0xFFF;
		env_run(v, n);
	}
	const int32_t mv = s->mvol;
	for (uint32_t i = 0; i < n; i++, out += 2) {
		int32_t l = sat16(sat16(s_acc[0][0][i]) + sat16(s_acc[1][0][i])), r = sat16(sat16(s_acc[0][1][i]) + sat16(s_acc[1][1][i]));
		out[0] = (int16_t)((l * mv) >> 15);
		out[1] = (int16_t)((r * mv) >> 15);
	}
}

/* ---- floats. The two cores are added without clamping each first */
static float s_facc[2][256] PSB_ALIGN64;
static K void resample_vfpu(const float *b, float *al, float *ar, uint32_t n, uint32_t pos, uint32_t pitch, const float *par)
{
	uint32_t t;
	/* par: 4 start positions / 4096, step of four, gain left, right */
#define TICK(k) "srl %5, %3, 12\n sll %5, %5, 2\n addu %5, %5, %6\n lv.s S00" #k ", 0(%5)\n lv.s S01" #k ", 4(%5)\n addu %3, %3, %4\n"
	__asm__ volatile(
		".set push\n .set noreorder\n lv.q C100, 0(%7)\n lv.s S200, 16(%7)\n lv.s S201, 20(%7)\n lv.s S202, 24(%7)\n vone.q C110\n vscl.q C110, C110, S200\n"
		"1:" TICK(0) TICK(1) TICK(2) TICK(3)
		"vf2id.q C020, C100, 0\n vi2f.q C020, C020, 0\n vsub.q C020, C100, C020\n vsub.q C010, C010, C000\n vmul.q C010, C010, C020\n"
		"vadd.q C000, C000, C010\n lv.q C030, 0(%0)\n lv.q C120, 0(%1)\n vscl.q C010, C000, S201\n vscl.q C020, C000, S202\n"
		"vadd.q C030, C030, C010\n vadd.q C120, C120, C020\n vadd.q C100, C100, C110\n sv.q C030, 0(%0)\n sv.q C120, 0(%1)\n"
		"addiu %2, %2, -4\n addiu %0, %0, 16\n bgtz %2, 1b\n addiu %1, %1, 16\n .set pop"
		: "+r"(al), "+r"(ar), "+r"(n), "+r"(pos), "+r"(pitch), "=&r"(t) : "r"(b), "r"(par) : "memory");
}
K void mx_render_vfpu(Spu2 *s, FVoice *f, int16_t *out, uint32_t n)
{
	static float room[4 + 2 + 28 + 4 * 256 + 28 + 4] PSB_ALIGN64;
	static float par[8] PSB_ALIGN64;
	float *z = s_facc[0];
	__asm__ volatile("vzero.q C000");
	for (uint32_t i = 0; i < 2 * 256; i += 4) __asm__ volatile("sv.q C000, 0(%0)" : : "r"(z + i) : "memory");
	for (uint32_t vi = 0; vi < SPU2_VOICES; vi++) {
		Spu2Voice *v = &s->v[vi];
		FVoice *g = &f[vi];
		if (v->phase >= SPU2_ENV_STOPPED) { idle(s, v, vi, n); continue; }
		uint32_t pitch = v->pitch > 0x3FFF ? 0x3FFF : v->pitch, end = v->counter + pitch * n, adv = end >> 12;
		uint32_t have = 28u - v->idx;
		/* the first new block has to start on 16 bytes */
		float *buf = room + ((4 - ((2 + have) & 3)) & 3), *q = buf + 2;
		((uint32_t *)(void *)buf)[0] = (uint32_t)v->s_prev;        /* bits of floats: see mx_fvoices */
		((uint32_t *)(void *)buf)[1] = (uint32_t)v->s_cur;
		if (adv < have) {
			MOVE(uint32_t, (uint32_t *)(void *)q, (const uint32_t *)(const void *)(g->dec + v->idx), adv);
			v->idx = (uint8_t)(v->idx + adv);
		} else {
			MOVE(uint32_t, (uint32_t *)(void *)q, (const uint32_t *)(const void *)(g->dec + v->idx), have);
			q += have;
			for (uint32_t left = adv - have;; left -= 28) {
				mx_adpcm_vfpu(s->ram + next_block(s, v, vi), q, &g->older);
				if (left < 28) { v->idx = (uint8_t)left; break; }
				q += 28;
			}
			MOVE(uint32_t, (uint32_t *)(void *)g->dec, (const uint32_t *)(const void *)q, 28);
		}
		if (v->vl.value | v->vr.value) {
			const float u = 1.0f / 4096;
			for (uint32_t i = 0; i < 4; i++) par[i] = (float)(int32_t)(v->counter + i * pitch) * u;
			par[4] = (float)(int32_t)(4 * pitch) * u;
			par[5] = (float)v->vl.value * (0.999969482421875f / 32768);
			par[6] = (float)v->vr.value * (0.999969482421875f / 32768);
			resample_vfpu(buf, s_facc[0], s_facc[1], n, v->counter, pitch, par);
		}
		v->s_prev = (int32_t)((uint32_t *)(void *)buf)[adv];
		v->s_cur = (int32_t)((uint32_t *)(void *)buf)[adv + 1];
		v->counter = end & 0xFFF;
		env_run(v, n);
	}
	par[7] = (float)s->mvol / 32768;
	__asm__ volatile("lv.s S200, 28(%0)" : : "r"(par) : "memory");
	uint32_t *o = (uint32_t *)(void *)out;                     /* 4-byte aligned */
	for (uint32_t i = 0; i < n; i += 4, o += 4) {
		uint32_t a, b, c, d;
		/* times 65536 with saturation, then the high halves: S020 = L0 L1, S021 = L2 L3, S022 = R0 R1, S023 = R2 R3 */
		__asm__ volatile("lv.q C000, 0(%4)\n lv.q C010, 0(%5)\n vscl.q C000, C000, S200\n vscl.q C010, C010, S200\n"
		                 "vf2in.q C000, C000, 16\n vf2in.q C010, C010, 16\n vi2s.q C020, C000\n vi2s.q C022, C010\n"
		                 "mfv %0, S020\n mfv %1, S021\n mfv %2, S022\n mfv %3, S023"
		                 : "=r"(a), "=r"(b), "=r"(c), "=r"(d) : "r"(s_facc[0] + i), "r"(s_facc[1] + i));
		o[0] = (a & 0xFFFF) | c << 16;
		o[1] = a >> 16 | (c & 0xFFFF0000u);
		o[2] = (b & 0xFFFF) | d << 16;
		o[3] = b >> 16 | (d & 0xFFFF0000u);
	}
}
/* takes over the engine's voices; from here on s_prev and s_cur of these voices hold the bits of floats */
void mx_fvoices(const Spu2 *s, FVoice *f)
{
	for (int i = 0; i < SPU2_VOICES; i++) {
		Spu2Voice *v = (Spu2Voice *)&s->v[i];
		union { float f; int32_t i; } a, b;
		for (int k = 0; k < 28; k++) f[i].dec[k] = v->dec[k];
		f[i].old = (float)v->h1;
		f[i].older = (float)v->h2;
		a.f = (float)v->s_prev;
		b.f = (float)v->s_cur;
		v->s_prev = a.i;
		v->s_cur = b.i;
	}
}
