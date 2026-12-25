/*
 * psb_hw.c - the PSP's hardware counters through the user-mode window (item K3 of SandstonePSPTools'
 * docs/PROFILER_V2_KERNEL_WRITE_TABLE.md; same access pattern as its profiler/sprof2_hw.c).
 *
 * Kernel mode runs only in k_open and k_close, through ARK's kubridge: once each per run, never per measurement.
 *   k_open   read 0xBC000030; only if it is 0 (nobody owns it): write 0x300. Read 0xBC400000, write 1.
 *   k_close  write both original values back.
 *   snap20   user reads of 0x5C400000..0x5C40004C while the window is open.
 * Never touched: offset 0x50, the counters themselves (no clearing). tools/hwcheck.py (SandstonePSPTools) checks the
 * disassembly of every build. Closed before exit, by HOME and before a suspend; not reopened after a resume.
 */
#include <pspkernel.h>
#include <pspsdk.h>
#include <psppower.h>
#include "psb_ku.h"
#include <string.h>
#include "psb.h"

#define KMODE __attribute__((noinline, noclone))
#define BUS30 ((volatile uint32_t *)0xBC000030u)
#define PERF  ((volatile uint32_t *)0xBC400000u)
#define WIN   ((volatile uint32_t *)0x5C400000u)
#define USER_LO 0x08800000u
#define USER_HI 0x0A000000u

static volatile uint32_t k_bus_orig, k_perf_orig, k_is_open;
static volatile int s_open, s_reading, s_suspended, s_locked, s_power_slot = -999;
static uint32_t s_out[2] PSB_ALIGN64, s_back = 0xFFFFFFFFu;
static int s_rc = -999;
static uint32_t s_word0;

static KMODE int k_open(uint32_t a1, uint32_t a2)
{
	(void)a2;
	if ((a1 & 3u) || a1 < USER_LO || a1 > USER_HI - 8u) return -1;
	if (k_is_open) return 2;
	int rc = 1, s = pspSdkDisableInterrupts();
	uint32_t bus = *BUS30;
	if (bus == 0) {
		*BUS30 = 0x300u;
		k_bus_orig = bus;
		k_perf_orig = PERF[0];
		PERF[0] = 1u;
		k_is_open = 1;
		rc = 0;
	}
	pspSdkEnableInterrupts(s);
	((uint32_t *)a1)[0] = bus;
	((uint32_t *)a1)[1] = rc == 0 ? k_perf_orig : 0xFFFFFFFFu;
	return rc;
}

static KMODE int k_close(uint32_t a1, uint32_t a2)
{
	(void)a1; (void)a2;
	uint32_t back = 0x7FFFFFFFu;
	int s = pspSdkDisableInterrupts();
	if (k_is_open) {
		*BUS30 = k_bus_orig;
		back = *BUS30;
		PERF[0] = k_perf_orig;
		k_is_open = 0;
	}
	pspSdkEnableInterrupts(s);
	return (int)(back & 0x7FFFFFFFu);
}

static int kcall(int (*fn)(uint32_t, uint32_t), uint32_t a1)
{
	psb_kcall a;
	memset(&a, 0, sizeof a);
	a.arg[0] = a1;
	int r = kuKernelCall((void *)fn, &a);
	return r < 0 ? r : (int)a.ret[0];
}

void psb_hw_close(void)
{
	if (psb_emulator) return;
	s_open = 0;                                        /* new reads stop, then a read in flight is waited for: 20 */
	while (s_reading) sceKernelDelayThread(100);       /* loads, and the delay lets the reading thread run */
	if (!k_is_open) return;
	int r = kcall(k_close, 0);
	if (r != 0x7FFFFFFF) s_back = (uint32_t)r;         /* else another thread closed it first */
	if (s_locked) { s_locked = 0; scePowerUnlock(0); }
}

static int power_cb(int n, int info, void *p)
{
	(void)n; (void)p;
	if (info & (PSP_POWER_CB_SUSPENDING | PSP_POWER_CB_STANDBY | PSP_POWER_CB_POWER_SWITCH)) {
		s_suspended = 1;
		psb_hw_close();
		if (psb_at_exit) psb_at_exit();
	}
	return 0;
}

static int power_thread(SceSize n, void *p)
{
	(void)n; (void)p;
	int cb = sceKernelCreateCallback("psb_power", power_cb, NULL);
	s_power_slot = scePowerRegisterCallback(-1, cb);   /* -1: any free slot */
	sceKernelSleepThreadCB();
	return 0;
}

static int __attribute__((noinline)) open_window(void)
{
	s_rc = kcall(k_open, (uint32_t)(uintptr_t)s_out);
	if (s_rc != 0 && s_rc != 2) return 0;
	s_open = 1;
	s_reading = 1;                                     /* as psb_hw_snap: HOME may close it at any moment */
	if (s_open) s_word0 = WIN[0];
	s_reading = 0;
	if (s_word0 != 1u) s_open = 0;
	return s_open;
}

int psb_hw_open(void)
{
	if (psb_emulator) return 0;
	SceUID th = sceKernelCreateThread("psb_power", power_thread, 0x10, 0x1000, PSP_THREAD_ATTR_USER, NULL);
	if (th >= 0) sceKernelStartThread(th, 0, NULL);
	for (int i = 0; i < 100 && s_power_slot == -999; i++) sceKernelDelayThread(1000);
	if (s_power_slot < 0) return 0;                    /* nothing would close the window before a suspend */
	s_locked = scePowerLock(0) >= 0;                   /* no suspend while it is open; released by the close */
	if (!open_window()) {
		psb_hw_close();
		if (s_locked) { s_locked = 0; scePowerUnlock(0); }
		return 0;
	}
	return s_open;
}

int psb_hw_ok(void) { return s_open; }

static void __attribute__((noinline)) snap20(uint32_t *out)
{
	/* written out: in a loop GCC derives the output address from the window base, which hwcheck.py rightly rejects */
	const volatile uint32_t *w = WIN;
#define W4(i) out[i] = w[i]; out[i + 1] = w[i + 1]; out[i + 2] = w[i + 2]; out[i + 3] = w[i + 3]
	W4(0); W4(4); W4(8); W4(12); W4(16);
#undef W4
}

void psb_hw_snap(uint32_t out[HW_WORDS])
{
	s_reading = 1;
	if (s_open) snap20(out);
	else memset(out, 0, 4 * HW_WORDS);
	s_reading = 0;
}

void psb_hw_report(void)
{
	psb_log("counters: power callback slot %d, open rc %d, bus register was 0x%08X, enable was 0x%08X, window word 0 = %u, close read back 0x%08X%s\n",
	        s_power_slot, s_rc, (unsigned)s_out[0], (unsigned)s_out[1], (unsigned)s_word0, (unsigned)s_back,
	        s_suspended ? ", SUSPENDED DURING THE RUN" : "");
}
