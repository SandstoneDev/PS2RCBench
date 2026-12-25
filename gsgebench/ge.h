#ifndef GE_H
#define GE_H
#include <stdint.h>
#define MAXGE 48
typedef struct { const char *name, *var; int kind, sub; uint32_t p, calls; int bpp, ctl; } GeCase;
extern GeCase ge_case[MAXGE];
extern int ge_count;
void ge_build(void);
void ge_init(void);
void ge_term(void);
double ge_empty(void);                       /* every case has 8 calls, as this */
double ge_run(const GeCase *c, uint32_t *px, uint32_t *bad);
#endif
