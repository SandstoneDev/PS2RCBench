# SNDBENCH b1, PSP-3008 (model 8), 333 MHz, 2026-12-24

Two complete runs, 0 wrong results in both, clock loop 30 262 / 30 261 us at the start and 30 290 / 30 235 at the end. The
runs differ by at most 0.2 %. All rows: [tables.md](tables.md). What is measured: [bench README](../../../sndbench/README.md).

**Precision.** 1.3 % at 24 voices, 2 % at 8, 3 % for the decoder alone. In some segments a system interrupt of about 35 000 cycles (0.1 ms) falls into the
measurement, in the control or in the case. It adds up to 35 cycles a frame to a row. Differences below that say nothing;
such rows are marked "noisy" in the log.

"ms" = the CPU time for 1/30 s of sound (1600 frames of 48 kHz).

## Voices

ms, 256-frame chunks:

| voices, sounds | PS2RC engine | integer, voice by voice | VFPU, voice by voice |
|---|---|---|---|
| 8, 22 kHz | 4.43 | 2.30 | 1.44 |
| 16, 22 kHz | 8.36 | 4.18 | 2.80 |
| 24, 22 kHz | 12.3 to 12.4 | 6.09 | 3.78 |
| 48, 22 kHz | 24.2 | 11.9 | 7.44 |
| 8, 48 kHz | 5.59 | 2.76 | 1.83 |
| 24, 48 kHz | 15.9 | 7.43 | 4.93 |
| 48, 48 kHz | 31.2 | 14.6 | 9.57 |

- A sounding 22 kHz voice costs about 0.50 ms in the engine, 0.24 ms in the integer renderer, 0.15 ms with the VFPU.
- The integer renderer gives the engine's samples bit for bit and halves the time (-48 to -53 %). It decodes what the
  chunk needs, then resamples, then adds, instead of asking after every sample whether the block has ended.
- The VFPU renderer saves 67 to 69 %. Its samples differ by up to 38 of 32768 and it does not clamp inside the decoder.
- Both handle only voices with constant volume and envelope. Others need the engine's general path.
- The decoder alone, cycles a sample: engine 31.6, integer 19.5, VFPU 16.2.

## What else changes the engine's price

- Moving volumes or a falling envelope, 24 voices: within 3 % of constant ones.
- Chunk size, 24 voices, against 256 frames: 128 +2 %, 64 +5 to 6 %, 32 +13 %. The faster renderers suffer more from 64: integer
  +14 %, VFPU +32 %.
- 48 voices sound, only the loudest 24 are mixed: -40 %; the loudest 16: -54 % (11.1 ms). That is more than 16 voices alone
  (8.4 ms), because the others are still decoded.
- Nearest sample instead of linear: -7 %. Output at 44.1 kHz: +2 % a frame, but 8 % fewer frames.
- Positions and envelopes without samples, 48 voices: 0.91 ms. No voice at all: 0.50 ms.

## Media Engine

| 256-frame chunks, 22 kHz | main CPU, ms | ME, ms |
|---|---|---|
| 8 voices | 4.43 | 4.46 |
| 24 voices | 12.4 | 12.3 |
| 48 voices | 24.2 | 24.0 |

- The ME renders the same samples at the main CPU's speed (within 1 %).
- They hardly disturb each other. While the main CPU did nothing but memory loads that miss, the ME lost 0.1 to 0.3 %, and
  a load of the main CPU took 74.7 to 75.1 cycles instead of 74.6 to 74.7.
- One command costs the main CPU about 9 800 cycles (0.03 ms): the write-back of its whole D-cache and the invalidation of
  the samples. At one command per 256 frames that is 0.18 ms per 1/30 s. Refilling its cache afterwards is not in this number.
- From 8 to 48 voices the ME's counter advances 332 cycles per microsecond: the ME runs at the main CPU's clock.
- A game reads voice positions and ends. If the main CPU keeps them itself, add the 0.91 ms above (48 voices).

## Sound banks from the Memory Stick

1 MB, read again and again from this program's own file:

| piece | time | CPU left to a game thread below the loader | CPU time taken by 1 MB |
|---|---|---|---|
| 4 KB | 104 ms | 67 % | 34 ms |
| 16 KB | 100 ms | 70 % | 30 ms |
| 64 KB | 79 ms | 86.5 % | 11 ms |

- The game thread's longest pause was 0.63 to 0.64 ms for every piece size.
- A loader below the game's thread runs only while the game waits. With 1 ms of waiting after every 15 ms of work it got
  0.8 MB/s with 4 and 16 KB pieces and 1.95 MB/s with 64 KB, and the game kept 99 % of its working time.
- One card, one small file that is probably read in one run of sectors. Not a figure for other cards or scattered files.

## Recipe

1. Render on the Media Engine: the main CPU pays about 0.2 ms per 1/30 s for the commands, plus up to 0.9 ms if it tracks the voices.
2. On either CPU, split the voices: constant volume and envelope go to a voice-by-voice renderer (half the time, same bits).
3. On the main CPU the VFPU version is the cheapest: 24 voices at 22 kHz in 3.8 ms instead of 12.4. The ME has no VFPU.
4. Use chunks of 256 frames. 64 costs 5 % in the engine and up to 32 % in fast code.
5. Load banks in 64 KB pieces in a thread of their own.

Not measured: a real game's voices (how many sound, how many have constant volume), the integer renderer on the ME, the
command ring between the CPUs, reverb, the audible difference of the VFPU version, sound beside a real game's load.
