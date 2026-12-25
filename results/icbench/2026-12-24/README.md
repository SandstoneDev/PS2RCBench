# ICBENCH build 1, 2026-12-24

PSP (kuKernelGetModel code 8), firmware 6.61 ARK, `cpuclock:333`. Two launches, timed loop 30263 us at the start, 30272 /
30288 us at the end (333 MHz). Counter window open, no wrong result, both logs complete. EBOOT md5
`3f4b22adbaa9ae4f82b29b693a836ee3`. Raw logs: `icbench_0*.txt`, `icbench_exec_*.txt`; all cases: `tables.md`. One control
row above 1 % A-C (`coldpath inline 8 16`, 2.5 %), marked `noisy`.

| Question | Measured |
|---|---|
| Code per pass | up to 16 KB: 1.20-1.21 cycles/instruction. 18 KB: 2.38, 20 KB: 3.31, 24 KB: 4.70. The same 4.70-4.73 up to 4 MB (sequential) |
| Random function order | 4.84-4.89 instead of 4.70-4.73 |
| Same cache sets, 512-byte functions | 2 functions 8 KB apart: 1.21. 3 functions: 4.78. The same three 8.5 KB apart: 1.20 |
| Function body repeated 1 / 2 / 4 / 8 / 16 times per visit (64 KB) | 4.70 / 3.05 / 2.13 / 1.67 / 1.44 |
| Cold blocks of 8 instructions moved out of 24 KB of hot code | 5.23 instead of 8.10 (-35 %); 16 instructions: -52 % |
| The branch over a cold block, code size equal, all in cache | +17 % when taken (one branch per 10 instructions) |
| Leaf inlined, everything fits the cache | 4 / 8 / 16 / 32 instructions: -20 / -18 / -14 / -9 % per call site |
| Leaf inlined, code grows out of the cache (12 KB of callers) | 8 / 16 / 32 instructions: +67 / +230 / +246 % |
| Loop start inside a line (4 offsets, in cache) | no difference |
| Link order, against source order | call count over the whole program: -0.2 %. By subsystem, then count: -8.2 %. The same with 64-byte alignment: -14.1 %. First use: -10.3 %. Source order with alignment alone: -9.2 % |
| `-Os` against `-O2`, PS2RC output | slower at every size: +17 to +32 %; with the 128-bit kernels +79 to +111 % |
| 256 KB of code in eDRAM instead of RAM | 3.84 instead of 4.70 (-18 %) |
| 12 KB of code, nothing in L1: RAM / eDRAM / scratchpad | 4.83 / 3.83 / 3.31. Once in L1: 1.39 / 1.35 / 1.34 |
| Uncached RAM | 40 |

A missed line costs about 53 cycles in the sequential walk: (4.70 - 1.20) / 0.0656 misses per instruction.

Slow clones seen in TRANSBENCH: here 6 of 64 clones of `tramp call` and 1 of 64 of `L4 ind` are 11-23 % slower, and only
these miss in the I-cache (3-6 misses per call, the others about 0). So that is a cache-set conflict. The slow clones of `L3 copy`, `L2 mmi`
and `L5 ind` did not appear in this link, where the functions have other addresses.

Not explained: 64-byte alignment of functions lowers the stall but hardly the number of misses (29.84 against 30.05 per
1000 instructions). `leaf inlined 64 4` pays more per miss than its neighbours.

Not measured: eDRAM code while the GE draws; a real game's call sequence (the "frame" is synthetic). Compare layouts with
each other; the percentages are not a forecast for a game.
