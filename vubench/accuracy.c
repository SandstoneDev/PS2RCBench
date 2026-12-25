/*
 * VUBENCH: how often a VFPU instruction gives the bits of the VU0 model PS2RC uses (operands clamped, round toward zero,
 * denormals flushed, results never above FMAX; computed here on the FPU in that mode).
 *   same     bit-identical            value    equal as numbers (+0 = -0)
 *   one      1 ulp away               max      largest distance in ulp, among finite results
 *   nearest  bit-identical to the FPU in round-to-nearest mode
 *   special  the VFPU result is an infinity or a NaN, which the VU never produces (not in `max`)
 * clamp = 1: vmin / vmax with +-FMAX on every operand and on the result.
 */
#include "psb.h"
#include "vubench.h"
#define N 1024
const char *const ACC_OP[] = { "add", "mul", "madd", "dot3", "matvec row", "div", "sqrt" };
const char *const ACC_CLASS[] = { "ordinary", "any exponent", "one denormal", "one exponent 255" };
const int ACC_NOP = 7, ACC_NCLASS = 4;
typedef struct { uint32_t w[12]; } In;                    /* a 0-3, b 4-7, c 8-11 */
static In s_in[N] PSB_ALIGN64;
static uint32_t s_ref[N] PSB_ALIGN64, s_near[N] PSB_ALIGN64, s_vfpu[N] PSB_ALIGN64;
static const uint32_t s_fmax[4] PSB_ALIGN64 = { 0x7F7FFFFF, 0x7F7FFFFF, 0x7F7FFFFF, 0x7F7FFFFF };

static uint32_t s_rnd;
static uint32_t rnd(void) { s_rnd ^= s_rnd << 13; s_rnd ^= s_rnd >> 17; s_rnd ^= s_rnd << 5; return s_rnd; }
static uint32_t number(int cls)
{
	uint32_t r = rnd(), e = cls == 0 ? 119 + rnd() % 17 : 1 + rnd() % 254;
	return (r & 0x807FFFFFu) | e << 23;
}
static float fl(uint32_t x) { union { uint32_t u; float f; } v = { x }; return v.f; }
static uint32_t bi(float x) { union { float f; uint32_t u; } v = { x }; return v.u; }
static uint32_t clamp(uint32_t x)
{
	uint32_t e = x & 0x7F800000u;
	return e == 0 ? x & 0x80000000u : e == 0x7F800000u ? (x & 0x80000000u) | 0x7F7FFFFFu : x;
}
static void fcr(uint32_t v) { __asm__ volatile("ctc1 %0, $31\n nop\n" : : "r"(v)); }

static PSB_NOIPA void scalar(int op, uint32_t *out)
{
	for (int i = 0; i < N; i++) {
		float a[4], b[4], c[4], r;
		for (int k = 0; k < 4; k++) { a[k] = fl(clamp(s_in[i].w[k])); b[k] = fl(clamp(s_in[i].w[4 + k])); c[k] = fl(clamp(s_in[i].w[8 + k])); }
		switch (op) {
		case 0: r = a[0] + b[0]; break;
		case 1: r = a[0] * b[0]; break;
		case 2: r = a[0] * b[0]; r = c[0] + r; break;
		case 3: r = a[0] * b[0]; r = r + a[1] * b[1]; r = r + a[2] * b[2]; break;
		case 4: r = a[0] * b[0]; r = r + a[1] * b[1]; r = r + a[2] * b[2]; r = r + a[3] * b[3]; break;
		case 5: r = a[0] / b[0]; break;
		default: r = __builtin_sqrtf(fl(bi(a[0]) & 0x7FFFFFFFu)); break;
		}
		out[i] = clamp(bi(r));
	}
}

#define VOP(body) for (int i = 0; i < N; i++) __asm__ volatile( \
	"lv.q C000, 0(%0)\n lv.q C010, 16(%0)\n lv.q C020, 32(%0)\n" CLIN body "\n" CLOUT "sv.s S030, 0(%1)\n" : : "r"(s_in[i].w), "r"(&s_vfpu[i]) : "memory")
#define SW switch (op) { \
	case 0: VOP("vadd.s S030, S000, S010"); break; \
	case 1: VOP("vmul.s S030, S000, S010"); break; \
	case 2: VOP("vmul.s S031, S000, S010\n vadd.s S030, S020, S031"); break; \
	case 3: VOP("vdot.t S030, C000, C010"); break; \
	case 4: VOP("vdot.q S030, C000, C010"); break; \
	case 5: VOP("vdiv.s S030, S000, S010"); break; \
	default: VOP("vsqrt.s S030, S000[|x|]"); break; }
static PSB_NOIPA void vfpu(int op, int cl)
{
	__asm__ volatile("lv.q C700, 0(%0)\n vneg.q C710, C700\n" : : "r"(s_fmax) : "memory");
	if (cl) {
#define CLIN "vmin.q C000, C000, C700\n vmax.q C000, C000, C710\n vmin.q C010, C010, C700\n vmax.q C010, C010, C710\n" \
	"vmin.q C020, C020, C700\n vmax.q C020, C020, C710\n"
#define CLOUT "vmin.s S030, S030, S700\n vmax.s S030, S030, S710\n"
		SW
#undef CLIN
#undef CLOUT
	} else {
#define CLIN
#define CLOUT
		SW
	}
}

static int32_t ord(uint32_t x) { return x >> 31 ? -(int32_t)(x & 0x7FFFFFFFu) : (int32_t)x; }

void accuracy(int op, int cls, int cl, Acc *a)
{
	Acc r = { N, 0, 0, 0, 0, 0, 0 };
	s_rnd = 0x20261224u + (uint32_t)(op * 16 + cls);
	for (int i = 0; i < N; i++) {
		for (int k = 0; k < 12; k++) s_in[i].w[k] = number(cls >= 2 ? 0 : cls);
		if (cls == 2) s_in[i].w[i & 1 && op != 6 ? 4 : 0] &= 0x807FFFFFu;
		if (cls == 3) s_in[i].w[i & 1 && op != 6 ? 4 : 0] |= 0x7F800000u;
		if (cls == 3 && i & 2) s_in[i].w[i & 1 && op != 6 ? 4 : 0] &= 0xFF800000u;       /* infinity, else a NaN pattern */
	}
	fcr(0x01000000u);
	scalar(op, s_near);
	fcr(0x01000001u);
	scalar(op, s_ref);
	vfpu(op, cl);
	for (int i = 0; i < N; i++) {
		uint32_t v = s_vfpu[i], w = s_ref[i];
		r.nearest += v == s_near[i];
		r.same += v == w;
		if ((v & 0x7F800000u) == 0x7F800000u) { r.special++; continue; }
		int64_t d = (int64_t)ord(v) - ord(w);
		uint32_t u = (uint32_t)(d < 0 ? -d : d);
		r.value += u == 0;
		r.one += u == 1;
		if (u > r.max) r.max = u;
	}
	*a = r;
}
