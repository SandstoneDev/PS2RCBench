/* psb_ku.h - the two functions of the custom firmware's KUBridge library that the benches call (imports: psb_ku.S). */
#pragma once
#include <stdint.h>

typedef struct { uint32_t arg[12], ret[2]; } psb_kcall;    /* registers of a kernel call, both ways */

int kuKernelCall(void *fn, psb_kcall *a);                   /* runs fn in kernel mode; < 0: refused */
int kuKernelGetModel(void);                                /* 0 = PSP-1000, 1 = PSP-2000, ... 8 = PSP-3008 */
