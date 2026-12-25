#ifndef JOBS_H
#define JOBS_H
#include <stdint.h>
/* jobs.c: work both CPUs can do. One unit = one call; `who` = 0 main CPU, 1 ME: each has its own output, copy source and
   sound state, unless a test shares output 0 between them */
enum { J_MESH, J_XFORM, J_TEX, J_SOUND, J_UNPACK, J_SUM, J_COPY, J_N, J_XFORM_VFPU = J_N, J_SPIN };
#define NMESH 128
#define NV 64
#define OUTB (256 * 1024)
#define COPY_UNIT 4096
#define LZ_UNIT 32768
extern const uint8_t job_units[J_N];
extern const uint32_t job_bytes[J_N];        /* of the whole output */
extern uint8_t g_o[2][OUTB];                 /* outputs */
extern uint8_t g_from[2][OUTB];              /* sources of the copies; the first 64 KB of [0] are the texture */
extern uint8_t g_plain[4 * LZ_UNIT], g_pack[4][LZ_UNIT + 1024];
extern uint32_t g_packed;                    /* bytes of all packed blocks */
void jobs_init(void);
void job_setup(uint32_t job, uint32_t who);  /* restarts the sound */
void job_unit(uint32_t job, uint32_t i, uint32_t who, uint32_t unc);        /* unc: 0 or 0x40000000, added to the output address */
void xform_vfpu(int16_t *d, const int16_t *p, const float *m);
uint32_t unpack(uint8_t *d, const uint8_t *s, uint32_t n);
void me_fpu(void);
/* user mode and ME: hit operations on every line of a range */
void cl_wb(const void *p, uint32_t n);
void cl_inv(const void *p, uint32_t n);
const void *mesh_src(uint32_t i);            /* 1024 bytes a mesh */
#define MESH_OUT 768

/* me_work.c: what the ME does. Everything in Shared is used through the uncached alias only; one line per writer */
enum { OP_JOB, OP_SERVE, OP_MEET, OP_LOOP, OP_READ };
enum { M_ALL, M_RANGE, M_UNC, M_STATIC };    /* cache handling of one queue entry, see me_work.c */
#define RING 256
typedef struct {
	uint32_t tail, lo, stop, go, p0[12];         /* main CPU writes */
	uint32_t head, hi, ready, units, cyc, p1[11];                  /* ME writes */
	struct { uint32_t from, to, how, pad; } e[RING];
} Shared;
extern Shared g_shared;
#define SH ((volatile Shared *)PSB_UNCACHED(&g_shared))
#define END_ENTRY 0xFFFFFFFFu

/* ge.c: a list of full-screen passes that reads a texture from main RAM */
void ge_init(void);
void ge_go(void);
int ge_busy(void);
uint32_t ge_check(void);                     /* wrong pixels of the last list */
void ge_term(void);
#endif
