# VUBENCH, 2026-12-24

Build 1, EBOOT md5 `ac5f4f51ae124d7afac03db1cf1d09f6`. Real PSP (`kuKernelGetModel` = 8), ARK `cpuclock:333`. Two runs, both
complete; clock loop 30 265 us at the start, 30 277 us at the end (333 MHz = about 30 250). Counter window open. 47 of 47
cells as expected. All tables: [tables.md](tables.md). Means of the two runs.

Hot rows repeat within 0.05 % between the runs. Cold rows: A and C differ by up to 2.3 %, the runs by up to 3.3 %.
"Cold" here means both caches emptied before **every** call; TRANSBENCH and ICBENCH empty them once per series, so their
cold numbers are not comparable with these.

## VU0 macro mode, hot, cycles per item

| kernel | PS2RC now (`loc`) | plain C on the FPU | VFPU per instruction | the same + clamp | VFPU, one matrix / dot instruction |
|---|---|---|---|---|---|
| vector x matrix | 183.3 | 137.9 | 48.5 | 58.9 | 35.5 |
| matrix x matrix | 696.5 | 561.5 | 125.2 | 176.8 | 73.2 |
| lighting, vertex | 199.2 | 124.1 | 50.2 | 65.6 | 42.4 |
| integration, body | 170.3 | 115.0 | 49.1 | 69.3 | not made |
| distance | 165.6 | 64.0 | 83.6 | 99.0 | 44.9 |

- VFPU per instruction: -49.5 % to -82.0 % against `loc`; with the clamp -40.2 % to -74.6 %; whole-sequence -72.9 % to -89.5 %.
- Distance per instruction is slower than plain C: the value goes through `mfv` + `mtc1` + `sqrt.s`.
- Registers in C locals (`loc`) instead of the context (`ctx`): `ctx` is +9.7 % to +72.9 % slower. Clamping everything
  (`ctx0`): +106.9 % to +191.0 %.
- The `ca2` clamp is slower on four of the five kernels (+3.3 % to +20.8 %), faster on distance (-8.6 %).
- Cold, VFPU still wins: per instruction -45.7 % to -72.6 %, whole-sequence -61.0 % to -78.4 %.

## Accuracy

The reference is the VU0 model PS2RC uses (round toward zero, no denormals, clamped operands), not a real VU.

- `vadd`, `vmul`, `vdiv` with clamped operands matched the FPU in **round-to-nearest** mode in every one of the 1024 cases
  of every class. Against the model that is 48-58 % identical words on ordinary numbers, the rest 1 ulp away.
- Denormal operands: `vadd`, `vmul` and `vsqrt` gave the model's bits in every case, so no fix is needed for them there.
- An operand with exponent 255 gives infinity or NaN without the clamp in all cases (75 % for `vdiv`). With the clamp, none.
- `mul` + `add`, `vdot` and matrix rows: up to 128 ulp on ordinary numbers, from cancellation. When sums overflow
  (operands of any exponent) the result can be completely different, even with the clamp.
- `vsqrt.s`: up to 5-6 ulp, 14-16 % identical.
- In the kernels: 8 of 64 to 90 of 128 words identical, at most 32 ulp (38 in the micro program).

So no VFPU form tested is bit-exact with the model. No way of making it exact was tested.

## Micro programs (VCALLMS), hot, cycles per call

| | transform + divide + length | empty program |
|---|---|---|
| PS2RC translation, locals | 600.2 | 88.2 |
| PS2RC translation, memory | 617.2 | 88.2 |
| interpreter | 3882.2 | 215.0 |
| VFPU by hand | 278.9 | 71.8 |

The interpreter takes 6.5 times the translation, though it leaves out pipeline timing and flags. The empty program is the
price of the call with its guest loop. The hand-written version includes loading and storing the VU registers.

## VU1 core, 64 vertices, hot / cold, cycles per vertex

| FPU | VFPU | copy the positions for the GE |
|---|---|---|
| 218.5 / 256.4 | 57.6 / 89.6 | 20.4 / 58.2 |

VFPU and FPU screen coordinates differ by at most 1 (1/16 pixel or one z step).

## Single instructions, cycles (independent / dependent)

`vadd.q`, `vmul.q`, `vscl.q`, `vmin.q` 1 / 4.8; `vdot.q` 1 / 6.8; `vtfm4.q` 3.9 / 9.8; `vmmul.q` 15.8; `vsqrt.s`, `vrcp.s`
1 / 6.8; `vdiv.s` 13.8; `lv.q` 1 (in cache); `sv.q` 6.9; `mfv` 6; `mtv` 1; `add.s`, `mul.s` 1 / 4.9; `div.s` 29.8; `sqrt.s` 28.8.

## Not measured

- GE time for transforming the vertices: belongs to GSGEBENCH. The copy row is only the CPU's part.
- Difference between the model and a real PS2 VU: no PS2 was used.
- Flags, VU data memory and branches in micro programs; clipping in the VU1 part.
- Effect on a whole game's frame: these are kernels with their data in the cache or fully cold.
