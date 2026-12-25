/*
 * psb_me.c - start and stop of the Media Engine through ARK's kubridge. Taken from PSPBench's MEBENCH (same author, MIT
 * licence), which ran it on a PSP-3008; only what the benches need is left. Hardware writes, all in kernel mode:
 *   main CPU, k_start / k_park (one kuKernelCall each a run)
 *     W1  0xBFC00000.. < 0x200 bytes: the reset stub
 *     W2  0xBC10004C bit 2: set (hold the ME in reset), cleared (release); W10 the same bit set at the end
 *     W3  write-back and invalidate of the main CPU's caches
 *   Media Engine, me_stub
 *     W4  0xBC100040 = the main CPU's own value & 3 (RAM size), W5 0xBC100050 = 6 (bus clocks), W6 0xBC100004 = ~0 (NMI flags)
 *     W7  its CP0 Status, exception handler and Count, its caches
 * User mode: W9 scePowerLock(0), kept until the program exits - the firmware's ME driver would wait for ever in a suspend.
 * The ME is stopped by its own request and held in reset before every exit.
 */
#include <pspkernel.h>
#include <pspsdk.h>
#include <psppower.h>
#include "psb_ku.h"
#include <string.h>
#include <stdio.h>
#include "psb.h"

#define ME_RESET_REG 0xBC10004Cu
#define HW(a) (*(volatile uint32_t *)(a))
#define KMODE __attribute__((noinline, noclone))
#define REGION (64u * 1024u)
/* [0] control block (uncached) [1] stack top [2] entry (kseg0) [3] [4] the ME's private memory [6] [7] registers as found
   [8..11] exception record [12] RAM size */
uint32_t me_bootblk[16] PSB_ALIGN64;
static uint8_t s_region[REGION] PSB_ALIGN64;
static PsbMeCtl s_ctl PSB_ALIGN64;
static volatile int s_run, s_locked;
static volatile int s_started, s_quit;             /* s_started stays set: every stop holds the ME in reset, even twice */
static uint32_t s_seen, s_ram;
int psb_me_sim;
#define CTL ((volatile PsbMeCtl *)PSB_UNCACHED(&s_ctl))
#define BOOT ((volatile uint32_t *)PSB_UNCACHED(me_bootblk))

__asm__(
    "    .section .text.me_stub,\"ax\",@progbits\n"
    "    .align 4\n"
    "    .globl me_stub\n"
    "    .globl me_stub_end\n"
    "    .set push\n"
    "    .set noreorder\n"
    "    .set noat\n"
    "me_stub:\n"
    "    la    $t0, me_bootblk\n"
    "    lui   $t1, 0x4000\n"
    "    or    $t0, $t0, $t1\n"               /* boot block through the uncached alias */
    "    lui   $k0, 0xBC10\n"
    "    lw    $t3, 0x40($k0)\n"
    "    sw    $t3, 24($t0)\n"                /* [6] = 0xBC100040 as found */
    "    lw    $k1, 48($t0)\n"
    "    sw    $k1, 0x40($k0)\n"              /* W4': 0xBC100040 = boot block [12] (main CPU's value & 3) */
    "    lw    $t3, 0x50($k0)\n"
    "    sw    $t3, 28($t0)\n"                /* [7] = 0xBC100050 as found */
    "    li    $k1, 6\n"                      /* W5: 6 */
    "    sw    $k1, 0x50($k0)\n"
    "    li    $k1, -1\n"
    "    sw    $k1, 0x04($k0)\n"              /* W6: 0xBC100004 = NMI flags */
    "    sync\n"
    "    lui   $k0, 0x3000\n"
    "    mtc0  $k0, $12\n"                    /* W7: Status = CU0|CU1, BEV=0, interrupts off */
    "    sync\n"
    "    la    $k0, me_fault\n"
    "    lui   $k1, 0x8000\n"
    "    or    $k0, $k0, $k1\n"
    "    mtc0  $k0, $25\n"                    /* W7: exception handler = me_fault (kseg0) */
    "    sync\n"
    "    li    $k0, 0\n"                      /* I-cache: index invalidate all (8 KB of indexes, both ways) */
    "    li    $k1, 8192\n"
    "1:  cache 0x04, 0($k0)\n"
    "    cache 0x04, 0($k0)\n"
    "    addiu $k0, $k0, 64\n"
    "    bne   $k0, $k1, 1b\n"
    "    nop\n"
    "    lw    $t2, 12($t0)\n"                /* D-cache: DISCARD (hit invalidate) the private region */
    "    lw    $t3, 16($t0)\n"
    "2:  sltu  $k0, $t2, $t3\n"
    "    beq   $k0, $zero, 3f\n"
    "    nop\n"
    "    cache 0x19, 0($t2)\n"
    "    b     2b\n"
    "    addiu $t2, $t2, 64\n"
    "3:  li    $k0, 0\n"                      /* D-cache: index writeback-invalidate the rest */
    "    li    $k1, 8192\n"
    "4:  cache 0x14, 0($k0)\n"
    "    cache 0x14, 0($k0)\n"
    "    addiu $k0, $k0, 64\n"
    "    bne   $k0, $k1, 4b\n"
    "    nop\n"
    "    sync\n"
    "    lw    $sp, 4($t0)\n"
    "    lw    $a0, 0($t0)\n"
    "    lw    $k1, 8($t0)\n"
    "    la    $gp, _gp\n"
    "    jr    $k1\n"
    "    nop\n"
    "me_stub_end:\n"
    "    nop\n"
    /* the ME's exception handler (kseg0): Cause / EPC / BadVAddr + a marker into the boot block
       [8..11] through the uncached alias, then HALT for good. */
    "    .align 4\n"
    "    .globl me_fault\n"
    "me_fault:\n"
    "    la    $k0, me_bootblk\n"
    "    lui   $k1, 0x4000\n"
    "    or    $k0, $k0, $k1\n"
    "    mfc0  $k1, $13\n"
    "    sw    $k1, 32($k0)\n"
    "    mfc0  $k1, $14\n"
    "    sw    $k1, 36($k0)\n"
    "    mfc0  $k1, $8\n"
    "    sw    $k1, 40($k0)\n"
    "    lui   $k1, 0xDEAD\n"
    "    ori   $k1, $k1, 0xBEEF\n"
    "    sw    $k1, 44($k0)\n"
    "    sync\n"
    "7:  .word 0x70000000\n"
    "    b     7b\n"
    "    nop\n"
    "    .set pop\n"
    "    .text\n");
