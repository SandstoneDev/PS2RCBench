/* VUBENCH: cycles of single instructions. "free": no result is used by the next instructions of the group (throughput);
   "chain": every instruction needs the result of the one before (latency). */
#include "psb.h"
#include "vubench.h"
#define FCL "$f4", "$f5", "$f6", "$f7", "$f8", "$f9", "$f10", "$f11", "$f12", "$f13"
#define SETUP "vone.q C000\n vone.q C010\n vone.q C020\n vone.q C030\n vone.q C100\n vone.q C110\n vone.q C120\n vone.q C130\n" \
	"vone.q C200\n vone.q C210\n vone.q C220\n vone.q C230\n vone.q C300\n vone.q C310\n vone.q C320\n vone.q C330\n" \
	"li $8, 0x3F800000\n mtc1 $8, $f4\n mtc1 $8, $f5\n mtc1 $8, $f6\n mtc1 $8, $f7\n mtc1 $8, $f8\n mtc1 $8, $f9\n"
/* 32 instructions a turn: body = 8, repeated 4 times; "free" rows rotate 8 destinations */
#define T(name, body) static PSB_NOIPA void name(void *p, uint32_t n) { __asm__ volatile(".set push\n .set noreorder\n" SETUP \
	"1:\n .rept 4\n" body "\n .endr\n addiu %1, %1, -1\n bnez %1, 1b\n nop\n .set pop\n" : "+r"(p), "+r"(n) : : "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "memory", FCL); }
