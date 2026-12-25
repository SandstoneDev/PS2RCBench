# PS2RCBench: how to run a recompiled PS2 game on a PSP

Russian: [REPORT.ru.md](REPORT.ru.md)

Nine benchmarks on a real PSP ask what each decision in a static recompiler and its high-level emulation costs. This report joins them
into rules. A rule has a number, a number has a bench, and what was not measured is named.

## In short

1. **How the guest's code is translated decides most.** From the exact translation to the best level tested: 14.5 to 5.0 cycles a
   guest instruction. The same work written in C takes 2.4. ([TRANSBENCH](../results/transbench/2026-12-24/README.md))
2. **After that memory decides.** Code that fits the 16 KB instruction cache runs at 1.2 cycles an instruction, code that does not at
   4.7. A random data read that misses costs 72 cycles, one that hits 8.
   ([ICBENCH](../results/icbench/2026-12-24/README.md), [GMEMBENCH](../results/gmembench/2026-12-24/README.md))
3. **PS2 tricks around slow memory hurt on a PSP.** Leaving out the copies to the scratchpad saves 36 to 75 %.
4. **Keep converted things, do not convert them every frame.** A cached display list costs 97 % less CPU time than converting its
   meshes, as long as it can be reused. ([GSGEBENCH](../results/gsgebench/2026-12-24/README.md))
5. **Sound belongs on the Media Engine.** It runs at the main CPU's speed and sound there slows the others by 1.6 % at most.
   ([SNDBENCH](../results/sndbench/2026-12-24/README.md), [MEPORTBENCH](../results/meportbench/2026-12-24/README.md))
6. **Three frame buffers, two game steps a picture for a 60 Hz game, no disc access in the game thread.**
   ([PACEBENCH](../results/pacebench/2026-12-24/README.md), [DISCPORTBENCH](../results/discportbench/2026-12-24/README.md))
7. **Measure a real port before cutting its picture.** In the one that was measured, all pixels together cost less than the noise,
   and five people with three cars cost 30 ms. ([Engine knobs](ENGINEKNOBS.md))

## How to read the numbers

- One console, PSP-3008, firmware 6.61 with ARK. CPU at 333 MHz, checked by a timed loop at the start and the end of every run.
- Two complete runs of every bench (three of DISCPORTBENCH). The spread is in each bench's results.
- Control, test, control. Wrong results are counted, and the only ones accepted are explained in GSGEBENCH.
- **"Hot"** means code and data are in the caches, **"cold"** that they are not. A game lies between the two.
- **The benches are synthetic.** A percentage here is the gain in the measured piece of work, not in a game's frame. If a piece takes
  10 % of a frame, halving it saves 5 %.
- No PS2 was used. "Right" means equal to a second, independent calculation on a PC or to PS2RC's own model.
- The engine-knob numbers are different: one real game, one scene, a few builds.

At 333 MHz one picture at 30 a second is 33.4 ms, about 11 million cycles.

## 1. Translating the code

Cycles a guest instruction, geometric mean of ten small functions:

| | exact, all state in memory | registers in locals | + no needless saves, 128-bit locals | + shared base pointers | best level | plain C |
|---|---|---|---|---|---|---|
| hot | 14.49 | 8.88 | 6.31 | 5.74 | **5.03** | 2.42 |
| cold | 23.36 | 16.46 | 11.68 | 10.69 | **9.34** | 3.75 |

Single decisions against the best level, hot:

| decision | effect | rule |
|---|---|---|
| bounds check on every access | +5 to +153 % | never in a release; mask the address |
| base + address without a mask | -4.3 to +2.2 % | not worth the lost safety |
| returns through the dispatcher | +232 % | make guest calls real calls |
| indirect calls: binary search only | +113 % | keep a cache in front of it; a flat table is 24 % faster still |
| arguments and result in host registers | -37 % on calls, -15 % on indirect calls | do it where 32-bit arguments are certain |
| 128-bit copies through VFPU registers | -62 % | yes |
| 128-bit integer SIMD as four 32-bit locals | -88 % | yes: the largest single gain |
| no check at loop ends | -9 to -22 %; cold -13 to -29 % | only in loops that need neither virtual time nor interrupts |
| float clamping: none | -61 % matrix, -22 % compares | only where the values are known to be safe |
| float clamping by a shared function | +28 to +62 % | keep it inline |
| `-Os` for `-O2` | +2 to +526 % | never for translated code |

- `-Os` lost even where its smaller code should have helped the cache: +17 to +32 % at every size, more with 128-bit code (ICBENCH).
- The short 5-instruction clamp gained 4 to 33 % here but lost 3 to 21 % on four of five VU0 kernels (VUBENCH). Test it on your code.
- The gap to plain C is still a factor of two. A hot function rewritten by hand can win that much; a function that waits for memory
  cannot.

## 2. Amount and place of the code

| code run in one pass | cycles an instruction |
|---|---|
| up to 16 KB | 1.20 |
| 18 / 20 / 24 KB | 2.38 / 3.31 / 4.70 |
| up to 4 MB | 4.70 to 4.73 |

