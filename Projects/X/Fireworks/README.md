# ObjAsm Fireworks: GDI, SSE2, AVX2 and GPU

This folder holds four versions of the same fireworks demo. They all use the same simulation
(5 fire shells of 200 sparks, 16 motion substeps per frame, air drag and gravity, x87 math). Only
the pixel work differs: the blur that leaves the trails, the light flash after each explosion, and
the copy to the screen.

| Folder             | Blur and flash                                    | Copy to the screen     |
|--------------------|---------------------------------------------------|------------------------|
| `Fireworks - GDI`  | Original 2006 code: MMX blur 12 bytes per step, flash one 2x2 block per step (x87 square root, MMX add) | GDI `SetDIBitsToDevice` |
| `Fireworks - SSE2` | SSE2: blur 16 bytes per step, flash one 2x2 block per step (scalar SSE float math) | GDI `SetDIBitsToDevice` |
| `Fireworks - AVX2` | AVX2 + FMA3: blur 32 bytes per step, flash 8 blocks (16 pixels) per step | GDI `SetDIBitsToDevice` |
| `Fireworks - GPU`  | Direct3D 9 pixel shaders, flash per pixel          | `Present` with vsync   |

All four have the same controls: Esc quits, F11 switches fill screen on and off (a borderless window
over the whole monitor; Esc leaves it first), Space pauses, G switches gravity (atmosphere or outer
space), E switches the effects (blur and flash), and a left click explodes a shell at the mouse. The
window can be resized. The caption shows the size, the frame rate and the modes. All four run at
60 fps. The AVX2 version refuses to start on a CPU without AVX2.

The GDI version is the original demo of July 2006 with the application of the SSE2 version (and so
the same features): only its blur and flash are still the MMX / x87 code of 2006.

## Speed comparison

Measured on 2026-12-05 on an Intel Core i7-4770K (Haswell, 3.5 GHz, 16 GB DDR3-1600) with an
NVIDIA GeForce GTX 660, Windows 10 Home 22H2 (build 19045), screen 2560 x 1080 at 59 Hz, 64-bit
builds. The normal versions are locked to 60 fps, so the measurement uses timing copies that run
as fast as they can (`Benchmark\run_bench.py` makes, builds and measures them):

- CPU versions (GDI, SSE2, AVX2): no frame pacing. The flash is forced at full strength (radius
  1600 pixels at the center, as right after an explosion), so it is computed every frame. Blur,
  flash, screen copy and the whole frame are timed with `QueryPerformanceCounter`.
- GPU version: no vsync, one simulation step per frame. The GPU passes cannot be timed one by one
  from the CPU, so only the whole frame is given.

Times are in milliseconds per frame, the median of five one second averages (after three seconds
of warm-up). The raw samples are in `Benchmark\results.csv`.

**1280 x 720**

| Version | Blur | Flash | Screen copy | Whole frame | Frames per second |
|---------|-----:|------:|------------:|------------:|------------------:|
| GDI     | 1.24 |  3.80 |        1.62 |        6.69 |               150 |
| SSE2    | 0.56 |  3.23 |        1.80 |        5.73 |               180 |
| AVX2    | 0.32 |  0.33 |        1.67 |        2.38 |               421 |
| GPU     |    - |     - |           - |        0.34 |             2 906 |

**2560 x 1017 (maximized)**

| Version | Blur | Flash | Screen copy | Whole frame | Frames per second |
|---------|-----:|------:|------------:|------------:|------------------:|
| GDI     | 3.39 | 10.13 |        3.66 |       17.13 |                58 |
| SSE2    | 1.46 |  8.98 |        6.21 |       16.68 |                60 |
| AVX2    | 1.22 |  1.35 |        5.60 |        8.21 |               122 |
| GPU     |    - |     - |           - |        0.57 |             1 755 |

The simulation itself takes less than 0.1 ms per frame in every version.

## What the numbers say

- **Blur:** SSE2 is 2.2 times faster than the MMX code of 2006 (16 bytes per step instead of 12,
  fewer instructions). AVX2 adds only 1.2 to 1.8 times more: the blur does little arithmetic per
  byte, so at the larger size it is limited by memory bandwidth, not by the vector width.
- **Flash:** the scalar SSE flash is only 1.1 to 1.2 times faster than the x87 flash; both compute
  one square root per 2x2 block with a branch. AVX2 computes 8 blocks at once without a branch and
  is 7 to 12 times faster than both.
- **Screen copy:** the GDI copy takes 1.6 to 1.8 ms at 720p in all three CPU versions and 3.7 to
  6.2 ms maximized (it varies from run to run). With AVX2 it is the largest part of the frame. No
  SIMD code can speed it up.
- **GPU:** a whole frame takes 0.3 to 0.6 ms, 7 to 14 times less than AVX2 and 20 to 30 times less
  than the 2006 code. The frame never leaves the graphics card, so there is no copy to the screen.
- At 60 fps the frame budget is 16.7 ms. Maximized with a full flash, the 2006 code just misses it
  (58 fps), SSE2 just reaches it, AVX2 uses about half of it and the GPU version about 3 %.

## Build

Each folder has its own `Make.cmd`. Run it from cmd or PowerShell (as `.\Make.cmd NOPAUSE`), not
Git Bash. The projects are 64-bit and also build as 32-bit when `WIN64` is changed to `WIN32` in
the `SysSetup` line. The GPU version shares its Direct3D 9 declarations with the shader demos
(`..\Shaders\Common\D3D9Shader.inc`); its own README describes how it works.

To repeat the speed comparison, run `python Benchmark\run_bench.py` (Python 3). It writes the
timing copies to `%TEMP%\FireworksBench`, builds them, runs each one at 1280 x 720 and maximized
(the windows open on the screen for about two minutes), and saves `results.csv` and
`machine.txt` in the `Benchmark` folder (replacing the previous results).
