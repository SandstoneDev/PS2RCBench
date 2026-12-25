PSB_NOIPA void NM(R5900Ctx *c)
{
	const fa *restrict s = (const fa *)(c->ram + c->r[4].w[0]);
	fa *restrict d = (fa *)(c->ram + c->r[5].w[0]);
	const fa *restrict m = (const fa *)(c->ram + (c->r[6].w[0] & 0xFFFF));
	(void)m;
#if VK == 0
	for (int n = 0; n < 16; n++, s += 4, d += 4) {
		float x = s[0], y = s[1], z = s[2], w = s[3];
		for (int k = 0; k < 4; k++) d[k] = m[k] * x + m[4 + k] * y + m[8 + k] * z + m[12 + k] * w;
	}
#elif VK == 1
	for (int n = 0; n < 4; n++, s += 32, d += 16)
		for (int j = 0; j < 4; j++) {
			float x = s[16 + 4 * j], y = s[17 + 4 * j], z = s[18 + 4 * j], w = s[19 + 4 * j];
			for (int k = 0; k < 4; k++) d[4 * j + k] = s[k] * x + s[4 + k] * y + s[8 + k] * z + s[12 + k] * w;
		}
#elif VK == 2
	for (int n = 0; n < 8; n++, s += 8, d += 4) {
		float x = s[0], y = s[1], z = s[2];
		for (int k = 0; k < 3; k++) d[k] = s[4 + k] * (m[k] * x + m[4 + k] * y + m[8 + k] * z + m[12 + k]);
		d[3] = s[7];
	}
#elif VK == 3
	float dt = u2f(c->r[6].w[0]);
	for (int n = 0; n < 16; n++, s += 12, d += 8) {
		for (int k = 0; k < 3; k++) { float v = s[4 + k] + s[8 + k] * dt; d[4 + k] = v; d[k] = s[k] + v * dt; }
		d[3] = s[3];
		d[7] = s[7];
	}
#elif VK == 4
	for (int n = 0; n < 16; n++, s += 8, d++) {
		float x = s[0] - s[4], y = s[1] - s[5], z = s[2] - s[6];
		*d = __builtin_sqrtf(x * x + y * y + z * z);
	}
#endif
	c->r[2].d[0] = (uint64_t)(int64_t)(int32_t)((uint8_t *)d - c->ram);
}