- **There is a cliff, not a slope.** Beyond 24 KB more code costs nothing extra an instruction. So shrink the loops that can fit,
  not the whole program.
- Move rare blocks out of hot functions: -35 % with 8 rare instructions a block, -52 % with 16.
- Inline small functions only while everything still fits: -9 to -20 % then, up to +246 % when the code grows out of the cache.
- Work through a batch in one function before going to the next: a body repeated 4 times a visit runs at 2.13 instead of 4.70.
- Link order: -14 % for "by subsystem, then by calls, on 64-byte lines" in a synthetic frame, of which
  -9 % come from the 64-byte alignment alone, for a reason not found. **Do not expect it in a port:** on the trace of a real one
  cache models found 8 to 10 % fewer misses in the mean (single windows up to 15 %) against an order already made from a profile,
  several points of that by luck. Not run on a PSP. ([REPLAYBENCH](../replaybench/README.md))
- Three hot functions 8 KB apart evict each other: 4.78 instead of 1.21.

## 3. Guest memory

| read or write | cycles |
|---|---|
| random read, in the cache | 8.4 |
| random read, miss: RAM / VRAM | 72 / 43 |
| a word uncached | 40 |

- **Do not emulate the scratchpad's purpose.** Work in place. A copy to the PSP's own scratchpad gains only 2 to 17 %, and only with
  addresses known while translating; a test on every access costs 6 to 23 % with up to 8 KB of other data.
- **Trapping accessors made the same scratchpad work 2.5 to 5.8 times as long as plain ones.** Decide while translating which code needs them.
- Lines touched count, not bytes. Four lines of an object cost 289 cycles, one line 110.
- Three arrays a multiple of 8 KB apart: 19 to 223 cycles an object. Shift them.
- Prefetch with `CACHE 0x1E` gained nothing in loops: the next access waits for it.
- `CACHE 0x18` before overwriting whole lines: writing -47 %, a 4 KB copy with VFPU 178 MB/s for 102 with libc. Only for complete
  lines on 64-byte addresses, otherwise it destroys the neighbours, and only if the target is not in the
  cache: with everything cached a 1 KB copy takes 11 % longer.

## 4. Vector units

| | PS2RC now | plain C | VFPU, instruction by instruction | the same, clamped | VFPU, whole sequence |
|---|---|---|---|---|---|
| vector x matrix, cycles | 183 | 138 | 49 | 59 | 36 |
| matrix x matrix | 697 | 562 | 125 | 177 | 73 |
| lighting a vertex | 199 | 124 | 50 | 66 | 42 |

- **VFPU: -40 to -75 % instruction by instruction with the clamp, -50 to -82 % without, up to -90 % for a recognised sequence.**
  Cold it still wins. A single distance is quicker in plain C (64 cycles against 84),
  unless the whole sequence is replaced (45).
- **It is not bit-exact.** Results are 1 ulp off in half of the cases, and far more when large values cancel. Use it for the picture
  (bones, lighting, particles, vertices), not for game logic, unless the game is shown to stand it.
- Clamp first: without it every infinity-like operand goes wrong in `vadd` and `vmul`. The clamp does not save sums that overflow in
  dot products and matrices.
- VU micro programs: translate them. The interpreter takes 6.5 times as long; by hand on the VFPU less than half of the translation.
- VU1 vertex work: 218 cycles a vertex on the FPU, 58 on the VFPU, 20 to only copy the positions for the GE
  (its own time for the transform was not measured).

## 5. Graphics

- **Keep the lists.** A frame of 128 meshes: converted 1991 us, cached vertices 508, cached lists 55. Look them up by address and
  invalidate when the game writes; a checksum of the source costs 44 % of converting. The GE pays 0.28 us for each list. How often a
  game changes its data was not measured.
- **Convert textures while loading.** 256 x 256, 8 bits, in the GS's order: 1.1 ms with one direct pass, 5.1 with two.
- **Keep the strips.** A triangle list costs twice on the CPU and 1.4 to 2.5 times on the GE.
- **Never copy the screen with one sprite.** 32-pixel columns are 2.8 to 6.7 times faster: 1.07 ms for 6.45 in 32 bits.
- A glow through a half-size buffer: 1.4 ms in 32 bits, 1.1 in 16.

## 6. Sound

- 24 voices at 22 kHz for 1/30 s of sound: 12.4 ms in PS2RC's engine, 6.1 with an integer renderer voice by voice (same bits),
  3.8 with the VFPU (up to 38 of 32768 off in all cases). The faster two handle only voices of constant volume.
- On the Media Engine the main CPU pays 0.2 ms for the commands and up to 0.9 more if it follows 48 voices itself. Every command empties
  its data cache; refilling that comes on top (22 us for 8 KB).
- 256 frames a chunk. 64 cost 5 % in the engine, up to 32 % in fast code.
- Mixing only the loudest 24 of 48: -40 %.

## 7. The Media Engine

- **It is a second CPU of the same speed without VFPU:** -0.5 to +4 % on six of seven jobs, a checksum +12 %. Vector code takes 1.5 times
  as long, because it has to use the FPU.
