/* VUBENCH: the kernels as plain C on the FPU (round toward zero), no clamps, no guest addresses in the loops: the floor
   for scalar code. The order of the operations is the guest's, so the results are identical to it. */
#include "zn.h"
#include "r5900_rt.h"
typedef float fa __attribute__((may_alias));
#define BODY_FILE "native.inc"
#include "clones.h"
void *const ZN(tab)[8] = { ZN(f0), ZN(f1), ZN(f2), ZN(f3), ZN(f4), ZN(f5), ZN(f6), ZN(f7) };
