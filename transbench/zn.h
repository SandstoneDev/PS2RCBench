/* TRANSBENCH: every generated file is compiled several times; ZP is the variant's symbol prefix */
#ifndef ZN_H
#define ZN_H
#include <stdint.h>
#include "psb.h"
#define ZN2(p, x) p##_##x
#define ZN1(p, x) ZN2(p, x)
#define ZN(x) ZN1(ZP, x)
#endif
