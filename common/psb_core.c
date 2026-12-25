/* PS2RCBench common code: start, RAM log, clock check, FPU start state. MIT licence. */
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspiofilemgr.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "psb.h"

#define LOG_BYTES (512 * 1024)
static char s_log[LOG_BYTES];
static volatile uint32_t s_len;
static volatile int s_written;
static SceUID s_sema = -1;        /* the log: main and the HOME callback thread */
static char s_dir[256], s_prefix[32];
int psb_emulator;
volatile int psb_exit;
void (*psb_at_exit)(void);

uint32_t psb_us(void) { return sceKernelGetSystemTimeLow(); }

static void vlog(const char *fmt, va_list ap)
{
	sceKernelWaitSema(s_sema, 1, NULL);
	uint32_t room = LOG_BYTES - s_len;
	int n = room < 2 ? 0 : vsnprintf(s_log + s_len, room, fmt, ap);
	if (n > 0) s_len += (uint32_t)n < room ? (uint32_t)n : room - 1;
	sceKernelSignalSema(s_sema, 1);
}

void psb_log(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vlog(fmt, ap);
	va_end(ap);
}

void psb_say(const char *fmt, ...)
{
	char line[256];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(line, sizeof line, fmt, ap);
	va_end(ap);
	pspDebugScreenPrintf("%s", line);
	psb_log("%s", line);
}

/* the semaphore is held during the write: a HOME press waits for it before the exit */
int psb_log_flush(void)
{
	sceKernelWaitSema(s_sema, 1, NULL);
	for (int n = 1; n < 100 && !s_written; n++) {
		char path[320];
		snprintf(path, sizeof path, "%s%s_%02d.txt", s_dir, s_prefix, n);
		SceUID f = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_EXCL, 0777);
		if (f < 0) continue;
		int w = sceIoWrite(f, s_log, s_len);
		int c = sceIoClose(f);
		s_written = w == (int)s_len && c >= 0;
		break;
	}
	int r = s_written ? 0 : -1;
	sceKernelSignalSema(s_sema, 1);
	return r;
}

int psb_log_next(const char *prefix)
{
	int rc = psb_log_flush();
	if (rc != 0) return rc;                           /* not written: go on with the same log */
	sceKernelWaitSema(s_sema, 1, NULL);
	s_len = 0;
	s_written = 0;
	strncpy(s_prefix, prefix, sizeof s_prefix - 1);
	sceKernelSignalSema(s_sema, 1);
	return 0;
}

static int exit_cb(int a, int b, void *p)
{
	(void)a; (void)b; (void)p;
	psb_exit = 1;
	psb_hw_close();                                   /* the kernel registers first, whatever main does */
	if (psb_at_exit) psb_at_exit();
	psb_log("exit: HOME\n");
	psb_log_flush();
	sceKernelExitGame();
	return 0;
}

static int cb_thread(SceSize n, void *p)
{
	(void)n; (void)p;
	int cb = sceKernelCreateCallback("psb_exit", exit_cb, NULL);
	sceKernelRegisterExitCallback(cb);
	sceKernelSleepThreadCB();
	return 0;
}

void psb_start(int argc, char **argv, const char *log_prefix)
{
	s_sema = sceKernelCreateSema("psb_log", 0, 1, 1, NULL);
	strncpy(s_prefix, log_prefix, sizeof s_prefix - 1);
	if (argc > 0 && argv[0]) {
		strncpy(s_dir, argv[0], sizeof s_dir - 1);
		char *sl = strrchr(s_dir, '/');
		if (sl) sl[1] = 0; else s_dir[0] = 0;
		if (s_dir[0]) sceIoChdir(s_dir);              /* ARK: no current directory without it (NOCWD) */
	}
	int out = 0;
	psb_emulator = sceIoDevctl("kemulator:", 3, NULL, 0, &out, sizeof out) >= 0;
	SceUID th = sceKernelCreateThread("psb_cb", cb_thread, 0x11, 0x2000, PSP_THREAD_ATTR_USER, NULL);
	if (th >= 0) sceKernelStartThread(th, 0, NULL);
	pspDebugScreenInit();
	sceCtrlSetSamplingCycle(0);
	sceCtrlSetSamplingMode(PSP_CTRL_MODE_DIGITAL);
	psb_log("devkit 0x%08X, %s\n", (unsigned)sceKernelDevkitVersion(), psb_emulator ? "EMULATOR (numbers are not valid)" : "PSP");
}

