# VUBENCH

What it costs to run PS2 VU0 / VU1 code on the PSP, and how exact each way is. Measured on hardware:
[results](../results/vubench/2026-12-24/README.md). All code and data are synthetic.

| part | contents |
|---|---|
| macro | five VU0 macro-mode functions (vectors x matrix, matrix x matrix, lighting, integration, distances) |
| micro | a VCALLMS micro program (transform, divide, length), and an empty one for the price of the call |
| ops | cycles of single VFPU and FPU instructions: `free` = throughput, `chain` = latency |
| accuracy | VFPU results against the VU0 model for four classes of operands, with and without clamping |
| vu1 | transform, divide and convert 64 vertices on the CPU, or copy their positions for the GE |

| variant | what runs |
|---|---|
| ctx0 | PS2RC back-end v0: registers in the context, every operand and result clamped |
| ctx | PS2RC v5s4y1: registers in the context, operands known to be clean are not clamped |
| loc | PS2RC v5s4y3: registers in C locals. The control |
| locca2 | loc with the `ca2` clamp |
| vop / vopc | VFPU, one or two instructions per guest instruction, without / with the operand clamp |
| vidiom | VFPU, the whole sequence as `vtfm4.q`, `vmmul.q` or `vdot.t` |
| native | plain C on the FPU, no clamps |
| mem / loc / interp / vfpu | the micro program: `ps2rc.vu.micro_gen` in its two modes, a small interpreter without pipeline timing and flags (a lower bound), by hand |

"Exact" means equal to the model PS2RC uses (from PCSX2: clamped operands, round toward zero, no denormals). A real VU
differs from that model in some last bits; this is not measured here.

`tools/check_vu.py` runs every cell in a PC interpreter: FPU cells must match an independent reference in every bit. The
VFPU is modelled there with round-to-nearest, only to find wrong operands; its real bits come from the PSP log.

Not measured here: the GE's time for transforming vertices (GSGEBENCH), VU data memory and flags in micro programs.

Build: `python tools/gen_vubench.py <PS2RC>`, then `bash tools/build.sh vubench` (WSL, pspdev; needs the TRANSBENCH
runtime headers). Tables: `python tools/analyze.py vubench_01.txt vubench_02.txt`.
