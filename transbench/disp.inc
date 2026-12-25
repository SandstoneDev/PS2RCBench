/* TRANSBENCH: the JALR dispatcher, included at the end of the generated "ind" files. TB_DISP selects it:
   0  2048-entry direct-mapped cache in front of the binary search (what PS2RC's HLE uses: hle/core/hle_main.c)
   1  binary search only (the function table the translator emits)
   2  flat table: one pointer per guest instruction word */
#ifndef TB_DISP
#define TB_DISP 0
#endif
#if TB_DISP == 0
#define DC 2048
static struct { uint32_t a; int32_t ov; rc_fn f; } ZN(dc)[DC];
#endif
#if TB_DISP == 2
#define FLAT_LO 0x001E0000u
static rc_fn ZN(flat)[0x10000 / 4];
#endif
void ZN(disp_init)(void)
{
#if TB_DISP == 2
	for (unsigned k = 0; k < sizeof Z_rc_funcs / sizeof Z_rc_funcs[0]; k++)
		ZN(flat)[(Z_rc_funcs[k].a - FLAT_LO) >> 2] = Z_rc_funcs[k].f;
#endif
}
#if TB_DISP == 0
static rc_fn PSB_NOIPA ZN(disp_miss)(uint32_t a, unsigned k)
{
	rc_fn f = ZN(rc_lookup)(a);
	if (!f) rt_fatal(0, "dispatch", 0, a);
	ZN(dc)[k].a = a; ZN(dc)[k].ov = -1; ZN(dc)[k].f = f;
	return f;
}
#endif
static inline __attribute__((always_inline)) rc_fn ZN(find)(uint32_t a)
{
#if TB_DISP == 0
	int32_t ov = a - rc_overlay_lo < rc_overlay_hi - rc_overlay_lo ? rc_overlay_current : -1;
	unsigned k = ((a >> 2) ^ (a >> 13)) & (DC - 1);
	if (__builtin_expect(ZN(dc)[k].f && ZN(dc)[k].a == a && ZN(dc)[k].ov == ov, 1)) return ZN(dc)[k].f;
	return ZN(disp_miss)(a, k);
#elif TB_DISP == 1
	return ZN(rc_lookup)(a);
#else
	uint32_t k = (a - FLAT_LO) >> 2;
	if (__builtin_expect(k >= 0x10000 / 4, 0)) rt_fatal(0, "dispatch", 0, a);
	return ZN(flat)[k];
#endif
}
#ifdef TB_L5
int32_t PSB_NOIPA ZN(disp5)(R5900Ctx *c, int32_t a0, int32_t a1, int32_t a2, int32_t a3, uint32_t t)
{
	return ((int32_t (*)(R5900Ctx *, int32_t, int32_t, int32_t, int32_t))ZN(find)(t))(c, a0, a1, a2, a3);
}
#else
void PSB_NOIPA ZN(disp)(R5900Ctx *c, uint32_t t) { ZN(find)(t)(c); }
#endif
