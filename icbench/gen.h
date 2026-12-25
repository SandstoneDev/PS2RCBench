/* ICBENCH: builds the measured machine code in memory. Portable C: the PSP program and the PC check use the same file. */
#ifndef ICB_GEN_H
#define ICB_GEN_H
#include <stdint.h>
#define CODE_BYTES (4 * 1024 * 1024 + 512 * 1024)
#define TABLE_WORDS 2048
typedef struct {
	const char *group, *name;
	uint32_t p, q;              /* the case's parameters, see the README */
	uint32_t entry;             /* address of: uint32_t code(uint32_t *data, uint32_t passes, const uint32_t *table) */
	uint32_t passes;            /* suggested number of passes for one measurement */
	uint32_t fixed, per_pass;   /* instructions executed: fixed + passes * per_pass */
	uint32_t sum;               /* the result is passes * sum: every executed block adds its own number */
	uint32_t bytes;             /* code bytes of the case, never executed ones included */
	uint32_t touched;           /* bytes of the 64-byte lines executed in one pass */
	uint32_t end;               /* bytes of the buffer used */
} Case;
int  case_count(void);
/* buf: CODE_BYTES at address base (16 KB aligned on the PSP); table: TABLE_WORDS */
void case_build(int i, uint32_t *buf, uint32_t base, uint32_t *table, Case *c);
/* a plain walk through `bytes` of code (for the control and the execute-from-other-memory test) */
void walk_build(uint32_t bytes, uint32_t *buf, uint32_t base, Case *c);
#endif
