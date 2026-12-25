/* SNDBENCH: synthetic sounds, the CPU cases, and their check against the engine's own reference loops (x_ref) */
#include <string.h>
#include "psb.h"
#include "snd.h"
uint8_t g_ram[SPURAM] PSB_ALIGN64;
Spu2 g_spu PSB_ALIGN64;
int16_t g_out[2 * FRAMES] PSB_ALIGN64;
Case sn_case[MAXCASES];
int sn_count;
static Spu2 s_refspu;
static FVoice s_f[SPU2_VOICES] PSB_ALIGN64;
static struct { int id; int16_t out[2 * FRAMES]; uint32_t st[SPU2_VOICES][2]; } s_ref[2];
static int16_t s_pcm[BLOCKS * 28] PSB_ALIGN64;
static float s_fpcm[BLOCKS * 28] PSB_ALIGN64;
#define SND 0x10000                          /* 16 sounds of 8 KB */
#define SNDLEN 0x2000

/* ---- 16 sounds of 512 blocks: two triangle waves, a decaying noise; encoded with the filter that fits best */
void sn_make_ram(void)
{
	static const int16_t F[5][2] = { { 0, 0 }, { 60, 0 }, { 115, -52 }, { 98, -55 }, { 122, -60 } };
	uint32_t rng = 12345;
	memset(g_ram, 0, sizeof g_ram);
	for (uint32_t n = 0; n < 16; n++) {
		int32_t h1 = 0, h2 = 0;
		uint32_t t = 0, p1 = 300 + n * 137, p2 = 911 + n * 401;
		for (uint32_t b = 0; b < SNDLEN / 16; b++) {
			int32_t in[28], best = 0x7FFFFFFF;
			uint8_t *o = g_ram + SND + n * SNDLEN + b * 16;
			for (int i = 0; i < 28; i++, t++) {
				int32_t a = (int32_t)(t * p1 & 0xFFFF) - 32768, c = (int32_t)(t * p2 & 0xFFFF) - 32768;
				rng = rng * 1664525u + 1013904223u;
				a = (a < 0 ? -a : a) - 16384;
				c = (c < 0 ? -c : c) - 16384;
				in[i] = a / 2 + c / 4 + ((int32_t)(rng >> 18) - 8192) * (int32_t)(n + 1) / 32;
			}
			for (int f = 0; f < 5; f++) {
				int32_t o1 = h1, o2 = h2, peak = 0, err = 0;
				uint8_t nib[28];
				int sh = 12;
				for (int i = 0; i < 28; i++) {               /* open loop: how large does the residual get */
					int32_t r = in[i] - ((o1 * F[f][0] + o2 * F[f][1] + 32) >> 6);
					if (r < 0) r = -r;
					if (r > peak) peak = r;
					o2 = o1;
					o1 = in[i];
				}
				while (sh > 0 && (28672 >> sh) < peak) sh--;
				o1 = h1;
				o2 = h2;
				for (int i = 0; i < 28; i++) {
					int32_t pr = (o1 * F[f][0] + o2 * F[f][1] + 32) >> 6, q = ((in[i] - pr) * (1 << sh) + 2048) >> 12, y;
					q = q < -8 ? -8 : q > 7 ? 7 : q;
					y = (q * 4096 >> sh) + pr;
					y = y < -32768 ? -32768 : y > 32767 ? 32767 : y;
					nib[i] = (uint8_t)(q & 15);
					err += y > in[i] ? y - in[i] : in[i] - y;
					o2 = o1;
					o1 = y;
				}
				if (err >= best) continue;
				best = err;
				o[0] = (uint8_t)(f << 4 | sh);
				for (int i = 0; i < 14; i++) o[2 + i] = (uint8_t)(nib[2 * i] | nib[2 * i + 1] << 4);
			}
			o[1] = b == 0 ? 6 : b == SNDLEN / 16 - 1 ? 3 : 2;
			int16_t d[28];
			spu2_adpcm_block(o, d, &h1, &h2);
		}
	}
	mx_tables();
}

/* the first n voices sound: other sounds and places, a little detuned, quiet enough not to clip all the time */
void sn_voices(Spu2 *s, uint32_t n, int kind, uint32_t pitch)
{
	spu2_init(s, g_ram);
	for (uint32_t i = 0; i < n; i++) {
		uint32_t vi = i * 48 / n, a = SND + i % 16 * SNDLEN;
		Spu2Voice *v = &s->v[vi];
		spu2_set_addr(s, vi, 0, a + (i * 37 % 480) * 16);
		spu2_set_param(s, vi, 2, (uint16_t)(pitch + i % 5 * (pitch >> 7)));
		spu2_set_param(s, vi, 0, (uint16_t)(0x500 + i * 97 % 0x700));
		spu2_set_param(s, vi, 1, (uint16_t)(0x500 + i * 61 % 0x700));
		spu2_set_param(s, vi, 3, 0x000F);
		spu2_set_param(s, vi, 4, 0x1FC0);
		spu2_key_on(s, vi / 24, 1u << vi % 24);
		spu2_set_addr(s, vi, 1, a);
		v->phase = SPU2_ENV_SUSTAIN;                         /* skip the attack */
		v->env = 0x7FFF;
		if (kind == V_SWEEP) {                               /* both volumes rise slowly */
			spu2_set_param(s, vi, 0, 0x8000 | 18 << 2);
			spu2_set_param(s, vi, 1, 0x8000 | 19 << 2);
		} else if (kind == V_DECAY) spu2_set_param(s, vi, 4, 1 << 14 | 16 << 8);
	}
}

