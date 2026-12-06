# Fireworks - GPU

The ObjAsm Fireworks demo with its pixel work moved to the GPU (Direct3D 9 pixel shaders).
The CPU version is in `..\Fireworks - SSE2`.

## What runs where

The simulation is the same code as the CPU version (`Fireworks.inc`): 5 fire shells with 200 sparks
each, 16 motion substeps per step, 60 steps per second, the same air drag, gravity, burn out and
flash values. The GPU does what cost the CPU version most: the full screen blur, the flash and
the copy to the screen.

Each simulation step:

1. `ps_blur` reads the previous frame texture and writes the blurred and faded frame into the other
   texture. The two render target textures (A8R8G8B8, client size) swap every step.
2. The sparks of all 16 substeps are drawn into it as 1 pixel points (`D3DPT_POINTLIST`,
   pretransformed vertices, `ps_point`).

Each displayed frame, `ps_flash` adds the light flash to the current texture and draws it into the
back buffer. `Present` waits for vsync. The steps are paced by the performance counter, so the
animation speed does not depend on the monitor refresh rate.

`ps_blur` reproduces the integer arithmetic of the SSE2 blur: the sum of the 4 neighbours divided
by 4 and truncated, minus the fade level. The truncation matters: the GPU rounds to the nearest
8 bit value when it writes, and without `floor` the trails would never fade out completely.

Differences to the CPU version:

- The flash is computed per pixel (the CPU version uses 2x2 blocks).
- The window can be resized and maximized; the frame always covers the whole client area.
- At the frame edges the blur reads black (the CPU version wraps to the neighbouring scanline).
- The color shifter mode (`FWK_CMode`) is not implemented. It is off in the CPU version too.
- The CPU version's `FireShellRecycle` ends with `fUnload 2` but leaves 4 values on the FPU stack.
  The GPU version uses `fUnload 4`.

## Controls

| Input      | Action                                                  |
|------------|---------------------------------------------------------|
| Esc        | Leave fill screen, otherwise quit                       |
| F11        | Fill screen on or off (borderless, whole monitor)       |
| Space      | Pause and resume                                        |
| G          | Gravity on or off (atmosphere or outer space)           |
| E          | Effects on or off (blur and flash)                      |
| Left click | Explode the shell with the shortest life at the mouse   |

The title bar shows the size, the frame rate and both modes.

## Files

| File                      | Content                                                    |
|---------------------------|------------------------------------------------------------|
| `FireworksGPU.asm`        | Main file                                                  |
| `FireworksGPU_Main.inc`   | Application object: Direct3D host and simulation           |
| `FireworksGPU.hlsl`       | `ps_blur`, `ps_flash` (ps_3_0) and `ps_point` (ps_2_0)     |
| `FireworksGPU.rc`         | Resources; the shader source is the RCDATA resource SHADER |

The Direct3D 9 declarations are shared with the shader demos:
`..\..\Shaders\Common\D3D9Shader.inc` (version C.1.1 added the render target, texture, sampler and
point declarations this project needs). The shaders are compiled at runtime with `D3DCompile`
(d3dcompiler_47.dll, part of Windows 10 and 11).

## Build

Run `Make.cmd` in this folder from cmd or PowerShell (not Git Bash). The project is 64-bit; it
also builds and runs as 32-bit when `WIN64` is changed to `WIN32` in the `SysSetup` line.

## Status (December 2026)

- Builds without errors or warnings (UASM 2.60) as 64 and 32-bit. Both run at 60 fps at
  1280 x 720 and maximized at 2560 x 1017 on the development machine.
- Tested: G, E, Space, Esc, left click, resizing, minimize and restore, maximize.
- The three shaders also compile offline with fxc without warnings.
