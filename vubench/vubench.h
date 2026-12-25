#ifndef VUBENCH_H
#define VUBENCH_H
#include <stdint.h>
extern volatile uint32_t tb_fatal;
extern const uint32_t *vu_micro_mem;                      /* the uploaded micro memory */
struct R5900Ctx;
void hook_mem(struct R5900Ctx *, uint32_t, uint32_t);
void hook_loc(struct R5900Ctx *, uint32_t, uint32_t);
void hook_interp(struct R5900Ctx *, uint32_t, uint32_t);
void hook_vfpu(struct R5900Ctx *, uint32_t, uint32_t);

/* ops.c: loops of 32 x 32 instructions */
typedef struct { const char *name, *form; uint32_t per; void (*f)(void *data, uint32_t n); } OpTest;
extern const OpTest OPS[];
extern const int NOPS;

/* accuracy.c */
typedef struct { uint32_t n, same, value, one, max, nearest, special; } Acc;   /* see accuracy.c */
extern const char *const ACC_OP[], *const ACC_CLASS[];
extern const int ACC_NOP, ACC_NCLASS;
void accuracy(int op, int cls, int clamp, Acc *a);

/* vu1.c: 64 vertices, matrix -> output */
void vu1_scalar(const float *v, const float *m, int16_t *out, uint32_t n);
void vu1_vfpu(const float *v, const float *m, int16_t *out, uint32_t n);
void vu1_copy(const float *v, const float *m, int16_t *out, uint32_t n);      /* positions only, for the GE to transform */
#endif