static int add(const char *g, const char *n, const char *v, int kern, int sub, int kind, uint32_t voices, uint32_t pitch, uint32_t chunk, uint32_t opt, int ctl)
{
	sn_case[sn_count] = (Case){ g, n, v, (uint8_t)kern, (uint8_t)sub, (uint8_t)kind, (uint8_t)voices, (uint16_t)(ctl < 0 ? sn_count : ctl),
	                            (uint16_t)(kern == K_ADPCM ? 16 : 1), pitch, chunk, opt, kern == K_ADPCM ? BLOCKS * 28 : FRAMES };
	return sn_count++;
}
void sn_build(void)
{
	static const uint8_t N[4] = { 8, 16, 24, 48 };
	int k;
	sn_count = 0;
	add("empty", "empty", "-", K_EMPTY, 0, 0, 0, 0, 256, 0, -1);
	k = add("adpcm", "decode", "engine", K_ADPCM, 0, 0, 0, 0, 0, 0, -1);
	add("adpcm", "decode", "integer", K_ADPCM, 1, 0, 0, 0, 0, 0, k);
	add("adpcm", "decode", "vfpu", K_ADPCM, 2, 0, 0, 0, 0, 0, k);
	for (int p = 0; p < 2; p++)
		for (int i = 0; i < 4; i++) {
			uint32_t pt = p ? 0x1000 : 0x755;                    /* 48 kHz and 22 kHz sounds */
			const char *nm = p ? "48 kHz sounds" : "22 kHz sounds";
			k = add("voices", nm, "engine", K_ENGINE, 0, V_HOLD, N[i], pt, 256, 0, -1);
			add("voices", nm, "integer", K_MIX, 0, V_HOLD, N[i], pt, 256, 0, k);
			add("voices", nm, "vfpu", K_MIXV, 0, V_HOLD, N[i], pt, 256, 0, k);
		}
	k = add("engine", "volumes", "constant", K_ENGINE, 0, V_HOLD, 24, 0x755, 256, 0, -1);
	add("engine", "volumes", "sweeping", K_ENGINE, 0, V_SWEEP, 24, 0x755, 256, 0, k);
	add("engine", "volumes", "envelope falling", K_ENGINE, 0, V_DECAY, 24, 0x755, 256, 0, k);
	k = add("engine", "chunk", "256", K_ENGINE, 0, V_HOLD, 24, 0x755, 256, 0, -1);
	add("engine", "chunk", "128", K_ENGINE, 0, V_HOLD, 24, 0x755, 128, 0, k);
	add("engine", "chunk", "64", K_ENGINE, 0, V_HOLD, 24, 0x755, 64, 0, k);
	add("engine", "chunk", "32", K_ENGINE, 0, V_HOLD, 24, 0x755, 32, 0, k);
	add("engine", "chunk", "integer 64", K_MIX, 0, V_HOLD, 24, 0x755, 64, 0, k);
	add("engine", "chunk", "vfpu 64", K_MIXV, 0, V_HOLD, 24, 0x755, 64, 0, k);
	k = add("engine", "48 sounding", "all mixed", K_ENGINE, 0, V_HOLD, 48, 0x755, 256, 0, -1);
	add("engine", "48 sounding", "loudest 24", K_ENGINE, 0, V_HOLD, 48, 0x755, 256, 24, k);
	add("engine", "48 sounding", "loudest 16", K_ENGINE, 0, V_HOLD, 48, 0x755, 256, 16, k);
	add("engine", "48 sounding", "state only", K_ENGINE, 0, V_HOLD, 48, 0x755, 256, O_STATE, k);
	add("engine", "48 sounding", "nearest sample", K_ENGINE, 0, V_HOLD, 48, 0x755, 256, O_NEAREST, k);
	add("engine", "48 sounding", "output 44.1 kHz", K_ENGINE, 0, V_HOLD, 48, 0x755, 256, O_441, k);
	k = add("engine", "silent", "none sounds", K_ENGINE, 0, V_HOLD, 0, 0x755, 256, 0, -1);
}

