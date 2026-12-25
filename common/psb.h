/*
 * PS2RCBench common code: exit path, RAM log, clock check, timers, FPU mode, hardware-counter window.
 * Every bench links psb_core.c and psb_hw.c. Copyright (c) 2026 SandstoneDev, MIT licence.
 */
#ifndef PSB_H
#define PSB_H
#include <stdint.h>

#define PSB_ALIGN64 __attribute__((aligned(64)))
#define PSB_NOIPA __attribute__((noipa))

/* ---- start, log, exit (psb_core.c). Nothing touches the Memory Stick between psb_start and psb_finish:
   the log lives in RAM and is written once (also from the HOME callback). */
extern int psb_emulator;                 /* 1: "kemulator:" device present, no kernel step runs */
extern volatile int psb_exit;            /* HOME pressed */
void psb_start(int argc, char **argv, const char *log_prefix);   /* chdir to the EBOOT folder, callbacks, screen */
void psb_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void psb_say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));       /* screen + log */
int  psb_log_flush(void);                /* writes <prefix>_NN.txt, first free NN; returns 0 when written */
int  psb_log_next(const char *prefix);   /* 0 = written; writes the log, then starts a new one with another file name */
extern void (*psb_at_exit)(void);        /* called before every exit and power-down (the Media Engine is parked here) */
void psb_finish(void);                   /* flush, wait for X, exit */

/* ---- clock: 2,000,000 x (addiu, bnez, nop), best of 3, microseconds. ~30,250 = 333 MHz, ~22,070 = 454, ~45,500 = 222.
   The clock getters are logged but not trusted. */
uint32_t psb_clock_loop_us(void);
int  psb_clock_report(const char *when); /* logs loop, getters; returns 1 when the CPU runs at 333 MHz (+-2 %) */
void psb_ark_report(void);               /* logs every "clock" line of ARK's SETTINGS.TXT (read only) */

/* ---- timers */
uint32_t psb_us(void);                   /* sceKernelGetSystemTimeLow, 563 ns a call */
/* CP0 Count through syscall 0x10 (282 ns): CPU cycles of the calling thread's CPU, real PSP only. Clobbers
   v1 t4 t7 at; the syscall must not sit in a delay slot. */
static inline uint32_t psb_count(void)
{
	register uint32_t v __asm__("$2");
	__asm__ volatile(".set push\n\t.set noreorder\n\t.set noat\n\tnop\n\t.word 0x0000040C\n\tnop\n\t.set pop"
	                 : "=r"(v) : : "$3", "$12", "$15", "$1", "memory");
	return v;
}

/* ---- FPU: a new thread starts with signalling NaNs in the registers and traps enabled (PROFK1 b1 powered the
   console off that way). Writes every register, disables the traps; rz_ftz = 1: round toward zero + flush to zero
   (the EE model), 0: round to nearest. */
void psb_fpu_init(int rz_ftz);
void psb_vfpu_init(void);                /* writes all 128 VFPU registers; the thread needs PSP_THREAD_ATTR_VFPU */

/* ---- hardware counters (psb_hw.c), user reads of 0x5C400000..0x5C40004C */
enum { HW_ENABLE, HW_SYSTEMCK, HW_CPUCK, HW_INTERNAL, HW_STALL, HW_COPZ, HW_VFPU, HW_SLEEP, HW_BUS, HW_UC_LOAD,
       HW_UC_STORE, HW_C_LOAD, HW_C_STORE, HW_I_MISS, HW_D_MISS, HW_D_WB, HW_COP0, HW_FPU, HW_VFPU_INS, HW_LOCAL,
       HW_WORDS };
int  psb_hw_open(void);                  /* one kernel call; returns 1 when the window is open */
int  psb_hw_ok(void);                    /* still open (not closed by HOME or a suspend) */
void psb_hw_snap(uint32_t out[HW_WORDS]);/* all 20 words; zeros when closed. Deltas are modulo 2^32 */
void psb_hw_close(void);                 /* restores both registers; safe to call twice */
void psb_hw_report(void);                /* logs what the open / close saw */

/* ---- Media Engine (psb_me.c; a bench defines psb_me_work and links the file). Real PSP only. */
typedef struct {
	uint32_t magic, heartbeat, state, exit_req, boots, seq, ack, r0;      /* used through the uncached alias only */
	uint32_t a[8];
} PsbMeCtl;
#define PSB_UNCACHED(p) ((void *)((uintptr_t)(p) | 0x40000000u))
int  psb_me_start(char *why, int n);     /* 1 = runs. Holds off sleep until the program exits. Again after a stop: allowed */
extern int psb_me_sim;                   /* 1 before the start: in an emulator a thread runs psb_me_work, with magic = 1 */
int  psb_me_send(const uint32_t *a, int n);                              /* writes back the D-cache, starts a command */
int  psb_me_done(void);                  /* the last command has finished */
int  psb_me_wait(uint32_t timeout_us, uint32_t *r0);                     /* sleeps in between; 0 = timeout or exception */
int  psb_me_faulted(void);               /* the ME took an exception and stands still */
void psb_me_stop(void);
void psb_me_log(void);                   /* registers seen, exception record */
uint32_t psb_me_work(volatile PsbMeCtl *c);                              /* runs on the ME: no libc, system calls, tables */
#endif
