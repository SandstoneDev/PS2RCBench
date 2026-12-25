# How the numbers were made

Russian: [METHOD.ru.md](METHOD.ru.md)

For readers who want to check a number, repeat a bench or measure their own port. The results as rules: [REPORT](REPORT.md). Short
notes from the work: [OBSERVATIONS](OBSERVATIONS.md).

## The rules

1. **Numbers come from a real PSP only.** An emulator answers one question: does the program start and write its log.
2. **Every run proves its clock,** at the start and at the end. (Parts with a log of their own lie
   between the two, except MEPORTBENCH's memory part: it runs after the end check and measures no time.)
3. **Control, test, control.** The control is measured before and after the test. If the two differ, the difference is the noise.
4. **A wrong result is not a fast result.** Results are checked, and mistakes are counted in the log.
5. **At least two complete runs,** each started anew.
6. **"Not measured" is a result.** It is written down, with the reason where there is one.
7. **Raw logs stay as the PSP wrote them,** next to the tables made from them.

## The console

One PSP-3008 (`kuKernelGetModel` = 8), firmware 6.61 with ARK, `cpuclock:333`. Other models, clocks and memory cards were not
measured. The engine knobs come from one real port on a PSP-3000 series console; how they were measured is in
[ENGINEKNOBS](ENGINEKNOBS.md).

## The clock

Custom firmware can set another clock than the program asks for, while the getters go on reporting 333. So the program times a loop:

```c
uint32_t n = 2000000u, t0 = sceKernelGetSystemTimeLow();
__asm__ volatile(".set push\n\t.set noreorder\n\t.p2align 6\n1:\taddiu %0, %0, -1\n\tbnez %0, 1b\n\tnop\n\t.set pop" : "+r"(n));
uint32_t us = sceKernelGetSystemTimeLow() - t0;      /* the best of three */
```

About 30 250 us is 333 MHz. The logs accept 29 650 to 30 900 (2 %); the runs published here lie between 30 234 and 30 291. ARK's own clock line
is copied into the log as well. A run at another clock is not used.

## Time and counters

- **Time:** `sceKernelGetSystemTimeLow`, for waiting, the disc and the GE. One call costs 183 cycles.
- **Cycles:** the cycle word of the hardware counters while their window is open, otherwise the CPU's Count register. The counter
  stood still while the CPU slept, so it is wrong for anything that waits (see the DMAC rows of
  [GMEMBENCH](../results/gmembench/2026-12-24/README.md)).
- **Hardware counters:** cache misses, stalls, bus. One kernel call opens a window, after that they are read from user mode at
  0x5C400000 to 0x5C40004C; the window is closed before the exit, and before the console sleeps. The counters themselves are never written.
  A kernel call for each reading would disturb what it measures. Code: [psb_hw.c](../common/psb_hw.c). If the window cannot be
  opened, the log says so and holds cycles only.

## One measurement

- **Warm up, then measure.** "Hot": everything the case needs has just been used. "Cold": the caches are emptied first. What exactly
  is emptied, and how often, differs from bench to bench; see the README and the code of each. **Compare cold numbers only within a bench.**
- **An empty case is measured the same way and subtracted,** where the frame around the work is not small.
- **Five rounds, the median counts,** in most benches. The others:
  - PACEBENCH takes the best of 21 passes for single operations and the median of 40 waits; its frame, step and loading rows run once.
  - DISCPORTBENCH takes the median of three rounds for read sizes and the mean of three rounds for seek distance; its layout and
    streaming rows run once.
  - SNDBENCH measures its bank rows once.
  - TRANSBENCH and VUBENCH log the fastest and slowest of eight clones, most other logs the lowest and highest round.
- **Control and test alternate inside every round.** If the controls differ by more than 1 %, the row is marked `noisy`. PACEBENCH and
  DISCPORTBENCH compare whole ways of working and have no such mark. MEPORTBENCH and SNDBENCH's Media Engine part log both controls
  without marking them; in MEPORTBENCH's smallest jobs they differ by up to 11 %. ICBENCH's clones and other memories, VUBENCH's
  single instructions and VU1 rows, and SNDBENCH's bank rows have no control. There the repeated runs show the noise.
- **Nothing touches the Memory Stick meanwhile.** The log is kept in memory and written at the end. The exceptions are DISCPORTBENCH
  and the part of SNDBENCH that loads banks, where the card is the subject, and ICBENCH's last part, which writes a file after each
  memory.
- **Dangerous parts come last,** in a log of their own, after the main log is safe.

## Is the result right

- Before the PSP: a small interpreter on the PC runs the compiled code of TRANSBENCH, ICBENCH, VUBENCH, GMEMBENCH and GSGEBENCH and
  compares it with a second calculation. For TRANSBENCH and VUBENCH's FPU cells that is an independent reference, for GMEMBENCH and
  GSGEBENCH the bench's own slow reference code. VUBENCH's VFPU cells are not compared bit by bit, and the DMAC and GE parts do not run
  on the PC.
- On the PSP: results are compared again. VUBENCH does it once per cell, before measuring; its single instructions are not compared,
  and SNDBENCH's bank part looks for read errors only. In the GE part the drawn pixels are counted, and copies are compared pixel by pixel.
- "Right" for VU0 and sound means equal to PS2RC's own model. SNDBENCH's VFPU decoder may differ by 64 of 32768 and its VFPU renderer
  by 256; the largest difference is in the log. **No PS2 was used.**
- `hwcheck.py` from SandstonePSPTools reads the disassembly of GMEMBENCH, GSGEBENCH, MEPORTBENCH and SNDBENCH and refuses kernel
  accesses outside a short list.

## From log to number

1. `analyze.py` in the bench's `tools/` folder makes `tables.md` from the raw logs.
2. The tables hold the mean of the runs; TRANSBENCH takes the median, and ICBENCH's clone table is from the first run. Most tables show
   the difference between runs; where one does not, the raw logs hold it.
3. The README of the results picks the rows that answer a question. Rows below the noise are called equal.
4. REPORT takes its numbers from there.

## What a percentage means

All benches are synthetic. A percentage is the gain in the piece of work that was measured. If the piece takes 10 % of a frame, halving
it saves 5 %. Pieces also share caches and one memory bus, so gains do not add up. Whether a change helps a game is decided by the game:

1. One fixed scene, no input, warmed up. One build with a switch, not two builds.
2. Control, test, control, twice. At least 120 s each, in windows of 10 s.
3. Milliseconds a picture, not pictures a second. A scene at the frame limit hides every gain.
4. A change smaller than the largest difference between the controls is "none seen".

## Mistakes we made

| what happened | what it teaches |
|---|---|
| GSGEBENCH's GE logs end with INCOMPLETE: the check asked for no black word, but in 16 bits half of a dark grey (1/31) is black | check the check: work out what must come out, do not guess it. The logs were left as they are |
| DISCPORTBENCH build 1 ran out of file handles, 10 at once on the PSP, more in the emulator: 21 wrong results, no streaming row | limits have to be looked for on the console |
| in build 2 the log thread wrote nothing, so its row was worthless; probably a new thread has no current directory, for with a full path it wrote | count that the disturbance really took place |
| some copies of the same function ran 11 to 29 % slower than the others | one copy at one address is not enough. TRANSBENCH takes the median of eight |
| a better link order had 10.5 % fewer misses in a cache model, 9.2 % after swapping the windows it was made from | never judge an order by the data it was made from |
| in the real port a switch named "off" turned on a slower path | read in the log what a switch did |

## Repeating a bench

You need pspdev (here under WSL), Python 3, and for TRANSBENCH and VUBENCH the source tree of PS2RC. Several other benches use headers
that TRANSBENCH generates; each README says so.

```
bash tools/build.sh gmembench          # gmembench/out/EBOOT.PBP
python tools/to_card.py gmembench G:   # only its own folder PSP/GAME/PS2RCB_GMEMBENCH
```

Set 333 MHz in ARK, start the bench twice, do not press HOME. Then run `analyze.py` as the bench's README says.
