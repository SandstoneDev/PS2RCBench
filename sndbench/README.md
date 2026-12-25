# SNDBENCH

What the PS2's sound chip (SPU2, 48 ADPCM voices) costs in software, on the main CPU and on the Media Engine. Measured on
hardware: [results](../results/sndbench/2026-12-24/README.md). The sounds are synthetic: triangle waves and noise, encoded here.

| part | contents |
|---|---|
| adpcm | one decoded sample: PS2RC's decoder, a faster integer one, one on the VFPU |
| voices | 8, 16, 24 and 48 voices, 22 and 48 kHz sounds: PS2RC's engine (`spu2_lite`), and a renderer that decodes, resamples and adds voice by voice, integer and VFPU |
| engine | moving volumes and envelopes, chunks of 256 to 32 frames, only the loudest voices mixed, state without samples, nearest sample, 44.1 kHz output, no voice at all |
| banks | reading 1 MB from the Memory Stick in pieces of 4 to 64 KB: the game waits, or a thread below or above it reads |
| Media Engine | the same engine and voices on the ME; what a memory-bound loop on the main CPU loses meanwhile, and the ME by it |

The results of the integer renderer are the engine's bit for bit. The VFPU renderer works in floats and does not clamp inside
the decoder; its largest error is in the log. Both work for voices with constant volume and envelope only; the engine's
general path is needed for the others.

"ms a frame" in the results means 1/30 s of sound: 1600 frames at 48 kHz.

Limits: warm caches, nothing else between two chunks, voices spread over 128 KB of sounds. Reverb, noise voices and pitch
modulation are not in the engine. The banks part reads this program's own EBOOT.PBP again and again (180 KB); one Memory
Stick is not another. Copying a bank inside the memory is GMEMBENCH's subject.

The ME's cycles are those of the engine alone. A command also costs two flushes of the ME's D-cache and, on the main CPU, a
write-back of its D-cache and the invalidation of the samples (its cycles are in the log). The main CPU's cycles include
interrupts, the ME has none. "ME cycles per us" compares the ME's counter with the system clock.

The Media Engine is started once through ARK's kubridge (`common/psb_me.c`, from PSPBench's MEBENCH) and held in reset before
the program exits. Sleep is blocked until then. An emulator has no Media Engine: that part is skipped there.

Every segment is checked against the engine's reference loops, samples and state; the check itself is tested once for every
case with one wrong sample. `tools/check_hw.py` runs SandstonePSPTools' hwcheck with exactly the instructions of the ME start
taken out, and checks that the ME's code calls nothing it must not.

Build: `bash tools/build.sh sndbench` (WSL, pspdev). Tables: `python tools/analyze.py sndbench_01.txt sndbench_02.txt -- sndbench_me_01.txt
sndbench_me_02.txt`.
