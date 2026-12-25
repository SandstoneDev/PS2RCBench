# PS2RCBench

**English** · [Русский](README.ru.md)

Benchmarks on a real PSP of how a statically recompiled PlayStation 2 program runs: what each code-generation and
high-level-emulation decision costs in CPU cycles, cache misses and memory stalls. All guest code is synthetic.

| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Icon&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; | Bench | Measures | State |
|---|---|---|---|
| [<img src="docs/images/transbench_icon.png" width="144" height="80" alt="transbench">](transbench/README.md) | [transbench](transbench/README.md) | cost of a guest instruction per code-generation strategy | measured 2026-12-24, [results](results/transbench/2026-12-24/README.md) |
| [<img src="docs/images/icbench_icon.png" width="144" height="80" alt="icbench">](icbench/README.md) | [icbench](icbench/README.md) | code size and placement: instruction cache | measured 2026-12-24, [results](results/icbench/2026-12-24/README.md) |
| [<img src="docs/images/vubench_icon.png" width="144" height="80" alt="vubench">](vubench/README.md) | [vubench](vubench/README.md) | VU0 / VU1 code: FPU, VFPU, interpreter; cycles and accuracy | measured 2026-12-24, [results](results/vubench/2026-12-24/README.md) |
| [<img src="docs/images/gmembench_icon.png" width="144" height="80" alt="gmembench">](gmembench/README.md) | [gmembench](gmembench/README.md) | guest memory: windows, scratchpad, layouts, copies, prefetch | measured 2026-12-24, [results](results/gmembench/2026-12-24/README.md) |
| [<img src="docs/images/gsgebench_icon.png" width="144" height="80" alt="gsgebench">](gsgebench/README.md) | [gsgebench](gsgebench/README.md) | PS2 textures, palettes and meshes to the GE; post effects | measured 2026-12-24, [results](results/gsgebench/2026-12-24/README.md) |
| [<img src="docs/images/sndbench_icon.png" width="144" height="80" alt="sndbench">](sndbench/README.md) | [sndbench](sndbench/README.md) | SPU2 sound: decoder, voices, chunk size, Media Engine | measured 2026-12-24, [results](results/sndbench/2026-12-24/README.md) |
| [<img src="docs/images/meportbench_icon.png" width="144" height="80" alt="meportbench">](meportbench/README.md) | [meportbench](meportbench/README.md) | work for the Media Engine: jobs, handover, sharing, both CPUs and the GE at once | measured 2026-12-24, [results](results/meportbench/2026-12-24/README.md) |
| [<img src="docs/images/pacebench_icon.png" width="144" height="80" alt="pacebench">](pacebench/README.md) | [pacebench](pacebench/README.md) | virtual time, waiting, frame pace, game speed, loading | measured 2026-12-24, [results](results/pacebench/2026-12-24/README.md) |
| [<img src="docs/images/discportbench_icon.png" width="144" height="80" alt="discportbench">](discportbench/README.md) | [discportbench](discportbench/README.md) | a PS2 disc on the Memory Stick: files or image, small reads, loading while the game runs | measured 2026-12-24, [results](results/discportbench/2026-12-24/README.md) |

**The results as porting rules: [REPORT](docs/REPORT.md), [по-русски](docs/REPORT.ru.md).**

The same rules as a skill for AI coding agents, PSP only: [ps2rc-psp-porting](skill/ps2rc-psp-porting/SKILL.md).

How the numbers were made: [METHOD](docs/METHOD.md), [по-русски](docs/METHOD.ru.md). Smaller surprises on the way:
[OBSERVATIONS](docs/OBSERVATIONS.md), [по-русски](docs/OBSERVATIONS.ru.md).

Not a bench: [engine knobs](docs/ENGINEKNOBS.md), [по-русски](docs/ENGINEKNOBS.ru.md): what draw distance, detail, density,
effects and sound cost in one real port.

Not measured on a PSP: [replaybench](replaybench/README.md), link order on a recorded sequence of calls. A cache model on the PC
answered the question, so the built program was never run on hardware.

## Run the benches

`./build_release.sh <version>` packs the nine measured programs into `dist/` and refuses a program whose checksum is not the one
that ran on the console ([MEASURED.md5](results/MEASURED.md5)). `--build` compiles all nine from source into a separate `-src` archive.
Those files differ from the measured ones: the shared code in `common/` changed after the first benches, the measured functions did not.

1. Unzip the archive to the root of the Memory Stick.
2. Set the CPU clock to 333 MHz in ARK. At another clock a bench stops without measuring; PACEBENCH and
   DISCPORTBENCH go on and say "NOT 333 MHz".
3. Start a bench from the XMB. Do not press HOME and do not let the PSP sleep. Each one takes from a few seconds to two minutes.
4. The log is a text file next to the EBOOT.

- **All but PACEBENCH and DISCPORTBENCH use kernel mode through ARK** for a moment, for the CPU's counters or the Media Engine.
- **SNDBENCH and MEPORTBENCH take over the Media Engine.** GMEMBENCH, SNDBENCH and MEPORTBENCH end with a part that could hang
  another console, ICBENCH too; the main log is written before it. If it hangs, switch the PSP off.
- **DISCPORTBENCH writes 270 MB** into its own `disc/` folder on the first start. Delete that folder when you are done.
- Tested on one PSP-3008 with firmware 6.61 and ARK. Other models were not tried.

Rules for every number: real PSP only, CPU at 333 MHz checked by a timed loop at the start and the end of the run,
control / test / control order, noisy cells marked. An emulator is used only to check that a program starts.

Layout: `common/` shared code (log, clock check, timers, counter window), one folder per bench, `results/<bench>/<date>/`
raw logs, `docs/` reports.

Licence: MIT, except the parts from PS2RC (its sound engine and what its translator writes), which are under the PS2RC License: see
[NOTICE](NOTICE). Libraries in the released programs: [THIRD-PARTY-NOTICES](THIRD-PARTY-NOTICES.md).

Based on PS2RC by SandstoneDev: https://github.com/SandstoneDev/PS2RC. Community: https://discord.gg/wV8x46ZTDu

No game code, game data or console firmware is included. Independent project, not affiliated with or endorsed by Sony Interactive
Entertainment or any game publisher; names are used only to say what was measured.
