/*
 * DISCPORTBENCH: the disc of a recompiled PS2 game, read from the Memory Stick. The game asks for sectors of 2048 bytes; the
 * port answers from unpacked files with a sector map or from one image. MIT licence.
 * Parts: layout (files or one image, how many stay open), seek (how large the image may be), size (small reads, addresses,
 * a read-ahead buffer), stream (a 30 Hz game that loads while it runs).
 * Own data only, in disc/ next to the EBOOT: 48 files of 256 KB and an image of 256 MB whose start holds the same sectors.
 */
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include "psb_ku.h"
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "psb.h"

#define BUILD_NUM 3
#ifndef ROUNDS
#define ROUNDS 3
#endif
#define SMOKE (ROUNDS == 1)
#define STR2(x) #x
#define STR(x) STR2(x)
PSP_MODULE_INFO("DISCPORTBENCH", 0, 1, BUILD_NUM);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
PSP_MAIN_THREAD_PRIORITY(0x20);
PSP_HEAP_SIZE_KB(256);

#define KB 1024u
#define SECT 2048u
#define NFILE 48u
#define FSECT 128u                                         /* sectors in a file */
#define IMG_MB (SMOKE ? 32u : 256u)
#define IMG_SECT (IMG_MB * 512u)
#define BUF (256u * KB)
static uint8_t s_buf[BUF + 64] PSB_ALIGN64, s_two[BUF + 64] PSB_ALIGN64;
static int s_bad, s_image = -1;

static int cmp_u(const void *a, const void *b)
{
	uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
	return x < y ? -1 : x > y;
}
static uint32_t s_seed;
static uint32_t rnd(uint32_t n)                            /* 0 .. n-1 */
{
	s_seed = s_seed * 1664525u + 1013904223u;
	return (uint32_t)(((uint64_t)s_seed * n) >> 32);
}
static PSB_NOIPA void work(uint32_t us)
{
	uint32_t n = us * 66u + 1;
	__asm__ volatile(".set push\n\t.set noreorder\n\t.p2align 6\n1:\taddiu %0, %0, -1\n\tbnez %0, 1b\n\tnop\n\t.set pop" : "+r"(n));
}