static void prepare(const Case *c, Spu2 *s)
{
	sn_voices(s, c->voices, c->kind, c->pitch);
	s->mix_limit = c->opt & O_LIMIT;
	s->x_state_only = (c->opt & O_STATE) != 0;
	s->interp = c->opt & O_NEAREST ? SPU2_INTERP_NEAREST : SPU2_INTERP_LINEAR;
}
static void engine(const Case *c, Spu2 *s, int16_t *out, uint32_t frames, uint32_t chunk)
{
	for (uint32_t i = 0; i < frames; i += chunk, out += 2 * chunk)
		if (c->opt & O_441) spu2_render(s, out, chunk, 44100);
		else spu2_render48(s, out, chunk);
}
static void decode(int how)
{
	const uint8_t *p = g_ram + SND;
	int32_t a = 0, b = 0;
	static float h[4] PSB_ALIGN64;
	h[0] = h[1] = 0;
	for (int i = 0; i < BLOCKS; i++, p += 16)
		if (how == 0) spu2_adpcm_block(p, s_pcm + i * 28, &a, &b);
		else if (how == 1) mx_adpcm(p, s_pcm + i * 28, &a, &b);
		else mx_adpcm_vfpu(p, s_fpcm + i * 28, h);
}
static void render(const Case *c, uint32_t frames, uint32_t chunk)
{
	if (c->kern == K_ENGINE) engine(c, &g_spu, g_out, frames, chunk);
	else if (c->kern == K_MIX) for (uint32_t i = 0; i < frames; i += chunk) mx_render(&g_spu, g_out + 2 * i, chunk);
	else if (c->kern == K_MIXV) for (uint32_t i = 0; i < frames; i += chunk) mx_render_vfpu(&g_spu, s_f, g_out + 2 * i, chunk);
}
void sn_setup(const Case *c)
{
	if (c->kern == K_ADPCM) decode(c->sub);
	if (c->kern < K_ENGINE) return;
	prepare(c, &g_spu);
	if (c->kern == K_MIXV) mx_fvoices(&g_spu, s_f);
	memset(g_out, 0x55, sizeof g_out);
	render(c, WARM, c->chunk);
}
PSB_NOIPA void sn_run(const Case *c, uint32_t n)
{
	do {
		if (c->kern == K_ADPCM) decode(c->sub);
		else render(c, FRAMES, c->chunk);
	} while (--n);
}

static uint32_t dist(int32_t a, int32_t b) { return (uint32_t)(a > b ? a - b : b - a); }
/* one pass after the set-up is compared, so reps is 1 except for the decoder, which starts anew every pass */
int sn_verify(const Case *c, uint32_t *worst)
{
	int bad = 0;
	*worst = 0;
	if (c->kern == K_EMPTY) return 0;
	if (c->kern == K_ADPCM) {
		int32_t a = 0, b = 0;
		for (int i = 0; i < BLOCKS; i++) {
			int16_t d[28];
			spu2_adpcm_block(g_ram + SND + i * 16, d, &a, &b);
			for (int k = 0; k < 28; k++) {
				float f = s_fpcm[i * 28 + k];
				uint32_t e = dist(c->sub == 2 ? (int32_t)(f < 0 ? f - 0.5f : f + 0.5f) : s_pcm[i * 28 + k], d[k]);
				if (e > *worst) *worst = e;
			}
		}
		return *worst > (c->sub == 2 ? 64 : 0);
	}
	int id = (int)(c - sn_case) + 1, k = s_ref[0].id == id ? 0 : s_ref[1].id == id ? 1 : -1;
	if (k < 0) {
		k = sn_case[c->ctl].kern == c->kern && c->ctl == id - 1 ? 0 : 1;      /* 0: the control, 1: the case */
		prepare(c, &s_refspu);
		s_refspu.x_ref = 1;
		engine(c, &s_refspu, s_ref[k].out, WARM, WARM);
		engine(c, &s_refspu, s_ref[k].out, FRAMES, 256);
		for (int i = 0; i < SPU2_VOICES; i++) {
			s_ref[k].st[i][0] = spu2_get_nax(&s_refspu, i) | s_refspu.v[i].counter << 20;
			s_ref[k].st[i][1] = s_refspu.v[i].env_counter << 16 | spu2_get_envx(&s_refspu, i);
		}
		s_ref[k].id = id;
	}
	for (int i = 0; i < 2 * FRAMES; i++) {
		uint32_t e = dist(g_out[i], s_ref[k].out[i]);
		if (e > *worst) *worst = e;
	}
	for (int i = 0; i < SPU2_VOICES; i++)
		bad += s_ref[k].st[i][0] != (spu2_get_nax(&g_spu, i) | g_spu.v[i].counter << 20) || s_ref[k].st[i][1] != (g_spu.v[i].env_counter << 16 | spu2_get_envx(&g_spu, i));
	return bad + (*worst > (c->kern == K_MIXV ? 256 : 0));
}
