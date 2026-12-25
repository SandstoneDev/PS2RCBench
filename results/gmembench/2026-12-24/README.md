# GMEMBENCH, 2026-12-24

Build 1, EBOOT md5 `b06a3b54db1e0230299fb0dadee496ce`. Real PSP (`kuKernelGetModel` = 8), ARK `cpuclock:333`. Two runs, all
four logs complete, 0 wrong results; clock loop 30 265 / 30 267 us at the start, 30 257 / 30 290 us at the end (333 MHz =
about 30 250). All tables: [tables.md](tables.md). Means of the two runs, cycles at 333 MHz.

The runs differ by at most 1.6 %. The control rows A and C differ by up to 2.3 %, except in `fill-read` (up to 5.9 %).

## Where the guest window lies

Cycles per access. "Miss" = a random pointer chase over 256 KB, the other columns are 12 KB passes.

| memory | chase, in the cache (4 KB) | chase, miss | chase, uncached | read a word, uncached | write a word, uncached |
|---|---|---|---|---|---|
| RAM | 8.4 | 72.4 | 60.2 | 39.7 | 6.3 |
| volatile, 0x08400000 | 8.4 | 72.4 | 60.1 | 39.7 | 6.3 |
| VRAM | 8.4 | 43.2 | 40.8 | 31.2 | 8.3 |
| scratchpad | 8.4 | 35.3 (12 KB, cold) | 20.6 | 14.4 | 8.2 |

- In the cache all four are the same. Volatile memory is as fast as RAM in every case.
- A miss to VRAM is 40 % cheaper than to RAM; updating 64-byte records over 256 KB -37 %, sequential reading -14 %,
  writing -22 %. The GE was idle here. PSPBench measured that CPU access to VRAM while the GE draws slows the GE a lot.
- Uncached reading of words costs 6 times cached reading of the same large set (39.7 against 6.3), updating records 2.3 times.
- Sequential reading costs 6.3 cycles a word against 2.9 in the cache, writing 8.6 against 4.2.

## The PS2 scratchpad

Code that copies 4 KB to the scratchpad, makes 3 passes and copies back. Cycles per 64-byte record, by the amount of other
data read between the passes.

| variant | 0 | 4 KB | 8 KB | 16 KB |
|---|---|---|---|---|
| alias in guest RAM (PS2RC now) | 383 | 480 | 508 | 1268 |
| PSP scratchpad, known at translation | 376 | 406 | 496 | 1057 |
| PSP scratchpad, test on every access | 472 | 508 | 608 | 1168 |
| PSP scratchpad, uncached | 857 | 893 | 927 | 1200 |
| trapping accessors, call for 0x7000xxxx | 2222 | 2347 | 2392 | 3173 |
| no scratchpad: work in place | 95 | 162 | 232 | 814 |

- The PSP scratchpad gains 2-17 %, only when the translator knows the address. With a test on every access it loses
  6-23 % up to 8 KB and gains 8 % at 16 KB.
- Removing the copies is worth far more: -36 % to -75 %. On the PS2 they avoid slow memory; here they only add misses.
- The trapping accessors take 2.5-5.8 times the alias.

## Layout of objects (7 words read, 3 written)

Cycles per object, 1024 objects.

| layout | in order | random |
|---|---|---|
| 64 bytes, aligned | 115 | 114 |
| 48 bytes, packed | 91 | 138 |
| 64 bytes, across two lines | 114 | 195 |
| 256 bytes, used words in one line | 110 | 109 |
| 256 bytes, used words in four lines | 289 | 289 |
| structure of arrays | 110 | 543 |
| structure of arrays, arrays 8 KB apart | 839 | 839 |

- Lines touched decide, not the size: one line of a 256-byte object costs what a 64-byte object does.
- 128 objects of 64 bytes, all in the cache: 31 cycles. The same number at 256-byte spacing: 109, they overload the sets.
- Three or more arrays at a distance of a multiple of 8 KB evict each other on every access: 19 -> 223 cycles for 3 arrays,
  24 -> 298 for 4. Two are fine (2-way cache).
- The structure of arrays executes twice the instructions here: every guest address is masked separately.
- `lwl` + `lwr` instead of `lw`: 5.0 against 3.8 cycles, whether the address is aligned or not.

## Prefetch

`CACHE 0x1E` (Fill) works in user mode and does not stop the CPU by itself: with 64 additions between it and the load, 84.8
cycles against 142.0. **But the next load or store waits for it, even one that hits**: with 16-128 loads that hit in
between it was 3-6 % slower than no prefetch. In loops over objects and over sequential data it gained nothing (-0.2 % to
+0.5 % for objects). `load first` shows the same of a missing load: the CPU waits at once.

`CACHE 0x18` (Create Dirty Exclusive) before overwriting a whole line: writing -47 %, no read of the old contents.

`pref` was not tested: the assembler rejects it for this CPU.

## Copying and filling

Cycles per call; MB/s in brackets.

| | libc | words | VFPU | VFPU + 0x18 |
|---|---|---|---|---|
| copy 16 B, cached | 70 | 32 | 36 | - |
| copy 64 B, cached | 110 | 86 | 66 | 57 |
| copy 1 KB, cached | 1115 | 1166 | 591 | 657 |
| copy 64 B, cold | 252 | 229 | 206 | 125 |
| copy 4 KB, cold | 13 385 (102) | 13 909 (98) | 11 702 (117) | 7 653 (178) |
| copy 256 KB, cold | (102) | (99) | (117) | (179) |
| fill 4 KB, cold | 7 840 (174) | 7 571 (180) | 6 904 (198) | 2 581 (528) |

0x18 needs a 64-byte aligned destination and whole lines, otherwise it destroys the neighbours' data.

**DMAC: no speed from this bench.** The thread sleeps while the DMAC works, the CPU halts and its cycle counter stops, so
these rows are CPU time only: about 12 200 cycles (37 us) at 1 KB, 28 000 at 256 KB. PSPBench's elapsed times, RAM to RAM:
26 MB/s at 1 KB, 175 at 64 KB, 189 at 256 KB. VFPU + 0x18 (179 at every size from 4 KB) is therefore close to it; the
DMAC leaves the CPU free.

## Not measured

- Anything with the GE, the Media Engine or the DMAC using the memory at the same time.
- Elapsed DMAC time (above) and `pref`.
- Cache misses in the prefetch part: the counter window is closed before the log is written, that part has cycles only.
- Effect on a game's frame.