/* ---- the data: three words of every sector name it, so every read can be checked */
static uint32_t stamp(uint32_t lsn, uint32_t k) { return (lsn + 1) * 2654435761u ^ k * 40503u; }
static void put(uint8_t *b, uint32_t lsn, uint32_t n)
{
	for (uint32_t i = 0; i < n; i++) {
		uint32_t *w = (uint32_t *)(void *)(b + i * SECT);
		w[0] = stamp(lsn + i, 0);
		w[256] = stamp(lsn + i, 1);
		w[511] = stamp(lsn + i, 2);
	}
}
static int same_sector(const uint8_t *b, uint32_t lsn)
{
	uint32_t w[3];
	memcpy(&w[0], b, 4);
	memcpy(&w[1], b + 1024, 4);
	memcpy(&w[2], b + 2044, 4);
	return w[0] == stamp(lsn, 0) && w[1] == stamp(lsn, 1) && w[2] == stamp(lsn, 2);
}
static int read_at(SceUID fd, uint32_t sector, void *dst, uint32_t bytes)
{
	return sceIoLseek(fd, (SceOff)sector * SECT, PSP_SEEK_SET) == (SceOff)sector * SECT && sceIoRead(fd, dst, bytes) == (int)bytes;
}
static int right(const uint8_t *b, uint32_t lsn, uint32_t n, const char *who)
{
	for (uint32_t i = 0; i < n; i++) {
		if (!same_sector(b + i * SECT, lsn + i)) {
			psb_log("X,%s: sector %u is wrong\n", who, (unsigned)(lsn + i));
			s_bad++;
			return 0;
		}
	}
	return 1;
}
static void name(char *p, uint32_t f) { sprintf(p, "disc/F%02u.BIN", (unsigned)f); }
/* writes a file unless it is there with the right size; the last sector is written last, so the size proves it complete */
static int make(const char *path, uint32_t lsn, uint32_t sectors)
{
	SceIoStat st;
	memset(&st, 0, sizeof st);
	if (sceIoGetstat(path, &st) >= 0 && st.st_size == (SceOff)sectors * SECT) {
		SceUID f = sceIoOpen(path, PSP_O_RDONLY, 0);
		int same = f >= 0 && sceIoRead(f, s_buf, SECT) == (int)SECT && same_sector(s_buf, lsn)
			&& read_at(f, sectors - 1, s_buf, SECT) && same_sector(s_buf, lsn + sectors - 1);
		if (f >= 0) sceIoClose(f);
		if (same) return 1;
	}
	SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
	if (fd < 0) return 0;
	int ok = 1;
	for (uint32_t s = 0; s < sectors && ok && !psb_exit; s += BUF / SECT) {
		put(s_buf, lsn + s, BUF / SECT);
		ok = sceIoWrite(fd, s_buf, BUF) == (int)BUF;
		if (!(s & 8191)) pspDebugScreenPrintf(".");
	}
	if (sceIoClose(fd) >= 0 && ok) return !psb_exit;
	if (!psb_exit) sceIoRemove(path);                  /* half a file: room for the log */
	return 0;
}
static int make_disc(void)
{
	char p[32];
	uint32_t t = psb_us();
	int ok = 1;
	uint32_t inf[5] = { 0 }, *ip = inf;
	SceIoStat st;
	if (sceIoGetstat("disc/IMAGE.BIN", &st) < 0 && sceIoDevctl("ms0:", 0x02425818, &ip, sizeof ip, NULL, 0) >= 0) {
		uint32_t mb = (uint32_t)((uint64_t)inf[1] * inf[3] * inf[4] >> 20);
		psb_log("free on the card: %u MB\n", (unsigned)mb);
		if (mb < IMG_MB + 40) return 0;
	}
	sceIoMkdir("disc", 0777);
	for (uint32_t f = 0; f < NFILE && ok; f++) { name(p, f); ok = make(p, f * FSECT, FSECT); }
	ok = ok && make("disc/IMAGE.BIN", 0, IMG_SECT);
	psb_log("data ready after %u ms: %d\n", (unsigned)((psb_us() - t) / 1000), ok);
	return ok;
}
/* ---- part 1: 32 KB reads from many files. The sector map is a sorted table, looked up by halving as in PS2RC */
static struct { uint32_t lsn, sectors; SceUID fd; uint32_t used; } s_map[NFILE];
static uint32_t s_clock, s_nopen, s_opens;
static uint32_t find(uint32_t lsn)
{
	uint32_t lo = 0, hi = NFILE;
	while (hi - lo > 1) { uint32_t m = (lo + hi) / 2; if (s_map[m].lsn <= lsn) lo = m; else hi = m; }
	return lo;
}
static void shut(uint32_t f) { if (s_map[f].fd >= 0) { sceIoClose(s_map[f].fd); s_map[f].fd = -1; s_nopen--; } }
static int ensure(uint32_t f, uint32_t most)
{
	char p[32];
	s_map[f].used = ++s_clock;
	if (s_map[f].fd >= 0) return 1;
	if (s_nopen >= most) {
		uint32_t o = NFILE;
		for (uint32_t i = 0; i < NFILE; i++) if (s_map[i].fd >= 0 && (o == NFILE || s_map[i].used < s_map[o].used)) o = i;
		if (o < NFILE) shut(o);
	}
	name(p, f);
	s_map[f].fd = psb_emulator && s_nopen >= 9 ? -1 : sceIoOpen(p, PSP_O_RDONLY, 0);   /* the PSP-3008 opens 10 in all */
	if (s_map[f].fd < 0) return 0;
	s_nopen++;
	s_opens++;
	return 1;
}
static void part_layout(void)
{
	static const char *const HOW[6] = { "files, opened for every read", "files, 4 stay open", "files, 8 stay open", "files, as many open as go",
		"one image", "files, opened for every read (control)" };
	static uint32_t t[128];
	uint32_t n = SMOKE ? 16 : 100, limit = 0;
	for (uint32_t f = 0; f < NFILE; f++) { s_map[f].lsn = f * FSECT; s_map[f].sectors = FSECT; s_map[f].fd = -1; }
	while (limit < NFILE && ensure(limit, NFILE)) limit++;
	char p[32];
	name(p, limit < NFILE ? limit : 0);
	SceUID e = sceIoOpen(p, PSP_O_RDONLY, 0);              /* what the firmware says when the handles are used up */
	psb_log("one more: %08X\n", (unsigned)e);
	if (e >= 0) sceIoClose(e);
	for (uint32_t f = 0; f < NFILE; f++) shut(f);
	psb_log("\n%u of %u files open at the same time (the image is open too)\n", (unsigned)limit, (unsigned)NFILE);
	if (limit < 8) { psb_log("X,layout: too few\n"); s_bad++; return; }
	psb_log("H,requests,how,ms a read: mean,median,90 %%,most,files opened\n");
	for (int tr = 0; tr < 2 && !psb_exit; tr++)
		for (int h = 0; h < 6 && !psb_exit; h++) {
			uint32_t most = h == 1 ? 4 : h == 2 ? 8 : h == 3 ? limit : 1, near[6] = { 0, 1, 2, 3, 4, 5 }, sum = 0;
			s_seed = 7;
			if (most > limit) most = limit;
			s_opens = 0;
			for (uint32_t i = 0; i < n; i++) {
				/* "near": 3 of 4 requests go to the last 6 files, as a game that streams one place does */
				uint32_t f = rnd(NFILE), k = rnd(6), a = rnd(4), off = rnd(FSECT - 16 + 1);
				if (!tr && a) f = near[k]; else near[k] = f;
				uint32_t lsn = f * (h == 4 ? IMG_SECT / NFILE : FSECT) + off, u;       /* the image: 48 places all over it */
				u = psb_us();
				int ok;
				if (h == 4) ok = read_at(s_image, lsn, s_buf, 32 * KB);
				else {
					uint32_t g = find(lsn);
					ok = ensure(g, most) && read_at(s_map[g].fd, lsn - s_map[g].lsn, s_buf, 32 * KB);
					if (h == 0 || h == 5) shut(g);
				}
				t[i] = psb_us() - u;
				sum += t[i];
				if (!ok) { psb_log("X,layout: read failed, %u files open\n", (unsigned)s_nopen); s_bad++; goto out; }
				if (!right(s_buf, lsn, 16, "layout")) goto out;
			}
			for (uint32_t f = 0; f < NFILE; f++) shut(f);
			if (0) {
out:				for (uint32_t f = 0; f < NFILE; f++) shut(f);        /* the other parts need the handles */
				return;
			}
			qsort(t, n, 4, cmp_u);
			psb_log("Y,%s,%s,%.2f,%.2f,%.2f,%.2f,%u\n", tr ? "all files alike" : "mostly 6 files", HOW[h], sum / 1000.0 / n, t[n / 2] / 1000.0,
			        t[n * 9 / 10] / 1000.0, t[n - 1] / 1000.0, (unsigned)s_opens);
		}
	pspDebugScreenPrintf(".");
}