#define F8(o, s) o " C200, " s "\n " o " C210, " s "\n " o " C220, " s "\n " o " C230, " s "\n " o " C300, " s "\n " o " C310, " s "\n " o " C320, " s "\n " o " C330, " s
#define C8(x) x "\n " x "\n " x "\n " x "\n " x "\n " x "\n " x "\n " x
T(o_nop, C8("nop"))
T(o_vadd, F8("vadd.q", "C000, C010"))
T(o_vadd_c, C8("vadd.q C200, C200, C000"))
T(o_vmul, F8("vmul.q", "C000, C010"))
T(o_vmul_c, C8("vmul.q C200, C200, C000"))
T(o_vscl, F8("vscl.q", "C000, S100"))
T(o_vscl_c, C8("vscl.q C200, C200, S100"))
T(o_vmin, F8("vmin.q", "C000, C010"))
T(o_vmin_c, C8("vmin.q C200, C200, C000"))
T(o_vdot, "vdot.q S200, C000, C010\n vdot.q S210, C000, C010\n vdot.q S220, C000, C010\n vdot.q S230, C000, C010\n vdot.q S300, C000, C010\n vdot.q S310, C000, C010\n vdot.q S320, C000, C010\n vdot.q S330, C000, C010")
/* two registers in turn: the destination must not be a lane of the source */
T(o_vdot_c, "vdot.q S200, C210, C010\n vdot.q S210, C200, C010\n vdot.q S200, C210, C010\n vdot.q S210, C200, C010\n vdot.q S200, C210, C010\n vdot.q S210, C200, C010\n vdot.q S200, C210, C010\n vdot.q S210, C200, C010")
T(o_vtfm, F8("vtfm4.q", "E100, C000"))
T(o_vtfm_c, "vtfm4.q C200, E100, C210\n vtfm4.q C210, E100, C200\n vtfm4.q C200, E100, C210\n vtfm4.q C210, E100, C200\n vtfm4.q C200, E100, C210\n vtfm4.q C210, E100, C200\n vtfm4.q C200, E100, C210\n vtfm4.q C210, E100, C200")
T(o_vmmul, "vmmul.q M200, M000, M100\n vmmul.q M300, M000, M100\n vmmul.q M400, M000, M100\n vmmul.q M500, M000, M100\n vmmul.q M200, M000, M100\n vmmul.q M300, M000, M100\n vmmul.q M400, M000, M100\n vmmul.q M500, M000, M100")
T(o_vdivs, "vdiv.s S200, S000, S010\n vdiv.s S210, S000, S010\n vdiv.s S220, S000, S010\n vdiv.s S230, S000, S010\n vdiv.s S300, S000, S010\n vdiv.s S310, S000, S010\n vdiv.s S320, S000, S010\n vdiv.s S330, S000, S010")
T(o_vsqrts, "vsqrt.s S200, S000\n vsqrt.s S210, S000\n vsqrt.s S220, S000\n vsqrt.s S230, S000\n vsqrt.s S300, S000\n vsqrt.s S310, S000\n vsqrt.s S320, S000\n vsqrt.s S330, S000")
T(o_vsqrts_c, C8("vsqrt.s S200, S200"))
T(o_vrcps, "vrcp.s S200, S000\n vrcp.s S210, S000\n vrcp.s S220, S000\n vrcp.s S230, S000\n vrcp.s S300, S000\n vrcp.s S310, S000\n vrcp.s S320, S000\n vrcp.s S330, S000")
T(o_vrcps_c, C8("vrcp.s S200, S200"))
T(o_lvq, "lv.q C200, 0(%0)\n lv.q C210, 16(%0)\n lv.q C220, 32(%0)\n lv.q C230, 48(%0)\n lv.q C300, 64(%0)\n lv.q C310, 80(%0)\n lv.q C320, 96(%0)\n lv.q C330, 112(%0)")
T(o_svq, "sv.q C200, 0(%0)\n sv.q C210, 16(%0)\n sv.q C220, 32(%0)\n sv.q C230, 48(%0)\n sv.q C300, 64(%0)\n sv.q C310, 80(%0)\n sv.q C320, 96(%0)\n sv.q C330, 112(%0)")
T(o_lvsv, "lv.q C200, 0(%0)\n sv.q C200, 16(%0)\n lv.q C210, 32(%0)\n sv.q C210, 48(%0)\n lv.q C220, 64(%0)\n sv.q C220, 80(%0)\n lv.q C230, 96(%0)\n sv.q C230, 112(%0)")
T(o_mtv, "mtv $8, S200\n mtv $8, S210\n mtv $8, S220\n mtv $8, S230\n mtv $8, S300\n mtv $8, S310\n mtv $8, S320\n mtv $8, S330")
T(o_mfv, "mfv $8, S000\n mfv $9, S001\n mfv $10, S002\n mfv $11, S003\n mfv $12, S010\n mfv $13, S011\n mfv $14, S012\n mfv $15, S013")
T(o_mtmf, "mtv $8, S200\n mfv $8, S200\n mtv $8, S200\n mfv $8, S200\n mtv $8, S200\n mfv $8, S200\n mtv $8, S200\n mfv $8, S200")
T(o_adds, "add.s $f6, $f4, $f5\n add.s $f7, $f4, $f5\n add.s $f8, $f4, $f5\n add.s $f9, $f4, $f5\n add.s $f10, $f4, $f5\n add.s $f11, $f4, $f5\n add.s $f12, $f4, $f5\n add.s $f13, $f4, $f5")
T(o_adds_c, C8("add.s $f6, $f6, $f5"))
T(o_muls, "mul.s $f6, $f4, $f5\n mul.s $f7, $f4, $f5\n mul.s $f8, $f4, $f5\n mul.s $f9, $f4, $f5\n mul.s $f10, $f4, $f5\n mul.s $f11, $f4, $f5\n mul.s $f12, $f4, $f5\n mul.s $f13, $f4, $f5")
T(o_muls_c, C8("mul.s $f6, $f6, $f5"))
T(o_divs, "div.s $f6, $f4, $f5\n div.s $f7, $f4, $f5\n div.s $f8, $f4, $f5\n div.s $f9, $f4, $f5\n div.s $f10, $f4, $f5\n div.s $f11, $f4, $f5\n div.s $f12, $f4, $f5\n div.s $f13, $f4, $f5")
T(o_sqrts, "sqrt.s $f6, $f4\n sqrt.s $f7, $f4\n sqrt.s $f8, $f4\n sqrt.s $f9, $f4\n sqrt.s $f10, $f4\n sqrt.s $f11, $f4\n sqrt.s $f12, $f4\n sqrt.s $f13, $f4")
T(o_mtc1, "mtc1 $8, $f6\n mtc1 $8, $f7\n mtc1 $8, $f8\n mtc1 $8, $f9\n mtc1 $8, $f10\n mtc1 $8, $f11\n mtc1 $8, $f12\n mtc1 $8, $f13")
T(o_mfc1, "mfc1 $8, $f4\n mfc1 $9, $f5\n mfc1 $10, $f4\n mfc1 $11, $f5\n mfc1 $12, $f4\n mfc1 $13, $f5\n mfc1 $14, $f4\n mfc1 $15, $f5")
const OpTest OPS[] = {
	{ "nop", "free", 32, o_nop },
	{ "vadd.q", "free", 32, o_vadd }, { "vadd.q", "chain", 32, o_vadd_c }, { "vmul.q", "free", 32, o_vmul }, { "vmul.q", "chain", 32, o_vmul_c },
	{ "vscl.q", "free", 32, o_vscl }, { "vscl.q", "chain", 32, o_vscl_c }, { "vdot.q", "free", 32, o_vdot }, { "vdot.q", "chain", 32, o_vdot_c },
	{ "vtfm4.q", "free", 32, o_vtfm }, { "vtfm4.q", "chain", 32, o_vtfm_c }, { "vmmul.q", "free", 32, o_vmmul },
	{ "vmin.q", "free", 32, o_vmin }, { "vmin.q", "chain", 32, o_vmin_c }, { "vdiv.s", "free", 32, o_vdivs },
	{ "vsqrt.s", "free", 32, o_vsqrts }, { "vsqrt.s", "chain", 32, o_vsqrts_c }, { "vrcp.s", "free", 32, o_vrcps }, { "vrcp.s", "chain", 32, o_vrcps_c },
	{ "lv.q", "free", 32, o_lvq }, { "sv.q", "free", 32, o_svq }, { "lv.q+sv.q", "chain", 16, o_lvsv },
	{ "mtv", "free", 32, o_mtv }, { "mfv", "free", 32, o_mfv }, { "mtv+mfv", "chain", 16, o_mtmf },
	{ "add.s", "free", 32, o_adds }, { "add.s", "chain", 32, o_adds_c }, { "mul.s", "free", 32, o_muls }, { "mul.s", "chain", 32, o_muls_c },
	{ "div.s", "free", 32, o_divs }, { "sqrt.s", "free", 32, o_sqrts }, { "mtc1", "free", 32, o_mtc1 }, { "mfc1", "free", 32, o_mfc1 },
};
const int NOPS = sizeof OPS / sizeof OPS[0];
