/* VUBENCH: the macro-mode kernels with the VF registers in VFPU registers. Not PS2RC output.
   VM 1 = one or two VFPU instructions per guest instruction, 2 = the same with the PS2 operand clamp on everything loaded
   from memory, 3 = the whole sequence as one VFPU instruction (vtfm, vmmul, vdot).
   Every asm block writes its results to VFPU registers GCC does not know: only this file's functions use them. */
#include "zn.h"
#include "r5900_rt.h"
#define V(s) __asm__ volatile(s "\n")
#define LQ(r, p, o) __asm__ volatile("lv.q " r ", " #o "(%0)\n" : : "r"(p) : "memory")
#define SQ(r, p, o) __asm__ volatile("sv.q " r ", " #o "(%0)\n" : : "r"(p) : "memory")
#if VM == 2
static const uint32_t ZN(fmax)[4] PSB_ALIGN64 = { 0x7F7FFFFF, 0x7F7FFFFF, 0x7F7FFFFF, 0x7F7FFFFF };
#define CLINIT do { LQ("C700", ZN(fmax), 0); V("vneg.q C710, C700"); } while (0)
#define CL(r) V("vmin.q " r ", " r ", C700\n vmax.q " r ", " r ", C710")
#else
#define CLINIT do { } while (0)
#define CL(r) do { } while (0)
#endif
#define P(a) rmb_base(m_, (uint32_t)(a))
#define ENTER int32_t a0 = (int32_t)c->r[4].d[0], a1 = (int32_t)c->r[5].d[0], a2 = (int32_t)c->r[6].d[0], n; \
	const R5900Mem m_ = { c->ram, c->ram_mask }; (void)a2; CLINIT
#define LEAVE c->r[2].d[0] = (uint64_t)(int64_t)a1
#define NEXT(sa, sb) a0 += sa; a1 += sb; n--; if (n != 0) { RC_BACKEDGE_AT(c, 0x100000u); goto L; }
#define LOADM(p) do { const uint8_t *q_ = p; LQ("C100", q_, 0); LQ("C110", q_, 16); LQ("C120", q_, 32); LQ("C130", q_, 48); \
	CL("C100"); CL("C110"); CL("C120"); CL("C130"); } while (0)
#define BODY_FILE "vfpu.inc"
#include "clones.h"
void *const ZN(tab)[8] = { ZN(f0), ZN(f1), ZN(f2), ZN(f3), ZN(f4), ZN(f5), ZN(f6), ZN(f7) };
