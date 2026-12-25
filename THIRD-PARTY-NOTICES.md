# Third-party notices

The repository contains no third-party code. (The sound engine comes from PS2RC, by the same author: see [NOTICE](NOTICE).) The programs
of a release, `EBOOT.PBP`, were built with [pspdev](https://github.com/pspdev) and contain parts of these libraries. Each keeps its own
licence.

| library | licence | text |
|---|---|---|
| [PSPSDK](https://github.com/pspdev/pspsdk) (start code, libcglue, debug screen and its font, GU, imports) | BSD style | [PSPSDK.txt](licenses/PSPSDK.txt) |
| [newlib](https://github.com/pspdev/newlib), the C library | several free licences | [COPYING.NEWLIB](licenses/COPYING.NEWLIB) |
| [pthread-embedded](https://github.com/pspdev/pthread-embedded) | GNU LGPL 2.1 or later; its Vita patches MIT, Copyright (c) 2016 Davee | [LGPL-2.1.txt](licenses/LGPL-2.1.txt), [MIT](licenses/pthread-embedded-vita-MIT.txt) |
| libgcc, from [GCC](https://gcc.gnu.org/) 15.2.0 | GPL 3.0 with the GCC Runtime Library Exception | no condition on programs built with GCC |

**pthread-embedded** gets into every program through the toolchain's default libraries; the benches do not call it. You may change it and
link the programs again: the sources of all benches are in this repository, `tools/build.sh <bench>` builds one with the libraries of your
own toolchain. You may take the programs apart to find errors in such a change.

**Custom firmware.** The programs call two functions that the firmware exports (`kuKernelCall`, `kuKernelGetModel`). The sources import
them with their own stubs, [psb_ku.S](common/psb_ku.S), written with PSPSDK's macros. The released programs were linked with the import
library of the CFW SDK instead; it holds only the library's name and the function ids, no code, and the import records are the same.

**Read, not copied.** PCSX2 and psx-spx were read to learn how the hardware behaves. No code was taken from them.
