/* TRANSBENCH: the few HLE symbols the translated code refers to, reduced to what the synthetic program needs */
#include <string.h>
#include "psb.h"
#include "r5900_rt.h"
uint32_t hle_ram_end = 0x10000, tb_ram_end = 0x10000, hle_backedge_count;
volatile uint32_t hle_where, tb_fatal;
int rc_overlay_current;
uint32_t rc_overlay_lo, rc_overlay_hi;
rc_lookup_fn rc_overlay_lookup[RC_MAX_OVERLAYS];
rt_syscall_fn rt_syscall_table[RT_NSYSCALLS];
rt_vu0_callms_fn rt_vu0_callms_hook;
rt_cpcond0_fn rt_cpcond0_hook;
void hle_backedge_slow(R5900Ctx *c) { (void)c; hle_backedge_count = 0; }
/* a guest fault: noted, the run goes on and its checksum fails */
void rt_fatal(R5900Ctx *c, const char *what, uint32_t pc, uint32_t v) { (void)c; (void)what; (void)pc; tb_fatal = v | 1u; }
uint64_t hle_mem_read(R5900Ctx *c, uint32_t a, int s) { (void)c; (void)s; tb_fatal = a | 1u; return 0; }
void hle_mem_write(R5900Ctx *c, uint32_t a, int s, uint64_t v) { (void)c; (void)s; (void)v; tb_fatal = a | 1u; }
void hle_mem_read128(R5900Ctx *c, uint32_t a, R5900Reg128 *d) { (void)c; tb_fatal = a | 1u; memset(d, 0, 16); }
void hle_mem_write128(R5900Ctx *c, uint32_t a, const R5900Reg128 *s) { (void)c; (void)s; tb_fatal = a | 1u; }
void hle_alias_check(uint32_t a) { (void)a; }
static uint8_t s_scratch[16] PSB_ALIGN64;
uint8_t *tb_slow(uint32_t a) { tb_fatal = a | 1u; return s_scratch; }
uint32_t PSB_NOIPA tb_clamp(uint32_t x) { return f_in5(x); }
void PSB_NOIPA tb_empty(void) { }