/* ---- part 2: one image. The file system has to find the cluster of a position */
static void part_seek(void)
{
	static uint32_t t[64], k[64];
	uint32_t n = SMOKE ? 8 : 64;
	static double v[6][4][ROUNDS];
	psb_log("\nH,32 KB reads,within MB,ms: median,90 %%,most,of that the seek call us\n");
	for (int r = 0; r < ROUNDS; r++)
		for (int x = 0; x < 6 && !psb_exit; x++) {
			int w = (x + r * 2) % 6;                       /* another order in every round */
			uint32_t mb = w == 0 || w == 5 ? 4 : w == 1 ? 32 : w == 2 ? IMG_MB / 2 : IMG_MB;
			s_seed = 99 + (uint32_t)(r * 6 + w);
			for (uint32_t i = 0; i < n; i++) {
				uint32_t lsn = rnd(mb * 512 - 16);
				if (w == 4) lsn = (i & 1 ? IMG_SECT - 2048 : 0) + lsn % 2000;
				uint32_t a = psb_us();
				int ok = sceIoLseek(s_image, (SceOff)lsn * SECT, PSP_SEEK_SET) == (SceOff)lsn * SECT;
				uint32_t b = psb_us();
				ok = ok && sceIoRead(s_image, s_buf, 32 * KB) == 32 * (int)KB;
				t[i] = psb_us() - a;
				k[i] = b - a;
				if (!ok) { psb_log("X,seek: read failed\n"); s_bad++; return; }
				if (!right(s_buf, lsn, 16, "seek")) return;
			}
			qsort(t, n, 4, cmp_u);
			qsort(k, n, 4, cmp_u);
			v[w][0][r] = t[n / 2] / 1000.0;
			v[w][1][r] = t[n * 9 / 10] / 1000.0;
			v[w][2][r] = t[n - 1] / 1000.0;
			v[w][3][r] = k[n / 2];
		}
	if (psb_exit) return;
	for (int w = 0; w < 6; w++) {
		double m[4] = { 0 };
		for (int c = 0; c < 4; c++) for (int r = 0; r < ROUNDS; r++) m[c] = c == 2 ? (v[w][c][r] > m[c] ? v[w][c][r] : m[c]) : m[c] + v[w][c][r] / ROUNDS;
		psb_log("K,%s,%u,%.2f,%.2f,%.2f,%.0f\n", w == 4 ? "start and end in turn" : w == 5 ? "anywhere (control)" : "anywhere",
		        (unsigned)(w == 0 || w == 5 ? 4 : w == 1 ? 32 : w == 2 ? IMG_MB / 2 : IMG_MB), m[0], m[1], m[2], m[3]);
	}
	pspDebugScreenPrintf(".");
}

