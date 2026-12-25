/* 4 batches: 4 KB of records copied to the scratchpad, 3 passes over them there, copied back. Between the passes the code
   reads one word a line from `pb` bytes of other data: what else the function has in the D-cache. */
K uint32_t NAME(R5900Ctx *c, R5900Mem m, uint32_t src, uint32_t dst, uint32_t pa, uint32_t pb)
{
	uint32_t sum = 0;
	(void)c;
	for (int b = 0; b < 4; b++, src += 4096, dst += 4096) {
#ifdef INPLACE
		uint32_t w = dst;
#else
		uint32_t w = 0x70000000u;
		for (uint32_t i = 0; i < 4096; i += 16) {
			uint32_t x = RL(src + i, 0), y = RL(src + i, 4), z = RL(src + i, 8), t = RL(src + i, 12);
			SS(w + i, 0, x); SS(w + i, 4, y); SS(w + i, 8, z); SS(w + i, 12, t);
		}
#endif
		for (int p = 0; p < 3; p++) {
			uint32_t a = w;
			for (int i = 0; i < 64; i++, a += 64) {
				uint32_t x = SL(a, 0) + SL(a, 16), y = SL(a, 4) + SL(a, 20), z = SL(a, 8) + SL(a, 24);
				x ^= y >> 3; y += z; z ^= x << 2;
				SS(a, 32, x); SS(a, 36, y); SS(a, 40, z);
				sum += x + y + z;
			}
			for (uint32_t i = 0; i < pb; i += 64) sum += RL(pa + i, 0);
		}
#ifndef INPLACE
		for (uint32_t i = 0; i < 4096; i += 16) {
			uint32_t x = SL(w + i, 0), y = SL(w + i, 4), z = SL(w + i, 8), t = SL(w + i, 12);
			RS(dst + i, 0, x); RS(dst + i, 4, y); RS(dst + i, 8, z); RS(dst + i, 12, t);
		}
#endif
	}
	return sum;
}
#undef NAME
#undef RL
#undef RS
#undef SL
#undef SS
#undef INPLACE
