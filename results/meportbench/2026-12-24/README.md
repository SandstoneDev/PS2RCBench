# MEPORTBENCH b1, PSP-3008 (model 8), 333 MHz, 2026-12-24

Two complete runs, 0 wrong results in both, clock loop 30 263 / 30 264 us at the start and 30 290 / 30 289 at the end. The runs
differ by at most 0.4 % in "together", 2 % in "jobs", 2.5 % in "share" and 10 % in "handover" (rows of a few microseconds).
All rows: [tables.md](tables.md). What is measured: [bench README](../../../meportbench/README.md).

## The same job on both CPUs

ms, all units, from cold caches:

| job | main CPU | ME | ME, output uncached |
|---|---|---|---|
| 128 meshes of 64 vertices to GE vertices | 1.60 | 1.66 | **1.24** |
| transform of 8192 vertices, FPU | 3.65 | 3.68 | 3.52 |
| the same on the VFPU | 2.38 | no VFPU | |
| texture 256 x 256 from GS order | 1.08 | 1.10 | 0.94 |
| sound, 24 voices, 21 ms (integer renderer) | 3.95 | 3.93 | 3.91 |
| LZ, 52 KB to 128 KB | 3.97 | 4.01 | **19.0** |
| checksum of 128 KB | 0.75 | 0.84 | 0.85 |
| copy of 256 KB | 2.63 | 2.71 | 2.48 |

- The ME does game work at the main CPU's speed: -0.5 to +4 %, the checksum +12 %.
- Uncached stores help every job that only writes its output: meshes -25 %, texture -15 %, copy -9 %.
- Never for a job that reads its own output. LZ code becomes 4.7 times slower.
- A VFPU transform takes 1.5 times as long on the ME, which has to use the FPU.

## How small may a job be

Meshes, us. The queue is open, the main CPU has 8 KB of its own data in the cache:

| meshes in a job | main CPU does it | whole caches: its part / done | ranges, output uncached | input never changes |
|---|---|---|---|---|
| 1 | 12 to 15 | 33 / 54 | 4.2 / 16 | 0.6 / 8.5 |
| 4 | 47 to 61 | 46 / 106 | 14 / 54 | 0.8 / 26 |
| 16 | 237 | 66 / 275 | 50 / 206 | 1.1 / 98 |
| 128 | 1790 | 64 / 1687 | 88 / 1320 | 1.1 / 1191 |

- **By ranges even one mesh (12 us of work) pays:** the main CPU spends a third of the time.
- **With whole-cache flushes a job has to be longer than about 50 us** to save anything. After each one the main CPU also needs 22 us
  more to read its own 8 KB again (25 to 26 us instead of 3 to 4).
- For ranges beyond the size of the cache, 16 KB, the whole flush is the cheaper one: 64 us against 88 for 128 KB.
- Input that never changes costs nothing to hand over: 0.6 to 1.1 us. Upload geometry once, then write it back for good.
- One entry in the queue costs the main CPU 0.5 us and the ME about 0.2 us. 128 single jobs took 1.31 ms, one job of 128 took 1.28.

## Both CPUs on one task

Times faster than the main CPU alone (128 units, static input, output in RAM):

| | ME alone | half and half | meet in the middle |
|---|---|---|---|
| meshes | 1.27 | 1.53 | **1.67** |
| transform, FPU on both | 1.03 | **1.95** | 1.94 |
| transform, main CPU VFPU, ME FPU | 0.68 | 1.33 | **1.60** |

- Meeting in the middle balances by itself: the ME took 74, 67 and 53 of the 128 units. It needs no atomic operation.
- Work that computes doubles its speed; work limited by memory reaches 1.67.

## Main CPU, ME and GE at once

Slowdown against working alone. The GE draws full screens from 32-bit textures in RAM, the worst case for the bus; the other loads
also run without a pause.

| ME does | main CPU does | main CPU | ME | GE |
|---|---|---|---|---|
| nothing | meshes | +30 % | | +58 % |
| nothing | copy | +51 % | | +98 % |
| sound | nothing | +0.3 % | +0.3 % | +0.3 % |
| sound | meshes | +31 % | +0.4 % | +60 % |
| meshes | nothing | +0.4 % | +40 % | +14 % |
| meshes | transform, VFPU | +21 % | +53 % | +59 % |
| meshes | meshes | +63 % | +61 % | +127 % |
| meshes | copy | +120 % | +67 % | +188 % |
| copy | copy | +109 % | +21 % | +176 % |

- **Sound on the ME is free for the others:** the main CPU and the GE lose up to 1.6 %, the ME 0.4 %.
- **All three share one memory bus.** Without the GE, meshes on both CPUs slow each other by 18 and 39 %.
- The main CPU's traffic hurts the GE more than the ME's: +58 % against +14 % for the same mesh job.
- A job for the ME should compute much and move little. Moving memory work there does not make the bus wider.

## Which memory the ME sees

| address | both runs |
|---|---|
| 0x08FFFFC0 | right value |
| 0x09000000 | data bus error |
| 0x09200000 | data bus error |
| 0x095F8200 | data bus error |

With this start sequence the ME reads the first 16 MB of main RAM only, as PSPBench found. The main CPU can use buffers above
0x09000000, the ME cannot. The ME's program survived: held in reset and started again after every error.

## Recipe

1. Sound first: it computes much, disturbs nobody and has a deadline the ME can keep.
2. Then jobs that write only: vertex conversion, textures from GS order. Store the output uncached.
3. Unpacking works on the ME too, with cached output that is written back at the end.
4. Keep VFPU code on the main CPU, unless the main CPU has no time at all.
5. Hand over by address ranges in units of 10 us or more. Flush whole caches only for ranges above 16 KB.
6. Split loops of many equal units with "meet in the middle".
7. Allocate everything the ME touches below 0x09000000, and check it at the start.
8. Count the memory traffic: measure the GE's time too, not only the CPU's.

Not measured: recompiled guest code on the ME, a real game's mix of loads, textures in VRAM as the GE's load, a mesh job behind a
sound deadline in one queue.
