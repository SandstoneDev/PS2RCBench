# Practical observations

Russian: [OBSERVATIONS.ru.md](OBSERVATIONS.ru.md)

Short notes from building and running these benches on a PSP-3008 at 333 MHz (firmware 6.61, ARK). The main rules are in the
[REPORT](REPORT.md) and are not repeated here; this page holds the smaller things that surprise a porter. How the numbers were made:
[METHOD](METHOD.md).

- **[M]** measured on the console, the link leads to the numbers.
- **[I]** our inference from the measurements.
- **[N]** noted from the code or from another of our projects, not measured here.

## Translated code ([TRANSBENCH](../results/transbench/2026-12-24/tables.md))

- **Do not switch branch-likely off.** [M] `-mno-branch-likely` cost 13 % on a linked list and 0 to 1.6 % on three others,
  with the code in the cache.
- **A branchless float clamp beats one with branches:** the branchy form costs 16 % more on a matrix, 5 % on compares, and 13 and 7 %
  with cold caches. [M]
- **128-bit integer code is the worst case of the translator:** 38.8 cycles a guest instruction at the best level, 4.7 as four 32-bit
  locals, 11.2 for the plain C. [M] Here translated code with the right data type beats the obvious C.
- **128-bit copies through VFPU registers beat plain C too:** 3.57 cycles a guest instruction against 5.67. [M]
- **Not every step of the ladder helps every function.** [M] On the copy kernel the last three levels are equal (9.47 to 9.59)
  while the code is in the cache.
- **Storing the loop's address on every turn,** for a profiler or a watchdog, costs 2 to 5 % on two loops, and one loop even got 3 %
  faster; with cold caches only one of the three got slower. [M] Differences of this size come from where the code happens to lie. [I]

## Code in memory ([ICBENCH](../results/icbench/2026-12-24/README.md))

- **A missed line costs about 53 cycles** when the code runs straight on. [M]
- **Taken branches are not free:** jumping over a cold block costs 17 % even when everything is in the cache, with one branch per 10
  instructions. [M] So turn the condition round: the common way should fall through. [I]
- **The start of a loop needs no alignment.** Four offsets inside a line, no difference. [M] Aligning functions did help.
- **A random order of functions is only about 3 % worse than a sequential walk** once nothing fits (4.84 to 4.89 for 4.70 to 4.73). [M]
- **Sorting the whole program by call count gained nothing** (-0.2 %). By subsystem first, then by count: -8.2 %. [M] A synthetic
  frame; see the REPORT for what a real trace showed in a model.
- **Code runs from the scratchpad and from VRAM.** The first pass of 12 KB: 4.83 cycles an instruction in RAM, 3.83 in VRAM, 3.31 in the
  scratchpad. Once it is in the cache, all three are about equal (1.34 to 1.39). [M] It worked on this console; others were not tried.

## Memory ([GMEMBENCH](../results/gmembench/2026-12-24/README.md))

- **The 4 MB of volatile memory are never slower than RAM.** [M] Where they came out faster (12 KB sets, up to 18 %), the RAM buffer
  had three times the misses. [I]
- **VRAM is quicker for the CPU than RAM** when it misses: 43 cycles for 72, records -37 %. [M] The GE was idle; while it draws, the
  CPU in VRAM slows it down a lot (found by PSPBench). [N]
- **In RAM, uncached writing of single words is cheap (6 cycles), uncached reading is not (40).** [M]
- **A small copy should not call libc.** 16 bytes in the cache: 70 cycles with libc, 32 by words. From 64 bytes on VFPU wins, 66 for
  110; outside the cache it wins from 16 bytes on. [M]
- **`lwl` + `lwr` for `lw` costs a third more (5.0 for 3.8 cycles),** also when the address turns out to be aligned. [M] So use it only
  where the game may really read off the boundary. [I]
- **128 objects can fit the cache and still miss.** At 64 bytes each they take 31 cycles, at a distance of 256 bytes
  109. [M] They fall into a quarter of the sets. [I]
- **The first load that misses stops the CPU at once.** Moving a load forward to "start it early" saved 5 to 7
  cycles of a miss of 79, once there was other work in between. [M]

## FPU and VFPU ([VUBENCH](../results/vubench/2026-12-24/README.md))

- **Reading a result back is the dear part:** `mfv` 6 cycles, `mtv` 1, `sv.q` 6.9, `lv.q` 1 in the cache. [M] Keep a calculation on the
  VFPU until it can be stored. [I]
- **Chains wait.** `vadd.q` and `vmul.q` take 1 cycle, but 4.8 if the next one needs the result; `vdot.q` 1 and 6.8. [M]
- **`vrcp.s` and `vsqrt.s` take 1 cycle (6.8 in a chain), `vdiv.s` 13.8.** On the FPU `div.s` takes 29.8 and `sqrt.s` 28.8. [M]
- **`vsqrt.s` is up to 6 ulp off the VU0 model,** and gives its bits in only 14 to 16 % of the cases with normal operands. [M]
- **`vadd`, `vmul` and `vdiv` with clamped operands give what the FPU gives in round-to-nearest mode.** [M] The VU0 model rounds toward
  zero. [N] That explains their 1 ulp. [I]
