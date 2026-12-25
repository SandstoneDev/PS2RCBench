# GMEMBENCH

Where the guest memory of a recompiled PS2 game should lie on a PSP, and how to walk through it. Measured on hardware:
[results](../results/gmembench/2026-12-24/README.md). All code and data are synthetic.

| part | contents |
|---|---|
| window | pointer chase, reading, writing, updating records through PS2RC's guest accessors (`rmb_*`), with the window in RAM, volatile memory (0x08400000), VRAM and the PSP scratchpad (0x00010000), cached and uncached |
| spr | code that copies 4 KB batches to the PS2 scratchpad, works there and copies them back, with 0-16 KB of other data read in between |
| layout | objects of 10 words: 64 / 48 bytes, across two cache lines, 256 bytes with the words together or scattered, structure of arrays; in order and random |
| streams | 2-4 arrays read in step, apart or on the same cache sets |
| unaligned | aligned words, `lwl` + `lwr` |
| copy, set | 16 bytes to 256 KB, in the cache and cold: libc, words, VFPU, VFPU + Create Dirty Exclusive, DMAC with cache maintenance |
| latency, fill-*, cde-write | `CACHE 0x1E` (Fill) as a prefetch, an early load, `CACHE 0x18` for whole-line writes. Last, in its own log, cycles only |

| scratchpad variant | what runs |
|---|---|
| alias | PS2RC now: the scratchpad is the first 16 KB of guest RAM, the address mask maps it. The control |
| check | PS2RC's trapping accessors: compare, a call for scratchpad addresses |
| split | PSP scratchpad, a test on every access |
| static, static-uncached | PSP scratchpad, the translator knows which accesses go there |
| inplace | no copies, the work is done where the data is |

"Cold" = the D-cache emptied before every pass; the code stays in the I-cache; writing the dirty lines
back at the end is counted. Sets larger than 16 KB miss by themselves; so do 128 objects
256 bytes apart (4 lines for each 2-way set).

Raw latency and large copies were measured by PSPBench (MEMBENCH, MEMMAP); a few cases here repeat them as a check.

Not measured: `pref` (the assembler has no such instruction for this CPU), memory traffic of the GE at the same time.

`tools/check_gmem.py` runs every case except the DMAC in a PC interpreter; the PSP checks every result in every
measurement. `tools/check_hw.py` runs SandstonePSPTools' hwcheck, which forbids CACHE instructions, with this bench's two
taken out.

Build: `bash tools/build.sh gmembench` (WSL, pspdev; needs TRANSBENCH's generated runtime headers). Tables:
`python tools/analyze.py gmembench_01.txt gmembench_02.txt -- gmembench_fill_01.txt gmembench_fill_02.txt`.
