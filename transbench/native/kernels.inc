/* TRANSBENCH native floor: the ten kernels written directly in C, one clone per inclusion (NM(x) = name of clone I).
   Same input, same output, same work as the guest code; host pointers instead of guest addresses where possible.
   Arguments: the RAM window and the kernel's guest arguments a0-a2. */
#if NK == 0
PSB_NOIPA uint32_t NM(list)(uint8_t *ram, uint32_t a0, uint32_t a1, uint32_t a2)
{
	(void)a2;
	const NNode *n = (const NNode *)(ram + a0);
	uint32_t s = 0;
	for (;;) {
		if (n->key < (int32_t)a1 && (n->flags & 1)) s += n->val;
		if (!n->next) return s;
		n = (const NNode *)(ram + n->next);
	}
}
#elif NK == 1
PSB_NOIPA uint32_t NM(upd)(uint8_t *ram, uint32_t a0, uint32_t a1, uint32_t a2)
{
	(void)a2;
	NUpd *p = (NUpd *)(ram + a0);
	uint32_t s = 0;
	for (int i = 0; i < 4; i++, p++) {
		uint32_t t = (p->a + a1) ^ (uint32_t)(p->b >> 3);
		p->oa = t;
		p->ob = (uint32_t)p->h << (p->sh & 31);
		p->oh = (uint16_t)(t >> 16);
		p->oc = p->sh;
		s += t;
	}
	return s;
}
#elif NK == 2
PSB_NOIPA uint32_t NM(copy)(uint8_t *ram, uint32_t a0, uint32_t a1, uint32_t a2)
{
	(void)a2;
	const uint32_t *s = (const uint32_t *)(ram + a0);
	uint32_t *d = (uint32_t *)(ram + a1), *e = d + 128;
	do {
		uint32_t a = s[0], b = s[1], c = s[2], f = s[3], g = s[4], h = s[5], i = s[6], j = s[7];
		d[0] = a; d[1] = b; d[2] = c; d[3] = f; d[4] = g; d[5] = h; d[6] = i; d[7] = j;
		s += 8; d += 8;
	} while (d != e);
	return a1 + 512;
}
#elif NK == 3
PSB_NOIPA uint32_t NM(mmi)(uint8_t *ram, uint32_t a0, uint32_t a1, uint32_t a2)
{
	(void)a2;
	const int32_t *s = (const int32_t *)(ram + a0);
	int32_t *d = (int32_t *)(ram + a1);
	for (int i = 0; i < 4; i++, s += 8, d += 8) {
		int32_t t2[2], t4[4];
		for (int k = 0; k < 4; k++) {
			int32_t a = s[k], b = s[4 + k], v = a > b ? (int32_t)((uint32_t)a + (uint32_t)b) : 0;
			if (k < 2) t2[k] = v;
			t4[k] = (int32_t)((uint32_t)b << 2);
			d[k] = v ^ a;
		}
		int32_t t6[4] = { s[0], s[1], t2[0], t4[0] };
		for (int k = 0; k < 4; k++) {
			int32_t m = t6[k] > s[4 + k] ? t6[k] : s[4 + k];
			d[4 + k] = (int32_t)((uint32_t)m - (uint32_t)t4[k]);
		}
	}
	return a1 + 128;
}
#elif NK == 4
PSB_NOIPA uint32_t NM(mtx)(uint8_t *ram, uint32_t a0, uint32_t a1, uint32_t a2)
{
	const float *m = (const float *)(ram + a0), *v = (const float *)(ram + a1);
	float *o = (float *)(ram + a2);
	for (int i = 0; i < 4; i++, v += 4, o += 4) {
		float x = v[0], y = v[1], z = v[2];
		o[0] = m[0] * x + m[3] * y + m[6] * z + m[9];
		o[1] = m[1] * x + m[4] * y + m[7] * z + m[10];
		o[2] = m[2] * x + m[5] * y + m[8] * z + m[11];
	}
	return a2 + 64;
}
#elif NK == 5
PSB_NOIPA uint32_t NM(fpb)(uint8_t *ram, uint32_t a0, uint32_t a1, uint32_t a2)
{
	const float *s = (const float *)(ram + a0), *p = (const float *)(ram + a1);
	float *o = (float *)(ram + a2), sum = 0.0f, px = p[0], py = p[1], pz = p[2];
	uint32_t n = 0;
	for (int i = 0; i < 8; i++, s += 4, o += 2) {
		float dx = s[0] - px, dy = s[1] - py, dz = s[2] - pz, r = s[3];
		float d = dx * dx + dy * dy + dz * dz, q = r * r;
		if (!(q < d)) {
			float e = (r - __builtin_sqrtf(d)) / r;
			sum += e;
			n++;
			o[0] = e;
		}
		o[1] = d > q ? d : q;
	}
	o[0] = sum;
	return n;
}
#elif NK == 6
static PSB_NOIPA uint32_t NM(leaf1)(uint32_t *p, uint32_t a, uint32_t b) { return (p[0] + (a << 2)) ^ b; }
static PSB_NOIPA uint32_t NM(leaf2)(uint32_t *p, uint32_t a, uint32_t b) { uint32_t t = p[1] - a; p[2] = t; return t + b; }
static PSB_NOIPA uint32_t NM(mid)(uint32_t *p, uint32_t a, uint32_t b) { return NM(leaf2)(p, NM(leaf1)(p, a, b), b); }
PSB_NOIPA uint32_t NM(call)(uint8_t *ram, uint32_t a0, uint32_t a1, uint32_t a2)
{
	(void)a1; (void)a2;
	uint32_t *p = (uint32_t *)(ram + a0), s = 0;
	for (int i = 4; i > 0; i--, p += 4) s += NM(mid)(p, (uint32_t)i, s);
	return s;
}
#elif NK == 7
static PSB_NOIPA uint32_t NM(h0)(uint32_t *p, uint32_t s) { return p[3] = s + p[1]; }
static PSB_NOIPA uint32_t NM(h1)(uint32_t *p, uint32_t s) { return p[3] = s ^ p[2]; }
static PSB_NOIPA uint32_t NM(h2)(uint32_t *p, uint32_t s) { return p[3] = s - p[1]; }
static PSB_NOIPA uint32_t NM(h3)(uint32_t *p, uint32_t s) { return p[3] = s | p[2]; }
static uint32_t (*const NM(hs)[4])(uint32_t *, uint32_t) = { NM(h0), NM(h1), NM(h2), NM(h3) };
PSB_NOIPA uint32_t NM(ind)(uint8_t *ram, uint32_t a0, uint32_t a1, uint32_t a2)
{
	(void)a1; (void)a2;
	uint32_t *p = (uint32_t *)(ram + a0), s = 0;
	for (int i = 0; i < 8; i++, p += 4) s = NM(hs)[p[0]](p, s);
	return s;
}
#elif NK == 8
PSB_NOIPA uint32_t NM(sw)(uint8_t *ram, uint32_t a0, uint32_t a1, uint32_t a2)
{
	(void)a1; (void)a2;
	const uint32_t *p = (const uint32_t *)(ram + a0);
	uint32_t s = 0;
	for (int i = 0; i < 8; i++, p += 4) {
		uint32_t v = p[1];
		switch (p[0]) {
		case 0: s += v; break;
		case 1: s ^= v; break;
		case 2: s -= v << 1; break;
		case 3: s = ~(s | v); break;
		}
	}
	return s;
}
#elif NK == 9
PSB_NOIPA uint32_t NM(i64)(uint8_t *ram, uint32_t a0, uint32_t a1, uint32_t a2)
{
	(void)a2;
	const uint8_t *s = ram + a0;
	uint8_t *d = ram + a1;
	uint32_t v = 0;                               /* only the low word of the 64-bit sum is returned */
	for (int32_t n = 4; n > 0; n--, s += 24, d += 16) {
		uint64_t t = ((const NU64 *)s)->v + *(const uint64_t *)(s + 13);
		uint32_t b = (uint32_t)(t >> 16) & 0xFFu;
		v += (uint32_t)t + (b * (uint32_t)n) % (b + 3u);
		((NU64 *)d)->v = t;
	}
	return v;
}
#endif
#undef NM
#undef I
