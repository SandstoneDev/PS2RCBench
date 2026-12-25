/* line_trace_sim funcs.bin train1.rel train2.rel test.rel... - the cache model on a trace of executed addresses.
 * .rel: u32 = (offset / 4) << 6 | instructions. funcs.bin: u32 n, then n pairs offset, bytes, sorted.
 * Orders are made from the first two traces and tested on the others. 16 KB, 2 ways, 64-byte lines, LRU; and the same
 * 256 lines fully associative (LRU), for the misses no order can avoid. MIT licence.  gcc -O2 line_trace_sim.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef uint32_t u32;
static u32 n, *fo, *fs, *owner, words;                       /* owner: function of every word, or n */
static u32 *load(const char *p, long *cnt)
{
	FILE *h = fopen(p, "rb");
	if (!h) { perror(p); exit(1); }
	fseek(h, 0, SEEK_END); long b = ftell(h); rewind(h);
	u32 *d = malloc((size_t)b + 4);
	if (fread(d, 1, (size_t)b, h) != (size_t)b) exit(1);
	fclose(h); *cnt = b / 4;
	return d;
}
static void place(const u32 *ord, u32 align, u32 *pos)
{
	u32 at = 0;
	for (u32 i = 0; i < n; i++) { at = (at + align - 1) & ~(align - 1); pos[ord[i]] = at; at += fs[ord[i]]; }
}
static double run(const u32 *t, long c, const u32 *pos, double *full)
{
	u32 a[128], b[128]; uint64_t instr = 0, miss = 0, fm = 0;
	memset(a, 255, sizeof a); memset(b, 255, sizeof b);
	/* fully associative LRU: list over lines */
	static u32 *nx, *pv; static uint8_t *in; const u32 L = 1u << 19;
	if (full) { free(nx); free(pv); free(in); nx = malloc((L + 1) * 4); pv = malloc((L + 1) * 4); in = calloc(L + 1, 1); nx[L] = pv[L] = L; }
	u32 used = 0, last = ~0u;
	for (long i = 0; i < c; i++) {
		u32 w = t[i] >> 6, k = t[i] & 63, f = w < words ? owner[w] : n;
		u32 o = f < n ? pos[f] + 4 * w - fo[f] : 4 * w + (64u << 20) / 4;   /* outside every function: stays apart */
		instr += k;
		for (u32 l = o >> 6; l <= (o + 4 * k - 4) >> 6; l++) {
			u32 s = l & 127;
			if (a[s] != l) { if (b[s] != l) miss++; b[s] = a[s]; a[s] = l; }
			if (!full || l == last) continue;
			last = l; u32 x = l & (L - 1);
			if (in[x]) { nx[pv[x]] = nx[x]; pv[nx[x]] = pv[x]; }
			else {
				fm++; in[x] = 1;
				if (++used > 256) { u32 z = pv[L]; pv[L] = pv[z]; nx[pv[z]] = L; in[z] = 0; used--; }
			}
			nx[x] = nx[L]; pv[x] = L; pv[nx[L]] = x; nx[L] = x;
		}
	}
	if (full) *full = 1000.0 * fm / instr;
	return 1000.0 * miss / instr;
}
int main(int c, char **v)
{
	long k; u32 *fb = load(v[1], &k);
	n = fb[0]; fo = malloc(n * 4); fs = malloc(n * 4);
	for (u32 i = 0; i < n; i++) { fo[i] = fb[1 + 2 * i]; fs[i] = fb[2 + 2 * i]; }
	words = (fo[n - 1] + fs[n - 1]) / 4; owner = malloc(words * 4);
	for (u32 i = 0; i < words; i++) owner[i] = n;
	for (u32 i = 0; i < n; i++) for (u32 j = fo[i] / 4; j < (fo[i] + fs[i]) / 4; j++) owner[j] = i;
	u32 *id = malloc(n * 4), *fu = malloc(n * 4), *rn = malloc(n * 4), m = 0; uint8_t *seen = calloc(n + 1, 1);
	for (int j = 2; j < 4; j++) {
		u32 *t = load(v[j], &k);
		for (long i = 0; i < k; i++) { u32 w = t[i] >> 6, f = w < words ? owner[w] : n; if (f < n && !seen[f]) { seen[f] = 1; fu[m++] = f; } }
		free(t);
	}
	printf("%u functions, %u executed in the training windows\n", n, m);
	for (u32 i = 0; i < n; i++) { id[i] = rn[i] = i; if (!seen[i]) fu[m++] = i; }
	u32 r = 12345;
	for (u32 i = n - 1; i; i--) { r = r * 1103515245u + 12345u; u32 j = (r >> 8) % (i + 1), x = rn[i]; rn[i] = rn[j]; rn[j] = x; }
	u32 *P[5]; for (int i = 0; i < 5; i++) P[i] = malloc(n * 4);
	memcpy(P[0], fo, n * 4); place(id, 64, P[1]); place(fu, 4, P[2]); place(fu, 64, P[3]); place(rn, 4, P[4]);
	const char *N[] = { "current", "current +64", "first use", "first use +64", "random" };
	for (int j = 4; j < c; j++) {
		u32 *t = load(v[j], &k); double full = 0, base = 0; uint64_t out = 0;
		for (long i = 0; i < k; i++) out += (t[i] >> 6) >= words || owner[t[i] >> 6] == n;
		printf("%s: %ld pieces, %.2f %% outside the functions\n", strrchr(v[j], '/') + 1, k, 100.0 * out / k);
		for (int o = 0; o < 5; o++) {
			double x = run(t, k, P[o], o ? NULL : &full);
			if (!o) base = x;
			printf("  %-14s %6.2f per 1000 instructions  %+6.1f %%\n", N[o], x, 100 * (x / base - 1));
		}
		printf("  %-14s %6.2f\n", "no conflicts", full);
		free(t); fflush(stdout);
	}
	return 0;
}
