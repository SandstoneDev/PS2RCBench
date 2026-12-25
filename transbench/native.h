/* TRANSBENCH native kernels: the guest's data structures */
#ifndef NATIVE_H
#define NATIVE_H
#include <stdint.h>
typedef struct { uint32_t next; int32_t key; uint16_t flags; uint8_t val; } NNode;
typedef struct { uint32_t a; int32_t b; int16_t h; uint8_t sh, pad; uint32_t pad2; uint32_t oa, ob; uint16_t oh; uint8_t oc, pad3; uint32_t pad4; } NUpd;
typedef struct __attribute__((packed)) { uint64_t v; } NU64;
_Static_assert(sizeof(NUpd) == 32, "guest layout");
#endif