/* ---- part 3: consecutive reads of one size, as games read files a few sectors at a time */
static uint32_t s_ra_lsn, s_ra_n;
static int read_ahead(uint32_t lsn, uint8_t *dst, uint32_t sectors)      /* 64 KB at a time through s_two */
{
	while (sectors) {
		if (lsn - s_ra_lsn >= s_ra_n) {
			s_ra_lsn = lsn;
			s_ra_n = 32;
			if (!read_at(s_image, lsn, s_two, 64 * KB)) { s_ra_n = 0; return 0; }
		}
		uint32_t o = lsn - s_ra_lsn, c = s_ra_n - o < sectors ? s_ra_n - o : sectors;
		memcpy(dst, s_two + o * SECT, c * SECT);
		dst += c * SECT;
		lsn += c;
		sectors -= c;
	}
	return 1;
}
static void part_size(void)
{
	static const uint32_t SIZE[7] = { 2, 4, 8, 16, 32, 64, 256 };
	static const char *const HOW[5] = { "to a 64-byte line", "16 bytes off", "16 bytes off, through an aligned buffer", "64 KB read-ahead, 16 bytes off",
		"to a 64-byte line (control)" };
	psb_log("\nH,KB a read,how,us a read,MiB a second\n");
	for (int s = 0; s < 7 && !psb_exit; s++) {
		uint32_t kb = SIZE[s], sec = kb / 2, n = kb < 8 ? 128 : kb < 64 ? 64 : 1024 / kb;
		if (SMOKE) n = (n + 7) / 8;
		for (int h = 0; h < 5; h++) {
			uint32_t v[ROUNDS];
			if (h == 3 && kb >= 64) continue;
			for (int r = 0; r < ROUNDS; r++) {
				/* every cell reads another place, so no cache of the firmware helps */
				uint32_t at = 8192 + ((uint32_t)(s * 5 + h) * ROUNDS + (uint32_t)r) * (SMOKE ? 64 : 1024), sum = 0;
				uint8_t *dst = s_buf + (h == 0 || h == 4 ? 0 : 16);
				s_ra_n = 0;
				for (uint32_t i = 0; i < n; i++) {
					uint32_t lsn = at + i * sec, u = psb_us();
					int ok;
					if (h == 2) { ok = read_at(s_image, lsn, s_two, kb * KB); memcpy(dst, s_two, kb * KB); }
					else if (h == 3) ok = read_ahead(lsn, dst, sec);
					else ok = read_at(s_image, lsn, dst, kb * KB);
					sum += psb_us() - u;
					if (!ok) { psb_log("X,size: read failed\n"); s_bad++; return; }
					if (!right(dst, lsn, sec, "size")) return;
				}
				v[r] = sum;
			}
			qsort(v, ROUNDS, 4, cmp_u);
			psb_log("Z,%u,%s,%.1f,%.2f\n", (unsigned)kb, HOW[h], (double)v[ROUNDS / 2] / n, n * kb / 1024.0 / (v[ROUNDS / 2] / 1e6));
		}
	}
	pspDebugScreenPrintf(".");
}

