#ifndef GSGE_H
#define GSGE_H
#include <stdint.h>
#define NV 64                                /* vertices of a mesh */
#define NMESH 128
typedef struct { int16_t p[NV][4]; int16_t uv[NV][2]; uint8_t c[NV][4]; } Src;   /* as VIF1 unpacks it: V4-16, V2-16, V4-8; p[3] < 0 = ADC, "do not draw" */
typedef struct { uint16_t u, v; uint32_t c; int16_t x, y, z, pad; } V16;
typedef struct { uint16_t u, v, c; int16_t x, y, z; } V12;

/* conv.c: textures. wb = bytes a row of the result, h = rows; both multiples of the GE block (16 bytes x 8 rows) */
void swz_naive(uint8_t *d, const uint8_t *s, uint32_t wb, uint32_t h);
void swz_words(uint8_t *d, const uint8_t *s, uint32_t wb, uint32_t h);
void swz_vfpu(uint8_t *d, const uint8_t *s, uint32_t wb, uint32_t h);
void t8_gs_2pass(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h);
void t8_gs_table(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h);
void t8_gs_words(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h);
void t4_gs_table(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h);
void ct32_8888(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h);
void ct32_5551(uint8_t *d, const uint8_t *s, uint32_t w, uint32_t h);
void gs_tables(uint32_t w);                  /* the offset tables for sources w texels wide; not timed */
void clut_8888(uint32_t *d, const uint32_t *s);
void clut_4444(uint16_t *d, const uint32_t *s);
void clut_5551(uint16_t *d, const uint32_t *s);
extern uint8_t g_tmp[];

/* geom.c */
uint32_t cv_naive(V16 *d, const Src *s);     /* all return the number of GE vertices written */
uint32_t cv_packed(V12 *d, const Src *s);
uint32_t cv_list(V12 *d, const Src *s);
uint32_t cv_degen(V12 *d, const Src *s);
uint32_t *cmd_mesh(uint32_t *c, const Src *s, const void *v, uint32_t vtype);         /* vertex type, address, one PRIM a strip */
uint32_t *cmd_one(uint32_t *c, const void *v, uint32_t vtype, uint32_t prim, uint32_t n);
uint32_t *cmd_world(uint32_t *c, const float *m);                                      /* 4x3 */
enum { B_REBUILD, B_CACHED, B_CALL, B_LOOKUP, B_CHECKSUM, B_N };
uint32_t *build(int how, uint32_t *c);       /* commands of a frame of NMESH meshes */
void mesh_setup(uint32_t strip);             /* sources with a new strip every `strip` vertices, matrices, the cache */
extern Src g_src[NMESH];
extern float g_world[NMESH][12];
extern V12 g_vtx[NMESH][NV], g_ring[NMESH][NV];
#define VT_16 ((2u << 0) | (7u << 2) | (2u << 7))
#define VT_12 ((2u << 0) | (6u << 2) | (2u << 7))

/* cases.c */
enum { K_EMPTY, K_SWZ, K_T8GS, K_T4GS, K_CT32, K_CLUT, K_MESH, K_BUILD };
typedef struct { const char *group, *name, *var; uint8_t kern, sub, cold, pad; uint16_t ctl, reps; uint32_t w, h, strip, items; } Case;
#define MAXCASES 100
extern Case gs_case[MAXCASES];
extern int gs_count;
void gs_build_table(void);
void gs_setup(const Case *c);
void gs_run(const Case *c, uint32_t n);
uint32_t gs_verify(const Case *c);           /* wrong words */
extern uint8_t g_dst[], g_in[];
extern uint32_t g_cmd[];
extern uint32_t g_cmd_n;
#endif
