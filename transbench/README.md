# TRANSBENCH - what a guest instruction costs

![icon](../docs/images/transbench_icon.png)

Ten small PS2 (R5900) functions, written for this benchmark, are translated by PS2RC at several back-end levels and run
on a PSP at 333 MHz. Numbers: [results/transbench/2026-12-24](../results/transbench/2026-12-24/README.md).

## Kernels

| Name | Guest code | Guest instructions per call |
|---|---|---|
| `list` | linked list of 16 nodes: loads, compares, short branches | 153 |
| `upd` | word / half / byte field updates, callee-saved registers saved with SQ | 83 |
| `copy` | 512 bytes with LQ / SQ | 99 |
| `mmi` | 128-bit integer SIMD, 9 operations per 32 bytes | 71 |
| `mtx` | 4 vectors through a 4x3 matrix (MULA / MADDA / MADD) | 105 |
| `fpb` | 8 sphere tests: FPU compares and branches, SQRT, DIV | 198 |
| `call` | call tree, 12 calls with arguments and results | 151 |
| `ind` | 8 indirect calls through a handler table | 138 |
| `sw` | 8 passes through a 4-way switch | 124 |
| `i64` | 64-bit integers, unaligned LDL / LDR, MULT, DIVU | 80 |

## Variants

Ladder: **L0** exact translation, every register in the context (`v0`) - **L1** registers in host locals, 32-bit
narrowing, guest ABI (`v4`) - **L2** no callee-saved spills, 128-bit locals, clamp once at the load (`v5s3`) - **L3**
shared base pointers (`v5s4`) - **L4** folded unaligned pairs, constant address mask, lean back-edge (`v5s4y3` + `mb,be`);
the control of every A/B/C - **L5** L4 with a0-a3 / v0 in host registers (`call`, `ind` only; assumes 32-bit arguments; the
stack pointer stays in the context) - **N** the same work in plain C.

Single changes against L4:

| Group | Variants |
|---|---|
| address | `mvar` mask from the context, no shared base; `mconst` constant mask, no shared base; `check` bounds check on every access; `direct` base + address, no mask |
| quad | `vcopy` LQ / SQ through VFPU registers; `words` MMI as four 32-bit locals |
| clamp | `noclamp`; `branchy`; `outline` (one shared function); `ca2` (5-instruction asm). All run in the FPU's round-to-zero + flush-to-zero mode |
| backedge | `none`; `full` (loop address stored on every iteration) |
| branch | `nolikely` (`-mno-branch-likely`) |
| dispatch | `bsearch` only; `flat` pointer table. L4: 2048-entry direct-mapped cache |
| return | `tramp`: `jr ra` goes through the dispatcher, functions split at calls, all state in memory |
| flags | `Os` |

128-bit values "as two 64-bit halves" are not a separate variant: the Allegrex has no 64-bit load or store.

## Method

- **hot**: one function, 3 warm-up calls, then 128 measured calls; median of 5 rounds, median of 8 clones at different
  addresses. The spread between clones shows how much code placement alone moves the result.
- **cold**: both caches are emptied, then 64 clones are called once each: all code comes from DRAM; the data (shared by
  the clones) is loaded by the first calls.
- A = L4, B = the variant, C = L4, interleaved in every round. A and C more than 1 % apart: `noisy`.
- An empty function measured the same way is subtracted.
- Every variant of every clone must give the result and memory of an independent interpreter (`tools/ee.py`) and leave the
  guest's callee-saved registers and stack pointer unchanged, else it is
  not measured. `tools/check_elf.py` checks the linked program on the PC as well and counts the instructions executed
  (the PSP has no such counter).
- Guest calls are real calls: inlining and register analysis across guest functions are off, as between two of a
  game's translation units.
- One launch, one log written at the end. Nothing is measured unless the timed loop shows 333 MHz.
- Counters: user-mode window opened by one kernel call and closed before the exit (`../common/psb_hw.c`). If it cannot
  be opened, only cycles are recorded.

## Build and run

```
python tools/gen_transbench.py <PS2RC source tree>      # gen/, rt/
bash build.sh                                           # WSL, pspdev; out/EBOOT.PBP
python tools/check_elf.py                               # PC check, instruction counts
```

Copy `out/EBOOT.PBP` to `ms0:/PSP/GAME/PS2RCB_TRANSBENCH/`, set 333 MHz in ARK, start it twice. Then
`python tools/analyze.py out/host_counts.csv transbench_01.txt transbench_02.txt`.
