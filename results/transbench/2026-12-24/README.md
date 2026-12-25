# TRANSBENCH build 1, 2026-12-24

PSP (kuKernelGetModel code 8), firmware 6.61 ARK, `cpuclock:333`. Two launches. Timed loop 30263 / 30264 us at the start,
30291 / 30290 us at the end (333 MHz). Counter window open in both. Checksums 111 of 111. EBOOT md5
`7abddc50d4535460fbc8085e4dc9d81f`.

Files: `transbench_01.txt`, `transbench_02.txt` (raw logs), `host_counts.csv` (instructions and bytes, counted on the PC),
`tables.md` (all cells). Largest difference between the runs: 0.04 % hot, 1.44 % cold. Largest A-C: 0.25 % hot, 1.28 %
cold; cells above 1 % are marked `noisy` in `tables.md`.

Geometric mean over the ten kernels, cycles per guest instruction:

| | L0 | L1 | L2 | L3 | L4 | native C |
|---|---|---|---|---|---|---|
| hot | 14.49 | 8.88 | 6.31 | 5.74 | 5.03 | 2.42 |
| cold | 23.36 | 16.46 | 11.68 | 10.69 | 9.34 | 3.75 |

At least one of the 8 hot clones is much slower than the rest in `L2 mmi` (+17 %), `L3 copy` (+19 %), `L5 ind` (+29 %) and
`tramp call` (+11 %), the same in both runs. [ICBENCH](../../icbench/2026-12-24/README.md) measured every clone: slow
`tramp call` clones miss in the I-cache, the others do not. For the other three the cause is not shown: they were not slow
in that link.

Limits: synthetic kernels, not a game's instruction mix; the ten kernels weigh the same in the mean. Hot and cold are the
two ends (everything in L1 / nothing in L1), a real program lies between them.