extern char me_stub[], me_stub_end[];

/* ---- on the ME */
static inline void me_sync(void) { __asm__ volatile("sync" ::: "memory"); }
static inline void me_flush(void)
{
	me_sync();
	for (uint32_t i = 0; i < 8192u; i += 64u) __asm__ volatile("cache 0x14, 0(%0)\n\tcache 0x14, 0(%0)" : : "r"(i) : "memory");
	me_sync();
}
void __attribute__((noinline, noclone)) me_main(volatile PsbMeCtl *c)
{
	__asm__ volatile("mtc0 $0, $9\n\tsync");        /* Count stands still after a reset until it is written */
	c->boots = c->boots + 1;
	c->state = 1;
	me_sync();
	for (;;) {
		c->heartbeat = c->heartbeat + 1;
		if (c->exit_req) break;
		uint32_t s = c->seq;
		if (s != c->ack) {
			me_flush();                                /* see what the main CPU wrote ... */
			c->r0 = psb_me_work(c);
			me_flush();                                /* ... and let it see the results */
			c->ack = s;
			me_sync();
		} else for (int k = 0; k < 4000; k++) __asm__ volatile("nop");
	}
	me_flush();
	c->state = 2;
	me_sync();
	for (;;) __asm__ volatile(".word 0x70000000");     /* HALT */
}

static int sim_thread(SceSize n, void *p)
{
	(void)n; (void)p;
	volatile PsbMeCtl *c = CTL;
	for (c->state = 1; !c->exit_req; sceKernelDelayThread(100)) {
		uint32_t s = c->seq;
		c->heartbeat = c->heartbeat + 1;
		if (s != c->ack) { c->r0 = psb_me_work(c); c->ack = s; }
	}
	c->state = 2;
	return 0;
}

/* ---- main CPU, kernel mode */
static KMODE int k_start(uint32_t a1, uint32_t a2)
{
	(void)a1; (void)a2;
	volatile uint32_t *dst = (volatile uint32_t *)0xBFC00000u;
	const uint32_t *src = (const uint32_t *)me_stub;
	uint32_t n = (uint32_t)(me_stub_end - me_stub + 3) / 4u + 1u, ram = HW(0xBC100040u) & 3u;
	if (n * 4u > 0x200u) return -2;                    /* the exception manager's memory begins there */
	if (ram == 0 || ram == 3) return -3;
	s_ram = ram;
	BOOT[12] = ram;
	/* the register has other devices' reset bits too: read and written without an interrupt in between. The cache calls
	   are system calls and run with interrupts on, as in MEBENCH */
	int irq = pspSdkDisableInterrupts();
	s_seen = HW(ME_RESET_REG);
	HW(ME_RESET_REG) = s_seen | 4u;
	__asm__ volatile("sync");
	pspSdkEnableInterrupts(irq);
	for (uint32_t i = 0; i < n; i++) dst[i] = src[i];
	sceKernelDcacheWritebackInvalidateAll();
	sceKernelIcacheInvalidateAll();
	int rc = -4;
	irq = pspSdkDisableInterrupts();
	if (!s_quit && !psb_exit) {                                     /* else HOME came first */
		HW(ME_RESET_REG) = HW(ME_RESET_REG) | 4u;
		HW(ME_RESET_REG) = HW(ME_RESET_REG) & ~4u;
		rc = 0;
	}
	__asm__ volatile("sync");
	pspSdkEnableInterrupts(irq);
	return rc;
}
static KMODE int k_park(uint32_t a1, uint32_t a2)
{
	(void)a1; (void)a2;
	int irq = pspSdkDisableInterrupts();
	HW(ME_RESET_REG) = HW(ME_RESET_REG) | 4u;
	__asm__ volatile("sync");
	pspSdkEnableInterrupts(irq);
	return 0;
}
static int kcall(int (*fn)(uint32_t, uint32_t))
{
	psb_kcall a;
	memset(&a, 0, sizeof a);
	int r = kuKernelCall((void *)fn, &a);
	return r < 0 ? r : (int)a.ret[0];
}