- Hand over address ranges, in units of about 10 us or more. Flushing whole caches needs jobs above 50 us.
- Two CPUs on one loop, meeting in the middle: 1.94 times as fast when it computes, 1.67 when it moves memory.
- **One memory bus for all.** The same mesh job on both CPUs with the GE drawing: +63 %, +61 % and +127 %. Give the ME work that
  computes much and moves little.
- Write its output uncached (meshes -25 %), but never when it reads the output back (LZ: 4.7 times slower).
- With the start sequence used here it sees only the first 16 MB of main RAM. Other start code may differ: test at the start.

## 8. Time and pace

- **Cache the next event:** 31 cycles instead of 1135 to charge virtual time. A 32-bit countdown inline: 6.
- **Jump over the guest's wait loops,** once a loop is known to do nothing but wait. Counted turn by turn a wait lasts twice as long as
  on the PS2.
- Pace with `DelayThread`: about 20 us late, and it leaves the CPU free. Not for waits below 0.5 ms.
- **Three buffers.** With two, 38 ms frames fall to 20 a second; with three they show at 26,
  unevenly. Three cost 3 to 30 ms more delay between the controls and the screen.
- **A 60 Hz game: two steps a picture** while 2 x step + picture stays below 33.4 ms. Beyond that the game slows down: with
  14 ms a step and 20 a picture to 70 %. One step of double length keeps 98 %, if the game's logic allows it.
- **While loading let virtual time run free,** then set the clocks equal at the first game frame and
  after every film or pause. Pulling time up made the model's
  loading 1.6 times as long.

## 9. The disc

- **One image or a few joined files.** 32 KB from an image: 4.5 to 5.0 ms. If a file must be opened first: 19 ms.
- **The firmware opened 10 files at once, no more.** An emulator without that limit hides the error.
- **Read in a thread above the game,** or with `sceIoReadAsync` and a raised priority: 1.6 ms from most loading pictures. In the game
  thread the longest picture was 51 ms instead of 30.
- Up to 16 KB read ahead (11 to 43 % faster); from 32 KB read straight to a 64-byte line.
- **Never write a log or a save in the game thread:** pictures of 41 to 51 ms, 149 once in each of two runs. From another thread no
  picture suffers, but disc data once came after 234 ms.

## 10. What to cut in the game

From one real port (GTA: San Andreas), ms a picture. The way to find out carries over, the milliseconds do not:

| | change |
|---|---|
| density of people and cars, 25 to 10 % | -18 |
| level-of-detail distance, 100 to 60 %, streets empty | -2.5 |
| draw distance, 180 to 112 m, streets empty | -1.5 |
| both and no water, with people and cars | -3, inside the noise |
| effects, shadows, smaller textures | none seen |
| only to measure: buildings not drawn / no sound at all | -11.9 / -5.3 |

Details: [ENGINEKNOBS.md](ENGINEKNOBS.md).

## Order of work for a port

1. **Correct first,** with checks and exact clamping on. Clock, scene and log fixed.
2. **Find the limit:** one run with a 1 x 1 clipping rectangle (pixels), one without drawing, one without sound, one without
   characters. Then the hardware counters: is the CPU computing or waiting for memory?
3. **Translator:** the best level, no bounds checks, real calls, a dispatcher cache, 128-bit code in VFPU or 32-bit words.
4. **Pace and disc:** three buffers, two steps a picture, pure wait loops jumped, a reader thread, one image.
5. **Graphics:** textures converted while loading, lists cached by address.
6. **Sound to the Media Engine,** then other jobs that compute much and move little.
7. **Rewrite the few functions that remain hot:** VFPU for the picture, scratchpad copies out.
8. **Only then cut the game,** beginning with what the measurement showed to be dear.

If the CPU waits for memory, faster arithmetic gains little: touch fewer lines and move fewer bytes. If it computes, VFPU and better
translation pay.

## Where expectation and measurement parted

| expected | measured |
|---|---|
| smaller code (`-Os`) is good for a small cache | slower at every size |
| the scratchpad is fast, so use it as the PS2 does | the copies cost more than they save |
| prefetch hides misses | the next access waits; no gain in loops |
| the Media Engine is a slow helper | as fast as the main CPU, without VFPU |
| an alarm wakes more exactly than `DelayThread` | later and dearer |
| asynchronous reading is enough | only with a raised priority; otherwise data came after 100 ms |
| lower resolution saves a slow port | in the port measured, pixels cost less than the noise |

## Not measured

- **A whole game built by these rules.** What each rule adds to a frame depends on the game.
- Other consoles (PSP-1000, 2000, Go), 222 MHz, other memory cards, ARK's Memory Stick cache off.
- The difference to a real PS2: results were compared with PS2RC's model.
- Code in VRAM while the GE draws; textures in VRAM as the load for the shared bus.
- Recompiled guest code on the Media Engine; the integer sound renderer on it beside a real game.
- DVD images above 256 MB, fragmented cards.
- Games and engines other than the one in section 10.

The rest is listed at the end of every bench's results.
