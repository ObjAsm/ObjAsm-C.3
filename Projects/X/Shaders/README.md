# ObjAsm Shader Demos

These are ObjAsm translations of five small Direct3D 9 pixel shader demos from 2018
(abreojosensamblador.net, written for the Siekmanski D3D9 pixel shader framework). The
originals ship as 32-bit EXEs without host source code, so the host here is new ObjAsm code.
The shaders are the original HLSL files, except SeaScape (see below).

| Project  | Shader file    | What it shows                        | Shader author |
|----------|----------------|--------------------------------------|---------------|
| Plasma   | Plasma.hlsl    | Sine wave plasma, yellow             | Alfonso Víctor Caballero Hurtado, 2018 (file shdPlasma.hlsl) |
| CrclMov  | CrclMov.hlsl   | Moving blue rings                    | abreojosensamblador.net, 2018 |
| Noise    | Noise.hlsl     | Scrolling value noise (clouds)       | abreojosensamblador.net, 2018 |
| Random   | Random.hlsl    | Animated random pixels               | abreojosensamblador.net, 2018 |
| SeaScape | SeaScape.hlsl  | Ray marched ocean                    | Alexander Alekseev aka TDM, 2014, CC BY-NC-SA 3.0, HLSL reconstruction |

## How it works

- API: Direct3D 9, windowed, vsync (`D3DPRESENT_INTERVAL_ONE`). Shader model: `ps_3_0` with a
  pass-through `vs_3_0` vertex shader.
- Each demo's `.hlsl` file goes into the EXE as the RCDATA resource `SHADER`. At startup it is
  compiled with `D3DCompile` (d3dcompiler_47.dll, which Windows 10 and 11 include), entry
  point `ps_main`. If compilation fails, the compiler messages are shown in a message box.
- Each frame sets `c0 = (width, height, width / height, time in seconds)`, as the originals
  did, and draws a quad that covers the client area. The shaders read the pixel position from
  `VPOS`, where y points down.
- The shared host is `Common\ShaderApp.inc` (an `SdiApp` descendant called `Application`).
  It renders in `OnIdle`, resets the device when the window size changes and handles device
  loss. Each demo is just `<Name>.asm`, `<Name>_Shared.inc`, `<Name>.rc` and the shader.
- `Common\D3D9Shader.inc` holds the D3D9 and D3DCompiler declarations the host needs.
  `Code\Inc\Windows\d3d9.inc` is not used because its h2incX translation dropped arguments
  of many interface methods (for example `SetPixelShaderConstantF`, `Reset` and `Present`).
- Keys: Esc quits, Space pauses and resumes. The title bar shows the size and the frame rate.

## Build

The projects are 64-bit (`SysSetup OOP, WIN64, WIDE_STRING`). To build one, open a command
prompt in its folder and run `Make.cmd`, the same script the other ObjAsm projects use (it
calls `%OBJASM_PATH%\Build\OA_BUILD.cmd`). Run it from cmd or PowerShell, not Git Bash.

The host also builds and runs as 32-bit: change `WIN64` to `WIN32` in the `SysSetup` line.
I tested this with SeaScape in a scratch copy; the projects themselves stay 64-bit.

## SeaScape is a reconstruction

The 2018 SeaScape upload contained no `.hlsl` file. `SeaScape.hlsl` is an HLSL port of
Alexander Alekseev's public "Seascape" Shadertoy shader, not the original 2018 file. Changes:
GLSL to HLSL syntax (`vec` to `float`, `mix` to `lerp`, `fract` to `frac`), matrix products
rewritten for HLSL row and column order, `VPOS` flipped to the Shadertoy bottom-up convention
and moved to the pixel center, no mouse input, and `pow(max(color, 0), 0.65)` for the final
gamma. The loop counts are the original ones (8 tracing steps, 3 and 5 octaves). fxc reports
about 1418 instruction slots for `ps_3_0`. The license (CC BY-NC-SA 3.0, non-commercial) still
applies to this file.

## Status (December 2026)

- All five build without errors or warnings (UASM 2.60, linker 14.44) and run at 60 fps on the
  development machine. Resizing, minimizing, Space and Esc were tested with SeaScape.
- All shaders were also checked offline with fxc (`/T ps_3_0 /E ps_main`). The only warnings
  are SeaScape's `pow` of possibly negative values (X3571). The original Shadertoy shader has
  the same `pow` calls.
- The animation stops while the window is being dragged or resized, because Windows runs a
  modal loop then and `OnIdle` is not called.