int psb_me_start(char *why, int n)
{
	why[0] = 0;
	if (psb_emulator && !psb_me_sim) { snprintf(why, n, "emulator: no Media Engine"); return 0; }
	uint32_t rs = (uint32_t)(uintptr_t)s_region & 0x3FFFFFFFu;
	sceKernelDcacheWritebackInvalidateAll();
	BOOT[0] = (uint32_t)(uintptr_t)CTL;
	BOOT[1] = rs + REGION - 16u;
	BOOT[2] = (uint32_t)(uintptr_t)me_main | 0x80000000u;
	BOOT[3] = rs;
	BOOT[4] = rs + REGION;
	for (int i = 5; i < 16; i++) BOOT[i] = 0;
	for (int i = 0; i < 16; i++) ((volatile uint32_t *)CTL)[i] = 0;
	s_quit = 0;
	if (psb_emulator) {
		CTL->magic = 1;
		SceUID th = sceKernelCreateThread("me_sim", sim_thread, sceKernelGetThreadCurrentPriority() + 8, 0x10000, PSP_THREAD_ATTR_USER, NULL);
		s_started = s_run = th >= 0 && sceKernelStartThread(th, 0, NULL) >= 0;
		return s_run;
	}
	if (!s_locked) {
		int r = scePowerLock(0);
		if (r < 0) { snprintf(why, n, "scePowerLock %08x", (unsigned)r); return 0; }
		s_locked = 1;
	}
	s_started = s_run = 1;
	psb_at_exit = psb_me_stop;
	int r = kcall(k_start);
	if (r != 0) { snprintf(why, n, "k_start %08x", (unsigned)r); s_started = s_run = 0; return 0; }
	for (uint32_t t = psb_us(); psb_us() - t < 100000u;)
		if (CTL->state == 1 && CTL->heartbeat > 2) return 1;
	snprintf(why, n, "no heartbeat (boots %u, state %u)", (unsigned)CTL->boots, (unsigned)CTL->state);
	psb_me_stop();
	return 0;
}
int psb_me_send(const uint32_t *a, int n)
{
	if (!s_run) return 0;
	for (int i = 0; i < n; i++) CTL->a[i] = a[i];
	sceKernelDcacheWritebackInvalidateAll();
	__asm__ volatile("sync");
	CTL->seq = CTL->seq + 1;
	__asm__ volatile("sync");
	return 1;
}
int psb_me_faulted(void) { return BOOT[11] == 0xDEADBEEFu; }
int psb_me_done(void) { return CTL->ack == CTL->seq; }
int psb_me_wait(uint32_t timeout_us, uint32_t *r0)
{
	for (uint32_t t = psb_us(); !psb_me_done(); sceKernelDelayThread(200))
		if (psb_us() - t > timeout_us || BOOT[11] == 0xDEADBEEFu) return 0;
	if (r0) *r0 = CTL->r0;
	return 1;
}
void psb_me_stop(void)
{
	if (!s_started) return;
	s_quit = 1;
	s_run = 0;
	CTL->exit_req = 1;                                 /* a command looks at it too, see psb_me_work */
	for (uint32_t t = psb_us(); CTL->state != 2 && BOOT[11] != 0xDEADBEEFu && psb_us() - t < 500000u;)
		if (psb_emulator) sceKernelDelayThread(100);
	if (!psb_emulator) kcall(k_park);
}
void psb_me_log(void)
{
	psb_log("ME: reset register was %08x, RAM size %u, bus clocks were %08x, boots %u, state %u", (unsigned)s_seen, (unsigned)s_ram,
	        (unsigned)BOOT[7], (unsigned)CTL->boots, (unsigned)CTL->state);
	if (BOOT[11] == 0xDEADBEEFu) psb_log(", EXCEPTION cause %08x epc %08x address %08x", (unsigned)BOOT[8], (unsigned)BOOT[9], (unsigned)BOOT[10]);
	psb_log("\n");
}
