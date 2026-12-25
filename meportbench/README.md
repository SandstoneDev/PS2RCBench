# MEPORTBENCH

What a port of a PS2 game can give to the PSP's second CPU, the Media Engine (ME), and what that costs. Measured on
hardware: [results](../results/meportbench/2026-12-24/README.md). All code and data are synthetic.

| part | contents |
|---|---|
| jobs | the same object code on both CPUs from cold caches: 128 meshes to GE vertices, a VU1-like transform, a 256 x 256 texture from GS order, 21 ms of SPU2 sound with 24 voices, LZ unpacking, a checksum, a copy. The transform also on the main CPU's VFPU, which the ME does not have. The ME's output through the cache and uncached |
| handover | a queue of jobs of 1 to 128 meshes, four ways to keep the caches right: whole caches, address ranges, uncached output, input that never changes; against the main CPU doing the job itself |
| share | 128 units: the main CPU alone, the ME alone, 128 single jobs, half and half, and "meet in the middle": the main CPU works from the first unit up, the ME from the last down |
| together | main CPU, ME and GE at once, every mix of four main CPU loads, three ME loads and a GE that draws from textures in RAM: how much each one slows down |
| memory | reads by the ME at and above 0x09000000, inside the program's own block; own log, last |

The rules the code follows: no system calls, libc services, jump tables or VFPU on the ME; the consumer invalidates before it
reads, the producer writes back or stores uncached; every 64-byte line has one writer; shared words are used through the
uncached alias only; everything the ME touches lies below 0x09000000.

"Meet in the middle" needs no atomic operation, which the two CPUs do not have between them. Each one publishes its claim, then
looks at the other's. The ME gives way when they claim the same unit, the main CPU does not; one unit may be done twice.

Already measured by PSPBench (MEBENCH) and not repeated: starting the ME, the time of a single signal, how the main CPU should
wait, the price of cache instructions, the ME's own memory speed.

Not measured: recompiled guest code on the ME. It runs at the main CPU's speed like the jobs here, as long as it uses no VFPU,
system call or function pointer to a kernel stub; which functions of a game qualify is a question to the game.

Limits: in "unpack" with uncached output the ME also reads its own output back uncached, as any LZ code must. In "together" the
main CPU asks for the time and the GE's state after every unit, so its cycles compare only within that part. In "handover"
the ME does nothing else between two jobs; the main CPU has 8 KB of other data in its cache.

Every result is compared with a reference in every round. `tools/check_hw.py` runs SandstonePSPTools' hwcheck with exactly the
instructions of the ME start and the cache functions taken out, and checks what the ME's code calls. In an emulator a thread
plays the ME: that tests the logic, not the caches, and its numbers mean nothing.

Build: `bash tools/build.sh meportbench` (WSL, pspdev). Tables: `python tools/analyze.py meportbench_01.txt meportbench_02.txt`.