/* ---- part 4: a game of 30 pictures a second asks for 128 KB every third one (1.25 MB a second) */
enum { M_NONE, M_GAME, M_BELOW, M_ABOVE, M_PIECES, M_ASYNC, M_ASYNC_UP, M_LOGTHREAD, M_LOGGAME, M_NONE2, NMODE };
static const char *const MODE[NMODE] = { "no loading", "read by the game thread", "reader thread below the game", "reader thread above the game",
	"reader above, 32 KB pieces", "sceIoReadAsync", "sceIoReadAsync, priority raised", "reader above, a thread writes a log",
	"reader above, the game thread writes a log", "no loading (control)" };
#define ASK 128u
static struct { uint32_t lsn, piece; volatile uint32_t state; volatile int ok; SceUID fd; } R;     /* state 0 free, 1 asked, 2 done */
static SceUID s_ask;
static volatile int s_run;
static int reader(SceSize n, void *p)
{
	(void)n; (void)p;
	for (;;) {
		if (sceKernelWaitSema(s_ask, 1, NULL) < 0 || !s_run) return 0;
		int ok = 1;
		for (uint32_t o = 0; o < ASK * KB && ok; o += R.piece) ok = read_at(R.fd, R.lsn + o / SECT, s_buf + o, R.piece);
		R.ok = ok;
		R.state = 2;
	}
}
static char s_logpath[300];
static volatile int s_logerr;
static int write_log(void)                                 /* a new thread has no current directory: full path. As a port that keeps its log safe: open, append, close */
{
	static char line[1024];
	memset(line, '.', sizeof line);
	SceUID fd = sceIoOpen(s_logpath, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
	if (fd < 0) s_logerr = fd;
	int ok = fd >= 0 && sceIoWrite(fd, line, sizeof line) == sizeof line;
	return fd >= 0 && sceIoClose(fd) >= 0 && ok;
}
static volatile uint32_t s_logs;
static int logger(SceSize n, void *p)
{
	(void)n; (void)p;
	while (s_run) {
		sceKernelDelayThread(200000);
		if (s_run && write_log()) s_logs++;
	}
	return 0;
}
static void stream(int m, uint32_t load)
{
	static uint32_t busy[128], wait[64];
	uint32_t n = SMOKE && m != M_LOGTHREAD ? 12 : 72, asked = 0, got = 0, stuck = 0, late = 0, t_ask = 0, lsn = 0;
	SceUID th = -1, lt = -1;
	SceUID fd = -1;
	s_seed = 5;
	s_run = 1;
	s_logs = 0;
	R.state = 0;
	R.piece = (m == M_PIECES ? 32 : ASK) * KB;
	int async = m == M_ASYNC || m == M_ASYNC_UP;
	sceIoRemove(s_logpath);
	R.fd = sceIoOpen("disc/IMAGE.BIN", PSP_O_RDONLY, 0);   /* every way starts with a new handle */
	if (async) {
		fd = R.fd;
		if (m == M_ASYNC_UP && fd >= 0 && sceIoChangeAsyncPriority(fd, 0x18) < 0) { psb_log("X,stream: priority refused\n"); s_bad++; }
	}
	int threads = m == M_BELOW || m == M_ABOVE || m == M_PIECES || m == M_LOGTHREAD || m == M_LOGGAME;
	if (threads) {
		th = sceKernelCreateThread("reader", reader, m == M_BELOW ? 0x30 : 0x18, 0x2000, PSP_THREAD_ATTR_USER, NULL);
		if (th >= 0 && sceKernelStartThread(th, 0, NULL) < 0) { sceKernelDeleteThread(th); th = -1; }
	}
	if (m == M_LOGTHREAD) {
		lt = sceKernelCreateThread("logger", logger, 0x40, 0x2000, PSP_THREAD_ATTR_USER, NULL);
		if (lt >= 0 && sceKernelStartThread(lt, 0, NULL) < 0) { sceKernelDeleteThread(lt); lt = -1; }
	}
	if ((threads && th < 0) || (m == M_LOGTHREAD && lt < 0) || R.fd < 0) {
		psb_log("X,stream: cannot start %s (file %08X)\n", MODE[m], (unsigned)R.fd);
		s_bad++;
		n = 0;
	}
	sceDisplayWaitVblankStart();
	uint32_t shown = sceDisplayGetVcount(), first = shown;
	for (uint32_t i = 0; i < n && !psb_exit; i++) {
		uint32_t t0 = psb_us();
		if (fd >= 0 && R.state == 1) {
			SceInt64 res = 0;
			int r = sceIoPollAsync(fd, &res);
			if (r <= 0) { R.ok = r == 0 && res == ASK * KB; R.state = 2; }
		}
		if (R.state == 2) {                                /* the game sees it at the start of a picture */
			if (!R.ok) { psb_log("X,stream: read failed\n"); s_bad++; break; }
			wait[got++ % 64] = t0 - t_ask;
			if (!right(s_buf, R.lsn, ASK / 2, MODE[m])) break;
			R.state = 0;
			t0 = psb_us();                             /* the check is not the game's work */
		}
		if (m != M_NONE && m != M_NONE2 && i % 3 == 0) {
			lsn = rnd(IMG_SECT - ASK / 2);             /* also when busy: every way sees the same places */
			if (R.state) stuck++;
			else {
				R.lsn = lsn;
				t_ask = psb_us();
				asked++;
				R.state = 1;
				if (m == M_GAME) { R.ok = read_at(R.fd, lsn, s_buf, ASK * KB); R.state = 2; }
				else if (fd >= 0) {
					if (sceIoLseek(fd, (SceOff)lsn * SECT, PSP_SEEK_SET) < 0 || sceIoReadAsync(fd, s_buf, ASK * KB) < 0) { R.ok = 0; R.state = 2; }
				} else sceKernelSignalSema(s_ask, 1);
			}
		}
		if (m == M_LOGGAME && i % 15 == 7) { if (write_log()) s_logs++; }
		work(load * 1000);
		busy[i] = psb_us() - t0;
		do sceDisplayWaitVblankStart(); while (sceDisplayGetVcount() - shown < 2);
		uint32_t v = sceDisplayGetVcount();
		if (v - shown > 2) late++;
		shown = v;
	}
	/* let the last read end before its thread and file go */
	if (fd >= 0) { SceInt64 res; if (R.state == 1) sceIoWaitAsync(fd, &res); }
	for (int i = 0; i < 300 && threads && R.state == 1; i++) sceKernelDelayThread(10000);
	s_run = 0;
	if (th >= 0) { sceKernelSignalSema(s_ask, 1); sceKernelWaitThreadEnd(th, NULL); sceKernelDeleteThread(th); }
	if (lt >= 0) { sceKernelWaitThreadEnd(lt, NULL); sceKernelDeleteThread(lt); }
	if (R.fd >= 0) sceIoClose(R.fd);
	if (psb_exit || !n) return;
	if (m == M_LOGTHREAD) psb_log("logs written by the thread: %u\n", (unsigned)s_logs);
	if (((m == M_LOGTHREAD) || (m == M_LOGGAME && !SMOKE)) && !s_logs) { psb_log("X,stream: no log written (%08X)\n", (unsigned)s_logerr); s_bad++; }
	uint32_t g = got < 64 ? got : 64, vb = shown - first;
	qsort(busy, n, 4, cmp_u);
	qsort(wait, g, 4, cmp_u);
	psb_log("V,%u,%s,%.2f,%.2f,%.2f,%u,%.2f,%.1f,%.1f,%u,%u\n", (unsigned)load, MODE[m], busy[n / 2] / 1000.0, busy[n * 9 / 10] / 1000.0, busy[n - 1] / 1000.0,
	        (unsigned)late, 59.94 * n / vb, g ? wait[g / 2] / 1000.0 : 0, g ? wait[g - 1] / 1000.0 : 0, (unsigned)asked, (unsigned)stuck);
}
static void part_stream(void)
{
	s_ask = sceKernelCreateSema("ask", 0, 0, 10, NULL);
	if (s_ask < 0) { psb_log("X,no semaphore\n"); s_bad++; return; }
	psb_log("\nH,CPU work ms,how,picture ms: median,90 %%,most,late pictures,pictures a second,data after ms: median,most,asked,not asked: still busy\n");
	for (uint32_t l = 20; l <= 30 && !psb_exit; l += 10) {
		for (int m = 0; m < NMODE && !psb_exit; m++) stream(m, l);
		pspDebugScreenPrintf(".");
	}
}

int main(int argc, char **argv)
{
	psb_start(argc, argv, "discportbench");
	const char *sl = argc > 0 ? strrchr(argv[0], '/') : NULL;
	snprintf(s_logpath, sizeof s_logpath, "%.*sdisc/LOG.TMP", sl ? (int)(sl - argv[0]) + 1 : 0, sl ? argv[0] : "");
	psb_say("DISCPORTBENCH b" STR(BUILD_NUM) " - a PS2 disc on the Memory Stick\n");
	psb_log("model %d\n", kuKernelGetModel());
	psb_ark_report();
	if (!psb_clock_report("start") && !psb_emulator) s_bad++;
	psb_fpu_init(0);
	psb_say("Do not press HOME, do not sleep. The first start writes 270 MB of test\ndata (half a minute), then a minute and a half.\n");
	uint32_t t0 = psb_us();
	if (!make_disc() || (s_image = sceIoOpen("disc/IMAGE.BIN", PSP_O_RDONLY, 0)) < 0) {
		psb_say("cannot write the test data (card full?)\n");
		s_bad++;
	} else {
		part_layout();
		if (!psb_exit) part_seek();
		if (!psb_exit) part_size();
		if (!psb_exit) part_stream();
		sceIoClose(s_image);
	}
	if (!psb_clock_report("end") && !psb_emulator) s_bad++;
	psb_say("\ntotal %u s, wrong results: %d\n", (unsigned)((psb_us() - t0) / 1000000), s_bad);
	psb_log("END,%s\n", psb_exit ? "aborted" : "complete");
	psb_finish();
	return 0;
}
