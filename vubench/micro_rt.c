/* VUBENCH: what a VCALLMS can run: PS2RC's translated program (gen/micro_*.c), a small interpreter, a hand-written VFPU
   version. The interpreter is written for this bench: decodes every instruction, runs upper then lower, ignores the
   pipeline timing (the program does not depend on it) and the flags, so it is a lower bound for a real one. */
#include "psb.h"
#include "r5900_rt.h"
#include "vubench.h"

void rt_vu0_callms(R5900Ctx *c, uint32_t pc, uint32_t addr) { rt_vu0_callms_hook(c, pc, addr); }

int vum_mem(R5900Ctx *c, uint32_t addr);
int vum_loc(R5900Ctx *c, uint32_t addr);
void hook_mem(R5900Ctx *c, uint32_t pc, uint32_t addr) { (void)pc; if (vum_mem(c, addr)) tb_fatal = addr | 1u; }
void hook_loc(R5900Ctx *c, uint32_t pc, uint32_t addr) { (void)pc; if (vum_loc(c, addr)) tb_fatal = addr | 1u; }

static float opnd(uint32_t x) { return u2f(vu0_clamp(x)); }

PSB_NOIPA void hook_interp(R5900Ctx *c, uint32_t pc, uint32_t addr)
{
	const uint32_t *code = vu_micro_mem + addr / 4;
	R5900Reg128 *vf = c->vu0.vf;
	int end = 0;
	(void)pc;
	vf[0].d[0] = 0;
	vf[0].d[1] = 0x3F80000000000000ull;
	for (;; code += 2) {
		uint32_t lo = code[0], up = code[1], fn = up & 63;
		uint32_t dest = up >> 21 & 15, ft = up >> 16 & 31, fs = up >> 11 & 31, fd = up >> 6 & 31, op, t[4];
		int acc = 0;
		if (fn >= 60) { fn = fd << 2 | (up & 3); acc = 1; }
		if (!acc || fn != 47) {
			if (fn < 28) {                                          /* broadcast */
				op = fn >> 2;
				t[0] = t[1] = t[2] = t[3] = vf[ft].w[fn & 3];
			} else if (fn >= 40) {
				op = fn == 40 ? 0 : fn == 41 ? 2 : fn == 42 ? 6 : fn == 44 ? 1 : fn == 45 ? 3 : 99;
				for (int i = 0; i < 4; i++) t[i] = vf[ft].w[i];
			} else {
				op = fn == 28 || fn == 30 ? 6 : fn == 32 || fn == 34 ? 0 : fn == 33 || fn == 35 ? 2 : fn == 36 || fn == 38 ? 1 : 99;
				t[0] = t[1] = t[2] = t[3] = c->vu0.vi[fn == 30 || (fn & 2 && fn != 30) ? 21 : 22];
			}
			uint32_t *d = acc ? c->vu0.acc.w : vf[fd].w, r[4];
			for (int i = 0; i < 4; i++) {
				if (!(dest & (8u >> i))) continue;
				float x = opnd(vf[fs].w[i]), y = opnd(t[i]);
				switch (op) {
				case 0: x = x + y; break;
				case 1: x = x - y; break;
				case 2: y = x * y; x = opnd(c->vu0.acc.w[i]) + y; break;
				case 3: y = x * y; x = opnd(c->vu0.acc.w[i]) - y; break;
				case 6: x = x * y; break;
				default: tb_fatal = up | 1u; return;
				}
				r[i] = vu0_clamp(f2u(x));
			}
			if (acc || fd) for (int i = 0; i < 4; i++) if (dest & (8u >> i)) d[i] = r[i];
		}
		if (up >> 31) c->vu0.vi[21] = lo;
		else if (lo != 0x8000033Cu) {
			uint32_t lfs = lo >> 11 & 31, lft = lo >> 16 & 31;
			switch ((lo >> 6 & 31) << 2 | (lo & 3)) {
			case 48: if (lft) for (int i = 0; i < 4; i++) if (lo >> 21 & (8u >> i)) vf[lft].w[i] = vf[lfs].w[i]; break;
			case 56: {
				float s = opnd(vf[lfs].w[lo >> 21 & 3]), q = opnd(vf[lft].w[lo >> 23 & 3]);
				c->vu0.vi[22] = (f2u(q) & 0x7FFFFFFFu) ? f2u(s / q) : ((f2u(s) ^ f2u(q)) & 0x80000000u) | 0x7F7FFFFFu;
				break;
			}
			case 57: c->vu0.vi[22] = f2u(__builtin_sqrtf(opnd(vf[lft].w[lo >> 23 & 3] & 0x7FFFFFFFu))); break;
			case 59: break;
			default: tb_fatal = lo | 1u; return;
			}
		}
		if (end) return;
		end = up >> 30 & 1;
	}
}

/* the same program by hand: registers loaded from and stored to the context, as an HLE hook has to */
PSB_NOIPA void hook_vfpu(R5900Ctx *c, uint32_t pc, uint32_t addr)
{
	(void)pc;
	if (addr == 0) return;
	R5900Reg128 *vf = c->vu0.vf;
	__asm__ volatile(
		"lv.q C100, 64(%0)\n lv.q C110, 80(%0)\n lv.q C120, 96(%0)\n lv.q C130, 112(%0)\n lv.q C000, 16(%0)\n lv.q C210, 48(%0)\n"
		"vtfm4.q C200, E100, C000\n vone.s S300\n vdiv.s S301, S300, S203\n vscl.t C210, C200, S301\n vmul.t C220, C210, C210\n"
		"vdot.t S220, C210, C210\n vsqrt.s S302, S220\n vadd.s S313, S300, S302\n vmov.s S310, S302\n vmov.s S311, S302\n"
		"vmov.s S312, S302\n sv.q C200, 32(%0)\n sv.q C210, 48(%0)\n sv.q C220, 144(%0)\n sv.q C310, 160(%0)\n"
		: : "r"(vf) : "memory");
}
