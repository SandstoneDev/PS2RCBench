/* one clone; VK selects the kernel. Guest register -> VFPU: vf4-vf7 = C100-C130, ACC = C200 */
PSB_NOIPA void NM(R5900Ctx *c)
{
	ENTER;
#if VK == 0                                                    /* xform */
	LOADM(P(a2));
	n = 16;
L:;
	LQ("C000", P(a0), 0);
	CL("C000");
#if VM == 3
	V("vtfm4.q C200, E100, C000");
#else
	V("vscl.q C200, C100, S000\n vscl.q C210, C110, S001\n vadd.q C200, C200, C210\n vscl.q C210, C120, S002\n"
	  " vadd.q C200, C200, C210\n vscl.q C210, C130, S003\n vadd.q C200, C200, C210");
#endif
	SQ("C200", P(a1), 0);
	NEXT(16, 16);
#elif VK == 1                                                  /* mmul */
	n = 4;
L:;
	{ const uint8_t *q = P(a0); LOADM(q);
	  LQ("C000", q, 64); LQ("C010", q, 80); LQ("C020", q, 96); LQ("C030", q, 112); }
	CL("C000"); CL("C010"); CL("C020"); CL("C030");
#if VM == 3
	V("vmmul.q M200, M100, M000");
#else
#define COL(k) V("vscl.q C2" #k "0, C100, S0" #k "0\n vscl.q C300, C110, S0" #k "1\n vadd.q C2" #k "0, C2" #k "0, C300\n" \
	" vscl.q C300, C120, S0" #k "2\n vadd.q C2" #k "0, C2" #k "0, C300\n vscl.q C300, C130, S0" #k "3\n" \
	" vadd.q C2" #k "0, C2" #k "0, C300")
	COL(0); COL(1); COL(2); COL(3);
#endif
	{ uint8_t *q = P(a1); SQ("C200", q, 0); SQ("C210", q, 16); SQ("C220", q, 32); SQ("C230", q, 48); }
	NEXT(128, 64);
#elif VK == 2                                                  /* light */
	LOADM(P(a2));
	n = 8;
L:;
	{ const uint8_t *q = P(a0); LQ("C000", q, 0); LQ("C010", q, 16); }
	CL("C000"); CL("C010");
#if VM == 3
	V("vtfm3.t C200, E100, C000\n vadd.t C200, C200, C130\n vmul.t C010, C010, C200");
#else
	V("vscl.t C200, C100, S000\n vscl.t C210, C110, S001\n vadd.t C200, C200, C210\n vscl.t C210, C120, S002\n"
	  " vadd.t C200, C200, C210\n vadd.t C200, C200, C130\n vmul.t C010, C010, C200");
#endif
	SQ("C010", P(a1), 0);
	NEXT(32, 16);
#elif VK == 3                                                  /* integ */
	__asm__ volatile("mtv %0, S400\n" : : "r"(a2));
	n = 16;
L:;
	{ const uint8_t *q = P(a0); LQ("C000", q, 0); LQ("C010", q, 16); LQ("C020", q, 32); }
	CL("C000"); CL("C010"); CL("C020");
	V("vscl.t C200, C020, S400\n vadd.t C010, C010, C200\n vscl.t C210, C010, S400\n vadd.t C000, C000, C210");
	{ uint8_t *q = P(a1); SQ("C010", q, 16); SQ("C000", q, 0); }
	NEXT(48, 32);
#elif VK == 4                                                  /* dist */
	n = 16;
L:;
	{ const uint8_t *q = P(a0); LQ("C000", q, 0); LQ("C010", q, 16); }
	CL("C000"); CL("C010");
	V("vsub.t C020, C000, C010");
#if VM == 3
	V("vdot.t S200, C020, C020\n vsqrt.s S200, S200");
	__asm__ volatile("sv.s S200, 0(%0)\n" : : "r"(P(a1)) : "memory");
#else
	{ float x;
	  __asm__ volatile("vmul.t C020, C020, C020\n vadd.s S020, S020, S021\n vadd.s S020, S020, S022\n mfv $8, S020\n mtc1 $8, %0\n"
	                   " nop\n sqrt.s %0, %0\n" : "=f"(x) : : "$8");
	  rmb_sw(m_, (uint32_t)a1, 0, f2u(x)); }
#endif
	NEXT(32, 4);
#endif
	LEAVE;
}
