/* VUBENCH: the core of a typical VU1 program as the CPU would run it: transform by a 4x4 matrix, divide by w, screen
   coordinates as 16-bit integers with 4 fraction bits - against copying the positions for the GE to transform. No clipping. */
#include "psb.h"
#include "vubench.h"

PSB_NOIPA void vu1_scalar(const float *v, const float *m, int16_t *out, uint32_t n)
{
	do {
		float x = v[0], y = v[1], z = v[2], w = v[3], r[4];
		for (int k = 0; k < 4; k++) r[k] = m[k] * x + m[4 + k] * y + m[8 + k] * z + m[12 + k] * w;
		float q = 1.0f / r[3];
		out[0] = (int16_t)(int32_t)(r[0] * q * 16.0f);
		out[1] = (int16_t)(int32_t)(r[1] * q * 16.0f);
		out[2] = (int16_t)(int32_t)(r[2] * q);
		out[3] = 0;
		v += 4;
		out += 4;
	} while (--n);
}

PSB_NOIPA void vu1_vfpu(const float *v, const float *m, int16_t *out, uint32_t n)
{
	/* scale x and y by 16; vf2iz.q keeps 16 fraction bits, vi2s.q takes the upper halves */
	static const float sc[4] PSB_ALIGN64 = { 16.0f, 16.0f, 1.0f, 0.0f };
	__asm__ volatile("lv.q C100, 0(%0)\n lv.q C110, 16(%0)\n lv.q C120, 32(%0)\n lv.q C130, 48(%0)\n lv.q C300, 0(%1)\n"
	                 : : "r"(m), "r"(sc) : "memory");
	do {
		__asm__ volatile("lv.q C000, 0(%0)\n vtfm4.q C200, E100, C000\n vrcp.s S210, S203\n vscl.q C200, C200, S210\n"
		                 "vmul.q C200, C200, C300\n vf2iz.q C200, C200, 16\n vi2s.q C010, C200\n sv.s S010, 0(%1)\n sv.s S011, 4(%1)\n"
		                 : : "r"(v), "r"(out) : "memory");
		v += 4;
		out += 4;
	} while (--n);
}

PSB_NOIPA void vu1_copy(const float *v, const float *m, int16_t *out, uint32_t n)
{
	typedef uint32_t ua __attribute__((may_alias));
	const ua *s = (const ua *)v;
	ua *d = (ua *)out;
	(void)m;
	do {
		uint32_t a = s[0], b = s[1], c = s[2];
		d[0] = a;
		d[1] = b;
		d[2] = c;
		s += 4;
		d += 3;
	} while (--n);
}