void psb_finish(void)
{
	SceCtrlData pad;
	int r = psb_log_flush();
	pspDebugScreenPrintf(r ? "\nLOG NOT WRITTEN (Memory Stick?)\n" : "\nLog written. Press X to exit.\n");
	if (!psb_emulator)
		while (!psb_exit) {
			sceCtrlReadBufferPositive(&pad, 1);
			if (pad.Buttons & PSP_CTRL_CROSS) break;
		}
	if (psb_at_exit) psb_at_exit();
	sceKernelExitGame();
}

/* ------------------------------------------------------------------ clock */
uint32_t psb_clock_loop_us(void)
{
	uint32_t best = 0xFFFFFFFFu;
	for (int k = 0; k < 3; k++) {
		uint32_t n = 2000000u, t0 = psb_us();
		__asm__ volatile(".set push\n\t.set noreorder\n\t.p2align 6\n1:\taddiu %0, %0, -1\n\tbnez %0, 1b\n\tnop\n\t.set pop"
		                 : "+r"(n));
		uint32_t dt = psb_us() - t0;
		if (dt < best) best = dt;
	}
	return best;
}

int psb_clock_report(const char *when)
{
	uint32_t us = psb_clock_loop_us();
	int ok = us > 29650u && us < 30900u;
	psb_say("clock %s: loop %u us (333 MHz = ~30250) %s\n", when, (unsigned)us, ok ? "OK" : "NOT 333 MHz");
	psb_log("clock getters (not trusted): %d/%d\n", scePowerGetCpuClockFrequencyInt(), scePowerGetBusClockFrequencyInt());
	return ok;
}

void psb_ark_report(void)
{
	static const char *const P[] = { "ms0:/PSP/SAVEDATA/ARK_01234/SETTINGS.TXT", "ef0:/PSP/SAVEDATA/ARK_01234/SETTINGS.TXT",
	                                 "ms0:/SEPLUGINS/SETTINGS.TXT" };
	static char b[8192];
	for (unsigned i = 0; i < sizeof P / sizeof P[0]; i++) {
		SceUID f = sceIoOpen(P[i], PSP_O_RDONLY, 0);
		if (f < 0) continue;
		int n = sceIoRead(f, b, sizeof b - 1);
		sceIoClose(f);
		if (n < 0) n = 0;
		b[n] = 0;
		psb_log("ARK settings: %s\n", P[i]);
		int hits = 0;
		for (char *l = strtok(b, "\r\n"); l; l = strtok(NULL, "\r\n"))
			if (strstr(l, "clock") || strstr(l, "mscache") || strstr(l, "infernocache")) { psb_log("  %s\n", l); hits++; }
		if (!hits) psb_log("  (no clock line)\n");
		return;
	}
	psb_log("ARK settings: not found\n");
}

/* ------------------------------------------------------------------ FPU / VFPU start state */
void psb_fpu_init(int rz_ftz)
{
	uint32_t m = rz_ftz ? 0x01000001u : 0u;
	__asm__ volatile(".set push\n\t.set noreorder\n\tctc1 %0, $31\n\tnop\n\tnop\n"
	                 "\t.irp r,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19\n\tmtc1 $0, $f\\r\n\t.endr\n"
	                 "\tnop\n\tnop\n\t.set pop" : : "r"(m)
	                 : "$f0", "$f1", "$f2", "$f3", "$f4", "$f5", "$f6", "$f7", "$f8", "$f9", "$f10", "$f11", "$f12",
	                   "$f13", "$f14", "$f15", "$f16", "$f17", "$f18", "$f19");
	/* $f20-$f31 are callee-saved: zeroed only where they still hold a NaN, so a caller's value survives */
#define ONE(n) do { uint32_t v; __asm__ volatile("mfc1 %0, $f" #n "\n\tnop" : "=r"(v)); \
	if ((v & 0x7F800000u) == 0x7F800000u) __asm__ volatile("mtc1 $0, $f" #n "\n\tnop"); } while (0)
	ONE(20); ONE(21); ONE(22); ONE(23); ONE(24); ONE(25); ONE(26); ONE(27); ONE(28); ONE(29); ONE(30); ONE(31);
}

void psb_vfpu_init(void)
{
	__asm__ volatile("vmzero.q M000\n\tvmzero.q M100\n\tvmzero.q M200\n\tvmzero.q M300\n\t"
	                 "vmzero.q M400\n\tvmzero.q M500\n\tvmzero.q M600\n\tvmzero.q M700");
}
