# ICBENCH

How the amount and the placement of code set the speed of a PSP program (16 KB instruction cache, 2 ways, 64-byte lines).
Numbers: [results/icbench/2026-12-24](../results/icbench/2026-12-24/README.md).

| group | question | p, q |
|---|---|---|
| size | cycles per instruction and misses for 4 KB to 4 MB of code per pass, sequential and random order | KB |
| reuse | the same code when every function repeats its body | KB, repeats |
| conflict | q functions of 512 bytes in the same cache sets | distance in bytes, functions |
| align | a 27-instruction loop that starts p bytes after a line start | bytes |
| coldpath | cold blocks inline or moved away; `taken` separates the taken branch from the code size | KB of hot code, cold instructions |
| leaf | small functions called or inlined | KB of callers, leaf instructions |
| layout | a "frame" of 8 subsystems, 1024 functions, 2048 calls, in 7 link orders: random, source, source with 64-byte alignment, by call count, by subsystem then call count (and aligned), by first use | |
| flags, flags128 | PS2RC output (synthetic guest code), `-O2` against `-Os`, for 1 to 64 copies of the kernels; flags128 adds the two 128-bit kernels. "instructions" are guest instructions here | copies, passes |
| clone rows | every one of the 64 copies of six TRANSBENCH cells, to explain the slow copies seen there | |
| exec log | the same walk executed from RAM, uncached RAM, scratchpad and eDRAM | |

The code of all groups except `flags` and the clone rows is made in memory by `gen.c`: 8-instruction units with two
memory accesses that stay in L1. `tools/check_gen.py` runs every case in a PC interpreter and compares the result, the
number of instructions and the lines touched with what `gen.c` claims. `tools/check_ps2rc.py` does the same for the PS2RC part.

Execution from scratchpad and eDRAM worked on the measured console; as it might hang another, it runs last, after the main log is written, one file per memory.

Build: `bash tools/build.sh icbench` (WSL, pspdev; needs the generated TRANSBENCH sources). Tables:
`python tools/analyze.py icbench_01.txt icbench_exec_*.txt`.