- **An empty VU0 micro program still costs 88 cycles** for the call and its loop, in the cache. [M]
- **Set the FPU up in every new thread.** Its registers may hold signalling NaNs and the traps are on; that once switched the console
  off. [N]

## Graphics ([GSGEBENCH](../results/gsgebench/2026-12-24/README.md))

- **A palette is nothing:** 256 colours in 16 to 18 us. [M]
- **Convert by words, not by bytes:** a linear 8-bit 256 x 256 texture takes 3131 us byte by byte, 680 by words, 353 with VFPU
  and `CACHE 0x18` (cold caches, with the write-back). [M]
- **12-byte vertices written by words** cost the CPU 66 cycles for 80, and the GE up to 17 % less than 16-byte ones, except with long
  strips, where nothing changes. [M]
- **Adding costs the GE the same as copying** (bilinear, columns of 32 pixels). [M]
- **16 bits a pixel lose dark tones in blends:** half of 1/31 added to black gives 0. [M]
- **Joining strips with degenerate triangles is not worth it:** on the GE 3 % gained at 8 vertices a strip, 7 % lost
  at 16, and the CPU pays 8 to 21 % more. [M]

## Sound ([SNDBENCH](../results/sndbench/2026-12-24/README.md))

- **Moving volumes and falling envelopes cost nothing extra in PS2RC's engine** (within 3 %). [M] They matter only because the faster
  renderers cannot do them. [N]
- **Nearest sample instead of linear saves 7 %.** [M] Hardly worth the sound. [I]
- **A silent engine still costs 0.50 ms** per 1/30 s, positions and envelopes of 48 voices without samples 0.91. [M]
- **Load banks in pieces of 64 KB, not 4:** 1 MB takes 79 ms for 104 and a third of the CPU time (11 for 34 ms). [M]

## Media Engine ([MEPORTBENCH](../results/meportbench/2026-12-24/README.md))

- **With our start sequence it gets a bus error from 0x09000000 up;** 0x08FFFFC0 reads fine. [M] Nothing interrupts the main CPU: our
  handler stops the ME and leaves a mark that the main CPU has to look for. [N] Give every wait a time limit, and test one address of
  each buffer at the start. [I]
- **It can be held in reset and started again after such an error.** [M]
- **It has no system calls, no libc and no jump tables that point into the program's own addresses.** Look through the disassembly of its
  code: the compiler turns loops into `memcpy` on its own. [N]
- **Two CPUs can share a loop without an atomic operation:** one works from the front, the other from the back, each publishes its claim
  and then looks at the other's. No wrong result. [M] One unit may be done twice, by design. [N]
- **The GE suffers from the main CPU more than from the ME:** +58 % for +14 % with the same mesh job. [M]

## Time ([PACEBENCH](../results/pacebench/2026-12-24/README.md))

- **The display runs at 59.94 Hz, not 60.** Two pictures of it are 33.37 ms. [M]
- **A sleep of 0.1 ms ended after 0.215.** [M] The shortest is probably about 0.2 ms. [I]
- **Asking for the time costs 150 to 270 cycles.** [M] Do not ask in every turn of a loop. [I]
- **A 64-bit division for EE cycles to microseconds costs 420 cycles, a multiplication 16.** [M]
- **Do not aim at the vblank itself.** A frame due exactly then came 8 ms later than one due in the middle between two. [M]
- **PAL games stutter on this display:** 25 pictures a second stand for 2 vblanks or for 3. [M] It cannot be tuned away. [I]

## Memory Stick ([DISCPORTBENCH](../results/discportbench/2026-12-24/README.md))

All with ARK's Memory Stick cache on (`mscache:16k`, `infernocache:lru`).

- **Error 0x80020320 when opening means too many open files,** not a missing file. [M] At 10 files at once.
- **Distance on the card matters:** 32 KB within 4 MB 3.2 ms, all over 256 MB 5.0 (+58 %). The seek call itself takes 20 us. [M]
- **A buffer 16 bytes off a cache line costs 61 % more time at 32 KB,** 37 % at 64 KB, but only a little at 16 KB. [M]
- **Writing a log in the game thread stalls it.** 1 KB written five times in 72 pictures made pictures of 41 to 51 ms, and one of 149 in
  both runs of build 2. [M] The cause was not measured.
- **Give a new thread full paths.** With a relative path our log thread wrote nothing, with a full one it did. [M] It probably has no
  current directory. [I]
- **Two seemingly harmless threads meet at the card.** It does one thing at a time: a log written by another
  thread made disc data come after 234 ms instead of 33 at 20 ms of work a picture, after 100 at 30 ms. [M]

## Emulator

- PPSSPP opened more files than the PSP allows, has no Media Engine and takes no time for caches. A program that runs there has proven
  that it starts. Not more. [N]
