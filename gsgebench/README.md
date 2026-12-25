# GSGEBENCH

What it costs to turn PS2 graphics data into the PSP's, on the CPU and on the GE. Measured on hardware:
[results](../results/gsgebench/2026-12-24/README.md). All code and data are synthetic.

| part | contents |
|---|---|
| tex | 8-bit, 4-bit and 32-bit textures of 64 to 256 texels -> the GE's 16-byte x 8-row blocks. "Linear" sources, and sources "from GS order": uploaded as PSMCT32 so that they land right for PSMT8 / PSMT4, as many games store them |
| clut | 256 colours in CSM1 order, PS2 alpha (128 = 1.0) -> 8888, 4444, 5551 |
| mesh | 128 meshes of 64 vertices as the VIF unpacks them (V4-16 position with the ADC bit, V2-16 UV, V4-8 colour) -> 16-byte vertices field by field, 12-byte vertices by words, one triangle list, one strip with degenerate triangles |
| frame | the display list of those meshes: converted every frame, cached vertices, cached lists that are CALLed, with a table lookup, with a checksum of the source |
| GE: 128 meshes | the GE's time for the four vertex forms, strips of 8 to 64 vertices |
| GE: frame commands | commands inline against one CALL a mesh |
| GE: full screen | 480 x 272 passes of PS2 post effects: flat, copy, bilinear, additive, to and from half size; as one sprite and as columns 16 to 128 pixels wide; 32- and 16-bit |

"Cold" = the D-cache is emptied before every pass, and writing the dirty lines back is counted, because the GE reads memory.
The GE part times prebuilt lists from the start until the GE has drawn them; the CPU only waits. The time of an
empty frame list is subtracted. It has its own log.

Limits: "cold" is the D-cache only, the code is warm. The GE meshes are small (30 x 34 pixels), with a 64 x 64 texture that
fits the GE's texture cache: a frame limited by vertices, not by filling.

Already measured by PSPBench and not repeated: vertex formats, texture formats and swizzling on the GE, binds, palette
loads, sprites against triangles, calls of the sceGu library.

Not measured: GIF packets built by the VU1 in a real game, GS features without a GE counterpart (destination alpha
effects, channel shuffles), several GE passes that feed each other within one frame.

`tools/check_gsge.py` runs every CPU case in a PC interpreter against slow reference code; the PSP checks every result in
every segment, and in the GE part the drawn pixels. `tools/check_hw.py` runs SandstonePSPTools' hwcheck with this bench's
one CACHE instruction taken out.

Build: `bash tools/build.sh gsgebench` (WSL, pspdev). Tables: `python tools/analyze.py gsgebench_01.txt gsgebench_02.txt --
gsgebench_ge_01.txt gsgebench_ge_02.txt`.
