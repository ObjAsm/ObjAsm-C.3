; ==================================================================================================
; Title:      FireworksGPU_Main.inc
; Author:     G. Friedrich
; Version:    See FireworksGPU.asm
; Purpose:    Fireworks - GPU application object.
; Notes:      The simulation is the one of ..\Fireworks - SSE2\Fireworks.inc (CPU version), unchanged:
;             5 fire shells of 200 sparks, 16 motion substeps per step, 60 steps per second. Only the pixel work
;             moved to the GPU (Direct3D 9):
;               1. ps_blur reads the previous frame texture and writes the blurred, faded frame
;                  into the other texture (the two render target textures swap every step).
;               2. The sparks of all 16 substeps are drawn into it as pretransformed points.
;               3. ps_flash adds the light flash and draws the frame into the back buffer.
;             Rendering runs in OnIdle and is paced by vsync. The simulation steps are paced by
;             the performance counter, so the speed does not depend on the monitor refresh rate.
;             Keys: Esc = leave fill screen or quit, F11 = fill screen on / off (borderless
;             window over the whole monitor), Space = pause, G = gravity on / off,
;             E = effects on / off.
;             Left click: explode the next shell at the mouse position.
; ==================================================================================================


CLSSTYLE        equ   CS_BYTEALIGNWINDOW or CS_BYTEALIGNCLIENT
APPSTYLE        equ   WS_OVERLAPPEDWINDOW
APPEXSTYLE      equ   WS_EX_APPWINDOW

CLIENT_WIDTH    equ   1280
CLIENT_HEIGHT   equ   720

STEP_RATE       equ   60                    ;Simulation steps per second (CPU version: FRAMERATE)
MAX_STEPS       equ   4                     ;Steps per frame at most, then the clock is resynced
SHELL_COUNT     equ   5                     ;Fire shells (one color of Fireworks_ChemTable each)
SHELL_SPARKS    equ   200                   ;Sparks per fire shell
MOTION_STEPS    equ   16                    ;Motion substeps per step, each one is drawn
FADE_LEVEL      equ   1                     ;Subtracted from each color channel per step
VERTEX_COUNT    equ   SHELL_COUNT*SHELL_SPARKS*MOTION_STEPS

CStr szFireworksClass, "OAC_FireworksGPU"

.const
Fireworks_ChemTable DWORD $RGB(000h, 0E0h, 0A0h, 0FFh), \
                          $RGB(000h, 0F0h, 080h, 030h), \
                          $RGB(000h, 0E6h, 0C0h, 080h), \
                          $RGB(000h, 040h, 0B0h, 070h), \
                          $RGB(000h, 0AAh, 0D5h, 080h)
.erre ($ - Fireworks_ChemTable)/sizeof(DWORD) ge SHELL_COUNT, <One color per fire shell needed>

r4Fwk_One       REAL4 1.0

;Pass-through vertex shader: the quad is given in clip space
cVertexShader   CHRA  "float4 vs_main(float3 p:POSITION):POSITION { return float4(p, 1.0); }"
VERTEX_SHADER_SIZE equ $ - cVertexShader

;Triangle strip that covers the viewport (x, y, z)
QUAD_STRIDE     equ   3*sizeof(REAL4)
QuadVertices    REAL4 -1.0, -1.0, 0.0
                REAL4 -1.0,  1.0, 0.0
                REAL4  1.0, -1.0, 0.0
                REAL4  1.0,  1.0, 0.0

Spark struc
  r4X       REAL4   ?                       ;Position
  r4Y       REAL4   ?
  r4XVel    REAL4   ?                       ;Velocity
  r4YVel    REAL4   ?
Spark ends

FireShellHeader struc
  Position  POINT   {?, ?}
  dLife     DWORD   ?
  r4Air     REAL4   ?
FireShellHeader ends

;FireShell struc
;  FireShellHeader {}
;  Spark1  Spark   {}                       ;Array of Sparks
;  Spark2  Spark   {}
;  ...
;FireShell ends

PointVertex struc                           ;D3DFVF_XYZRHW or D3DFVF_DIFFUSE
  r4X       REAL4   ?                       ;Pixel position
  r4Y       REAL4   ?
  r4Z       REAL4   ?
  r4Rhw     REAL4   ?
  dColor    DWORD   ?                       ;Same layout as the DIB pixels of the CPU version
PointVertex ends
POINT_FVF       equ   D3DFVF_XYZRHW or D3DFVF_DIFFUSE

externdef dRandomSeed:DWORD                 ;ObjMem


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    SDI application that simulates the fireworks and renders them with Direct3D 9.

Object Application,, SdiApp
  RedefineMethod    Done
  RedefineMethod    Init
  RedefineMethod    OnIdle,             XWORD
  RedefineMethod    OnSize,             WPARAM, LPARAM
  StaticMethod      Startup
  StaticMethod      CompilePixelShader, POINTER, XWORD, POINTER, POINTER, POINTER
  StaticMethod      CompileShader,      POINTER, XWORD, POINTER, POINTER, POINTER
  StaticMethod      CreateDevice
  StaticMethod      CreateShaders
  StaticMethod      CreateTargets
  StaticMethod      DrawQuad,           POINTER, POINTER
  StaticMethod      FireShellExpodeAG,  POINTER
  StaticMethod      FireShellExpodeOS,  POINTER
  StaticMethod      FireShellRecycle,   POINTER, DWORD, DWORD
  StaticMethod      FireShellRender,    POINTER, DWORD
  StaticMethod      ReleaseTargets
  StaticMethod      Render
  StaticMethod      ResetDevice
  StaticMethod      SetupDevice
  StaticMethod      ShowTitle,          DWORD
  StaticMethod      Step
  StaticMethod      ToggleFillScreen

  VirtualEvent      OnEraseBkgnd,       WM_ERASEBKGND
  VirtualEvent      OnKeyDown,          WM_KEYDOWN
  VirtualEvent      OnLButtonDown,      WM_LBUTTONDOWN
  VirtualEvent      OnPaint,            WM_PAINT

  ;Direct3D
  DefineVariable    pD3D,               POINTER,    NULL
  DefineVariable    pDevice,            POINTER,    NULL
  DefineVariable    pVertexShader,      POINTER,    NULL
  DefineVariable    pBlurShader,        POINTER,    NULL
  DefineVariable    pFlashShader,       POINTER,    NULL
  DefineVariable    pPointShader,       POINTER,    NULL
  DefineVariable    pTexture,           POINTER,    2 dup(NULL)   ;Frame render targets
  DefineVariable    pSurface,           POINTER,    2 dup(NULL)   ;Their level 0 surfaces
  DefineVariable    pBackBuffer,        POINTER,    NULL
  DefineVariable    dCurrent,           DWORD,      0             ;Index of the current frame
  DefineVariable    PresentParams,      D3DPRESENT_PARAMETERS, {}
  DefineVariable    bDeviceLost,        DWORD,      FALSE
  DefineVariable    r4Constants,        REAL4,      8 dup(0.0)    ;c0, c1

  ;Timing
  DefineVariable    qFrequency,         QWORD,      0             ;Performance counter frequency
  DefineVariable    qStepPeriod,        QWORD,      0             ;Counts per simulation step
  DefineVariable    qNextStep,          QWORD,      0             ;Counter of the next step
  DefineVariable    qFpsStart,          QWORD,      0             ;Counter at the FPS period start
  DefineVariable    dFrames,            DWORD,      0             ;Frames in the FPS period
  DefineVariable    bPaused,            DWORD,      FALSE
  DefineVariable    bFillScreen,        DWORD,      FALSE         ;F11 fill screen mode
  DefineVariable    SavedPlacement,     WINDOWPLACEMENT, {}       ;Window placement before fill screen

  ;Simulation (names and values as in the CPU version)
  DefineVariable    dWidth,             DWORD,      0             ;Frame size = back buffer size
  DefineVariable    dHeight,            DWORD,      0
  DefineVariable    pFireShellsMemory,  POINTER,    NULL
  DefineVariable    dFireShellCount,    DWORD,      SHELL_COUNT
  DefineVariable    dFireShellSparks,   DWORD,      SHELL_SPARKS
  DefineVariable    dFireShellSize,     DWORD,      0
  DefineVariable    dMotion,            DWORD,      MOTION_STEPS
  DefineVariable    pVertices,          POINTER,    NULL          ;VERTEX_COUNT PointVertex
  DefineVariable    dVertexCount,       DWORD,      0
  DefineVariable    bGravity,           DWORD,      TRUE          ;Atmosphere or outer space
  DefineVariable    bEffects,           DWORD,      TRUE          ;Blur and flash
  DefineVariable    LightPosition,      POINT,      {0, 0}
  DefineVariable    dFlashIntensity,    DWORD,      0
  DefineVariable    r4FlashFactor,      REAL4,      0.92
  DefineVariable    dMaxPower,          DWORD,      5
  DefineVariable    dMinLife,           DWORD,      500
  DefineVariable    r4Gravity,          REAL4,      0.00024
  DefineVariable    r4XCut,             REAL4,      0.00064
ObjectEnd


.code
; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.CompilePixelShader
; Purpose:    Compile one entry point of the shader source and create the pixel shader.
; Arguments:  Arg1: -> Source text (ANSI).
;             Arg2: Source size in bytes.
;             Arg3: -> Entry point name (ANSI).
;             Arg4: -> Target profile (ANSI).
;             Arg5: -> Variable that receives the pixel shader.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CompilePixelShader, uses xbx xdi xsi, pSource:POINTER, xSize:XWORD, \
                                       pEntry:POINTER, pTarget:POINTER, ppShader:POINTER
  local pCode:POINTER

  SetObject xsi
  mov pCode, NULL
  OCall xsi.CompileShader, pSource, xSize, pEntry, pTarget, addr pCode
  .if SDWORD ptr eax < 0
    xor eax, eax
    ExitMethod
  .endif
  ICall pCode::ID3DBlob.GetBufferPointer
  mov xbx, xax
  mov xdi, ppShader
  ICall [xsi].pDevice::IDirect3DDevice9.CreatePixelShader, xbx, xdi
  mov ebx, eax
  ICall pCode::ID3DBlob.Release
  .if SDWORD ptr ebx < 0
    mov POINTER ptr [xdi], NULL
    invoke MessageBox, [xsi].hWnd, $OfsCStr("CreatePixelShader failed."), \
                       offset szAppTitle, MB_OK or MB_ICONERROR
    xor eax, eax
    ExitMethod
  .endif
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.CompileShader
; Purpose:    Compile HLSL source with D3DCompile. On failure, show the compiler messages.
; Arguments:  Arg1: -> Source text (ANSI).
;             Arg2: Source size in bytes.
;             Arg3: -> Entry point name (ANSI).
;             Arg4: -> Target profile (ANSI).
;             Arg5: -> ID3DBlob pointer that receives the bytecode.
; Return:     eax = HRESULT.

Method Application.CompileShader, uses xbx xsi, pSource:POINTER, xSize:XWORD, pEntry:POINTER, \
                                                pTarget:POINTER, ppCode:POINTER
  local pErrors:POINTER

  SetObject xsi
  mov pErrors, NULL
  invoke D3DCompile, pSource, xSize, $OfsCStrA("SHADER"), NULL, NULL, pEntry, pTarget, \
         D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, ppCode, addr pErrors
  mov ebx, eax
  .if pErrors != NULL
    .if SDWORD ptr ebx < 0
      ICall pErrors::ID3DBlob.GetBufferPointer
      invoke MessageBoxA, [xsi].hWnd, xax, $OfsCStrA("Shader compilation failed"), \
                          MB_OK or MB_ICONERROR
    .endif
    ICall pErrors::ID3DBlob.Release                     ;Warnings are ignored
  .elseif SDWORD ptr ebx < 0
    invoke MessageBox, [xsi].hWnd, $OfsCStr("D3DCompile failed. Is d3dcompiler_47.dll installed?"), \
                       offset szAppTitle, MB_OK or MB_ICONERROR
  .endif
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateDevice
; Purpose:    Create the Direct3D 9 device for the main window.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateDevice, uses xsi
  local Rct:RECT

  SetObject xsi
  invoke GetClientRect, [xsi].hWnd, addr Rct
  m2m [xsi].PresentParams.BackBufferWidth, Rct.right, eax
  m2m [xsi].PresentParams.BackBufferHeight, Rct.bottom, eax
  mov [xsi].PresentParams.BackBufferFormat, D3DFMT_UNKNOWN
  mov [xsi].PresentParams.BackBufferCount, 1
  mov [xsi].PresentParams.SwapEffect, D3DSWAPEFFECT_DISCARD
  m2m [xsi].PresentParams.hDeviceWindow, [xsi].hWnd, xax
  mov [xsi].PresentParams.Windowed, TRUE
  mov [xsi].PresentParams.PresentationInterval, D3DPRESENT_INTERVAL_ONE

  invoke Direct3DCreate9, D3D_SDK_VERSION
  mov [xsi].pD3D, xax
  .if xax == NULL
    xor eax, eax
    ExitMethod
  .endif
  ICall [xsi].pD3D::IDirect3D9.CreateDevice, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, [xsi].hWnd, \
        D3DCREATE_HARDWARE_VERTEXPROCESSING or D3DCREATE_FPU_PRESERVE, \
        addr [xsi].PresentParams, addr [xsi].pDevice
  .if SDWORD ptr eax < 0
    ICall [xsi].pD3D::IDirect3D9.CreateDevice, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, [xsi].hWnd, \
          D3DCREATE_SOFTWARE_VERTEXPROCESSING or D3DCREATE_FPU_PRESERVE, \
          addr [xsi].PresentParams, addr [xsi].pDevice
    .if SDWORD ptr eax < 0
      mov [xsi].pDevice, NULL
      xor eax, eax
      ExitMethod
    .endif
  .endif
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateShaders
; Purpose:    Create the vertex shader and the three pixel shaders of the resource "SHADER".
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateShaders, uses xbx xdi xsi
  local pCode:POINTER, hRes:HANDLE, xSize:XWORD

  SetObject xsi
  ;Vertex shader
  mov pCode, NULL
  OCall xsi.CompileShader, offset cVertexShader, VERTEX_SHADER_SIZE, \
                           $OfsCStrA("vs_main"), $OfsCStrA("vs_3_0"), addr pCode
  .if SDWORD ptr eax < 0
    xor eax, eax
    ExitMethod
  .endif
  ICall pCode::ID3DBlob.GetBufferPointer
  mov xbx, xax
  ICall [xsi].pDevice::IDirect3DDevice9.CreateVertexShader, xbx, addr [xsi].pVertexShader
  mov edi, eax
  ICall pCode::ID3DBlob.Release
  .if SDWORD ptr edi < 0
    mov [xsi].pVertexShader, NULL
    invoke MessageBox, [xsi].hWnd, $OfsCStr("CreateVertexShader failed."), \
                       offset szAppTitle, MB_OK or MB_ICONERROR
    xor eax, eax
    ExitMethod
  .endif

  ;Pixel shaders from the resource
  invoke FindResource, hInstance, $OfsCStr("SHADER"), RT_RCDATA
  mov hRes, xax
  .if xax == NULL
    invoke MessageBox, [xsi].hWnd, $OfsCStr("Shader resource not found."), \
                       offset szAppTitle, MB_OK or MB_ICONERROR
    xor eax, eax
    ExitMethod
  .endif
  invoke SizeofResource, hInstance, hRes
  mov xSize, xax                                        ;Upper half is zero in 64 bit
  invoke LoadResource, hInstance, hRes
  invoke LockResource, xax
  mov xbx, xax
  OCall xsi.CompilePixelShader, xbx, xSize, $OfsCStrA("ps_blur"), $OfsCStrA("ps_3_0"), \
                                addr [xsi].pBlurShader
  .if eax != FALSE
    OCall xsi.CompilePixelShader, xbx, xSize, $OfsCStrA("ps_flash"), $OfsCStrA("ps_3_0"), \
                                  addr [xsi].pFlashShader
    .if eax != FALSE
      ;ps_2_0: ps_3_0 cannot be used with pretransformed vertices (no vertex shader)
      OCall xsi.CompilePixelShader, xbx, xSize, $OfsCStrA("ps_point"), $OfsCStrA("ps_2_0"), \
                                    addr [xsi].pPointShader
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateTargets
; Purpose:    Create the two frame textures in the back buffer size and clear them.
;             They live in D3DPOOL_DEFAULT, so they must be released before a device reset.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateTargets, uses xbx xdi xsi
  SetObject xsi
  m2m [xsi].dWidth, [xsi].PresentParams.BackBufferWidth, eax
  m2m [xsi].dHeight, [xsi].PresentParams.BackBufferHeight, eax
  mov [xsi].dCurrent, 0

  ;Get the back buffer before the render target is changed
  ICall [xsi].pDevice::IDirect3DDevice9.GetRenderTarget, 0, addr [xsi].pBackBuffer
  .if SDWORD ptr eax < 0
    mov [xsi].pBackBuffer, NULL
    xor eax, eax
    ExitMethod
  .endif

  xor ebx, ebx
  .repeat
    lea xdi, [xsi].pTexture[xbx*sizeof(POINTER)]
    ICall [xsi].pDevice::IDirect3DDevice9.CreateTexture, [xsi].dWidth, [xsi].dHeight, 1, \
          D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, xdi, NULL
    .if SDWORD ptr eax < 0
      mov POINTER ptr [xdi], NULL
      xor eax, eax
      ExitMethod
    .endif
    mov xax, [xdi]
    lea xdi, [xsi].pSurface[xbx*sizeof(POINTER)]
    ICall xax::IDirect3DTexture9.GetSurfaceLevel, 0, xdi
    .if SDWORD ptr eax < 0
      mov POINTER ptr [xdi], NULL
      xor eax, eax
      ExitMethod
    .endif
    ICall [xsi].pDevice::IDirect3DDevice9.SetRenderTarget, 0, POINTER ptr [xdi]
    ICall [xsi].pDevice::IDirect3DDevice9.Clear, 0, NULL, D3DCLEAR_TARGET, 0, 0, 0
    inc ebx
  .until ebx == 2
  ICall [xsi].pDevice::IDirect3DDevice9.SetRenderTarget, 0, [xsi].pBackBuffer

  ;c0.xy = size of one texel in texture coordinates
  fld1
  fild [xsi].dWidth
  fdivp st(1), st(0)
  fstp [xsi].r4Constants[0*sizeof(REAL4)]
  fld1
  fild [xsi].dHeight
  fdivp st(1), st(0)
  fstp [xsi].r4Constants[1*sizeof(REAL4)]
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Done
; Purpose:    Release all resources.
; Arguments:  None.
; Return:     Nothing.

Method Application.Done, uses xsi
  SetObject xsi
  .if [xsi].pDevice != NULL
    OCall xsi.ReleaseTargets
  .endif
  .if [xsi].pPointShader != NULL
    ICall [xsi].pPointShader::IUnknown.Release
  .endif
  .if [xsi].pFlashShader != NULL
    ICall [xsi].pFlashShader::IUnknown.Release
  .endif
  .if [xsi].pBlurShader != NULL
    ICall [xsi].pBlurShader::IUnknown.Release
  .endif
  .if [xsi].pVertexShader != NULL
    ICall [xsi].pVertexShader::IUnknown.Release
  .endif
  .if [xsi].pDevice != NULL
    ICall [xsi].pDevice::IDirect3DDevice9.Release
  .endif
  .if [xsi].pD3D != NULL
    ICall [xsi].pD3D::IDirect3D9.Release
  .endif
  .if [xsi].pVertices != NULL
    MemFree [xsi].pVertices
  .endif
  .if [xsi].pFireShellsMemory != NULL
    MemFree [xsi].pFireShellsMemory
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DrawQuad
; Purpose:    Draw a quad that covers the render target with a pixel shader and texture s0.
; Arguments:  Arg1: -> Pixel shader.
;             Arg2: -> Texture for sampler s0.
; Return:     Nothing.
; Note:       c0 (and c1) must be set before.

Method Application.DrawQuad, uses xsi, pShader:POINTER, pTex:POINTER
  SetObject xsi
  ICall [xsi].pDevice::IDirect3DDevice9.SetFVF, D3DFVF_XYZ
  ICall [xsi].pDevice::IDirect3DDevice9.SetVertexShader, [xsi].pVertexShader
  ICall [xsi].pDevice::IDirect3DDevice9.SetPixelShader, pShader
  ICall [xsi].pDevice::IDirect3DDevice9.SetTexture, 0, pTex
  ICall [xsi].pDevice::IDirect3DDevice9.DrawPrimitiveUP, D3DPT_TRIANGLESTRIP, 2, \
                                                        offset QuadVertices, QUAD_STRIDE
  ICall [xsi].pDevice::IDirect3DDevice9.SetTexture, 0, NULL   ;It may be the next render target
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.FireShellExpodeAG
; Purpose:    Explosion effect with Air and Gravity.
; Arguments:  Arg1: -> FireShell.
; Return:     eax = Remaining life.

Method Application.FireShellExpodeAG, uses xdi, pFireShell:POINTER
  SetObject xcx
  mov xdi, pFireShell
  fld [xcx].r4Gravity                                   ;Acceleration due to gravity
  fld [xdi].FireShellHeader.r4Air                       ;Air resistance
  add xdi, sizeof FireShellHeader
  mov eax, [xcx].dFireShellSparks
  dec eax
  shl eax, $Log2(sizeof(Spark))
  add xdi, xax

  align ALIGN_CODE
  .repeat
    fld [xdi].Spark.r4XVel                              ;x velocity
    fmul st(0), st(1)                                   ;Deceleration by air
    fst [xdi].Spark.r4XVel
    fadd [xdi].Spark.r4X                                ;x coordinate
    fstp [xdi].Spark.r4X
    fld [xdi].Spark.r4YVel                              ;y velocity
    fmul st(0), st(1)                                   ;Deceleration by air
    fadd st(0), st(2)                                   ;Gravity
    fst [xdi].Spark.r4YVel
    fadd [xdi].Spark.r4Y                                ;y coordinate
    fstp [xdi].Spark.r4Y
    sub xdi, sizeof(Spark)
    sub xax, sizeof(Spark)
  .until CARRY?
  fUnload 2
  dec [xdi - sizeof FireShellHeader + sizeof(Spark)].FireShellHeader.dLife
  mov eax, [xdi - sizeof FireShellHeader + sizeof(Spark)].FireShellHeader.dLife  ;Return life
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.FireShellExpodeOS
; Purpose:    Explosion effect in Outer Space.
; Arguments:  Arg1: -> FireShell.
; Return:     eax = Remaining life.

Method Application.FireShellExpodeOS, uses xdi, pFireShell:POINTER
  SetObject xcx
  mov xdi, pFireShell
  add xdi, sizeof FireShellHeader
  mov eax, [xcx].dFireShellSparks
  dec eax
  shl eax, $Log2(sizeof(Spark))
  add xdi, xax

  align ALIGN_CODE
  .repeat
    fld [xdi].Spark.r4X                                 ;x coordinate
    fadd [xdi].Spark.r4XVel                             ;x velocity
    fstp [xdi].Spark.r4X
    fld [xdi].Spark.r4Y                                 ;y coordinate
    fadd [xdi].Spark.r4YVel                             ;y velocity
    fstp [xdi].Spark.r4Y
    sub xdi, sizeof(Spark)
    sub xax, sizeof(Spark)
  .until CARRY?
  dec [xdi - sizeof FireShellHeader + sizeof(Spark)].FireShellHeader.dLife
  mov eax, [xdi - sizeof FireShellHeader + sizeof(Spark)].FireShellHeader.dLife  ;Return life
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.FireShellRecycle
; Purpose:    Recycle fire shell.
; Arguments:  Arg1: -> FireShell.
;             Arg2: X position.
;             Arg3: Y position.
; Return:     Nothing.

Method Application.FireShellRecycle, uses xbx xdi xsi, pFireShell:POINTER, dx1:DWORD, dy1:DWORD
  local dVar1:DWORD, dVar2:DWORD

  SetObject xsi
  mov xdi, pFireShell
  mov eax, dx1
  mov [xdi].FireShellHeader.Position.x, eax
  mov [xsi].LightPosition.x, eax
  mov eax, dy1
  mov [xdi].FireShellHeader.Position.y, eax
  mov [xsi].LightPosition.y, eax
  mov eax, [xsi].dFlashIntensity                        ;having only one light source
  add eax, 3200                                         ;3200 million jouls...!
  mov [xsi].dFlashIntensity, eax                        ;add if previous lighting not extinguished

  invoke Random32, 20
  inc eax
  imul [xsi].dMinLife
  mov ebx, eax                                          ;Sync explosions by mouse clicks with rest
  mov eax, [xdi].FireShellHeader.dLife                  ;by maintaining minimum delay of dMminLife'
  xor edx, edx
  idiv [xsi].dMinLife
  add edx, ebx
  mov [xdi].FireShellHeader.dLife, edx

  invoke Random32, 30
  add eax, 10
  mov dVar1, eax
  mov dVar2, 10000
  fld1
  fild dVar1
  fidiv dVar2
  fsubp st(1), st(0)
  fstp [xdi].FireShellHeader.r4Air
  add xdi, sizeof FireShellHeader
  fild dy1
  fild dx1
  mov dVar1, 1000
  fild dVar1                                            ;1000 (constant)
  invoke Random32, [xsi].dMaxPower
  inc eax
  mov dVar1, eax
  fild dVar1                                            ;Power
  mov ebx, [xsi].dFireShellSparks
  dec ebx
  shl ebx, $Log2(sizeof(Spark))
  add xdi, xbx

  align ALIGN_CODE                                      ;Cycle trough all Sparks
  .repeat
    invoke Random32, 2000
    mov dVar2, eax
    fild dVar2
    fsub st(0), st(2)
    fdiv st(0), st(2)
    fmul st(0), st(1)
    fstp [xdi].Spark.r4XVel
    fld st(0)
    fmul st(0), st(0)
    fld [xdi].Spark.r4XVel
    fmul st(0), st(0)
    fsubp st(1), st(0)
    fsqrt
    invoke Random32, 2000
    mov dVar2, eax
    fild dVar2
    fsub st(0), st(3)
    fdiv st(0), st(3)
    fmulp st(1), st(0)
    fstp [xdi].Spark.r4YVel
    fld st(2)
    fstp [xdi].Spark.r4X
    fld st(3)
    fstp [xdi].Spark.r4Y
    sub xdi, sizeof(Spark)
    sub xbx, sizeof(Spark)
  .until CARRY?
  fUnload 4                                             ;CPU version: fUnload 2 (leaks 2 registers)
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.FireShellRender
; Purpose:    Append the visible sparks of a fire shell to the point list.
; Arguments:  Arg1: -> FireShell.
;             Arg2: Spark color (D3DCOLOR).
; Return:     Nothing.
; Note:       A spark burns out when its horizontal speed drops to r4XCut, as in the CPU version.
;             Points outside the frame are clipped by the GPU.

Method Application.FireShellRender, uses xbx xdi xsi, pFireShell:POINTER, dColor:DWORD
  SetObject xsi
  mov xdi, pFireShell
  add xdi, sizeof FireShellHeader
  mov eax, [xsi].dVertexCount
  imul eax, sizeof(PointVertex)
  mov xbx, [xsi].pVertices
  add xbx, xax                                          ;xbx -> next free vertex
  movss xmm1, [xsi].r4XCut
  mov ecx, [xsi].dFireShellSparks
  mov edx, dColor

  align ALIGN_CODE
  .repeat
    mov eax, [xdi].Spark.r4XVel
    and eax, 7FFFFFFFh                                  ;|x velocity|
    movd xmm0, eax
    comiss xmm1, xmm0
    .if CARRY?                                          ;r4XCut < |x velocity| => still burning
      m2m [xbx].PointVertex.r4X, [xdi].Spark.r4X, eax
      m2m [xbx].PointVertex.r4Y, [xdi].Spark.r4Y, eax
      mov [xbx].PointVertex.r4Z, 0
      m2m [xbx].PointVertex.r4Rhw, r4Fwk_One, eax
      mov [xbx].PointVertex.dColor, edx
      add xbx, sizeof(PointVertex)
      inc [xsi].dVertexCount
    .endif
    add xdi, sizeof(Spark)
    dec ecx
  .until ZERO?
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Init
; Purpose:    Create the main window, the device, the shaders and the simulation memory.
; Arguments:  None.
; Return:     Nothing.

Method Application.Init, uses xsi
  local Rct:RECT

  SetObject xsi
  ACall xsi.Init
  invoke QueryPerformanceFrequency, addr [xsi].qFrequency
  ;qStepPeriod = qFrequency / STEP_RATE
  mov Rct.left, STEP_RATE
  fild [xsi].qFrequency
  fidiv Rct.left
  fistp [xsi].qStepPeriod
  mov dRandomSeed, $32($invoke(GetTickCount))

  ;Simulation memory, zeroed: all shells start expired and are recycled in the first step
  mov eax, [xsi].dFireShellSparks
  imul eax, sizeof(Spark)
  add eax, sizeof FireShellHeader
  mov [xsi].dFireShellSize, eax
  imul eax, [xsi].dFireShellCount
  mov [xsi].pFireShellsMemory, $MemAlloc(eax, MEM_INIT_ZERO)
  mov [xsi].pVertices, $MemAlloc(VERTEX_COUNT*sizeof(PointVertex))
  .if [xsi].pFireShellsMemory == NULL || [xsi].pVertices == NULL
    invoke MessageBox, 0, $OfsCStr("Out of memory."), offset szAppTitle, MB_OK or MB_ICONERROR
    ExitMethod
  .endif

  mov Rct.left, 0
  mov Rct.top, 0
  mov Rct.right, CLIENT_WIDTH
  mov Rct.bottom, CLIENT_HEIGHT
  invoke AdjustWindowRectEx, addr Rct, APPSTYLE, FALSE, APPEXSTYLE
  mov eax, Rct.right
  sub eax, Rct.left
  mov Rct.right, eax
  mov eax, Rct.bottom
  sub eax, Rct.top
  mov Rct.bottom, eax
  invoke CreateWindowEx, APPEXSTYLE, offset szFireworksClass, offset szAppTitle, APPSTYLE, \
                         CW_USEDEFAULT, CW_USEDEFAULT, Rct.right, Rct.bottom, \
                         NULL, NULL, hInstance, pSelf
  .if [xsi].hWnd == 0
    ExitMethod
  .endif

  OCall xsi.CreateDevice
  .if eax == FALSE
    invoke MessageBox, [xsi].hWnd, $OfsCStr("The Direct3D 9 device could not be created."), \
                       offset szAppTitle, MB_OK or MB_ICONERROR
    invoke DestroyWindow, [xsi].hWnd
    ExitMethod
  .endif
  OCall xsi.CreateShaders
  .if eax == FALSE
    invoke DestroyWindow, [xsi].hWnd
    ExitMethod
  .endif
  OCall xsi.SetupDevice
  OCall xsi.CreateTargets
  .if eax == FALSE
    invoke MessageBox, [xsi].hWnd, $OfsCStr("The render target textures could not be created."), \
                       offset szAppTitle, MB_OK or MB_ICONERROR
    invoke DestroyWindow, [xsi].hWnd
    ExitMethod
  .endif

  invoke QueryPerformanceCounter, addr [xsi].qNextStep
  m2m DWORD ptr [xsi].qFpsStart, DWORD ptr [xsi].qNextStep, eax
  m2m DWORD ptr [xsi].qFpsStart[4], DWORD ptr [xsi].qNextStep[4], eax
  invoke ShowWindow, [xsi].hWnd, SW_SHOWNORMAL
  invoke UpdateWindow, [xsi].hWnd
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnEraseBkgnd
; Purpose:    Avoid flicker: Direct3D covers the whole client area.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = TRUE.

Method Application.OnEraseBkgnd,, wParam:WPARAM, lParam:LPARAM
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnIdle
; Purpose:    Render the next frame.
; Arguments:  Arg1: Number of OnIdle calls since the last message.
; Return:     eax = Non zero to keep getting OnIdle calls.

Method Application.OnIdle, uses xsi, xCount:XWORD
  SetObject xsi
  .if [xsi].pPointShader == NULL || [xsi].bPaused != FALSE
    xor eax, eax
    ExitMethod
  .endif
  invoke IsIconic, [xsi].hWnd
  .if eax != FALSE
    xor eax, eax                                        ;Wait for the next message
    ExitMethod
  .endif
  OCall xsi.Render
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnKeyDown
; Purpose:    Esc = leave fill screen or quit, F11 = fill screen on / off, Space = pause / resume,
;             G = gravity on / off, E = effects on / off.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method Application.OnKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  .if eax == VK_ESCAPE
    .if [xsi].bFillScreen != FALSE                      ;Esc leaves fill screen first
      OCall xsi.ToggleFillScreen
    .else
      invoke SendMessage, [xsi].hWnd, WM_CLOSE, 0, 0
    .endif
  .elseif eax == VK_F11
    OCall xsi.ToggleFillScreen
  .elseif eax == VK_SPACE
    .if [xsi].bPaused == FALSE
      mov [xsi].bPaused, TRUE
      invoke SetWindowText, [xsi].hWnd, $OfsCStr("Paused - press Space to resume")
    .else
      ;Restart the clocks, so that the simulation continues where it stopped
      invoke QueryPerformanceCounter, addr [xsi].qNextStep
      m2m DWORD ptr [xsi].qFpsStart, DWORD ptr [xsi].qNextStep, eax
      m2m DWORD ptr [xsi].qFpsStart[4], DWORD ptr [xsi].qNextStep[4], eax
      mov [xsi].dFrames, 0
      mov [xsi].bPaused, FALSE
    .endif
  .elseif eax == 'G'
    xor [xsi].bGravity, TRUE
    OCall xsi.ShowTitle, 0
  .elseif eax == 'E'
    xor [xsi].bEffects, TRUE
    OCall xsi.ShowTitle, 0
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnLButtonDown
; Purpose:    Explode the shell with the shortest remaining life at the mouse position.
; Arguments:  Arg1: Key flags.
;             Arg2: Mouse position (client coordinates).
; Return:     eax = Zero.

Method Application.OnLButtonDown, uses xbx xdi xsi, wParam:WPARAM, lParam:LPARAM
  local dPosX:DWORD, dPosY:DWORD

  SetObject xsi
  .if [xsi].pFireShellsMemory != NULL && [xsi].bPaused == FALSE
    mov xax, lParam
    movsx ecx, ax
    mov dPosX, ecx
    sar eax, 16
    movsx eax, ax
    mov dPosY, eax
    mov xdi, [xsi].pFireShellsMemory                    ;xdi -> shell with the shortest life
    mov xdx, xdi
    mov ebx, [xsi].dFireShellCount
    .repeat
      mov eax, [xdx].FireShellHeader.dLife
      .if SDWORD ptr eax < [xdi].FireShellHeader.dLife
        mov xdi, xdx
      .endif
      mov eax, [xsi].dFireShellSize
      add xdx, xax
      dec ebx
    .until ZERO?
    OCall xsi.FireShellRecycle, xdi, dPosX, dPosY
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnPaint
; Purpose:    Draw a frame (needed while paused and during sizing).
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method Application.OnPaint, uses xsi, wParam:WPARAM, lParam:LPARAM
  local PS:PAINTSTRUCT

  SetObject xsi
  invoke BeginPaint, [xsi].hWnd, addr PS
  invoke EndPaint, [xsi].hWnd, addr PS
  OCall xsi.Render
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnSize
; Purpose:    Resize the back buffer and the frame textures.
; Arguments:  Arg1: Resize type.
;             Arg2: New client width (low word) and height (high word).
; Return:     eax = Zero.

Method Application.OnSize, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  ACall xsi.OnSize, wParam, lParam
  .if [xsi].pDevice != NULL && wParam != SIZE_MINIMIZED
    mov xax, lParam
    movzx ecx, ax
    shr eax, 16
    .if ecx != 0 && eax != 0
      .if ecx != [xsi].PresentParams.BackBufferWidth || eax != [xsi].PresentParams.BackBufferHeight
        OCall xsi.ResetDevice
      .endif
      OCall xsi.Render
    .endif
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ReleaseTargets
; Purpose:    Release the frame textures and the back buffer reference.
; Arguments:  None.
; Return:     Nothing.

Method Application.ReleaseTargets, uses xbx xsi
  SetObject xsi
  ICall [xsi].pDevice::IDirect3DDevice9.SetTexture, 0, NULL
  .if [xsi].pBackBuffer != NULL
    ICall [xsi].pDevice::IDirect3DDevice9.SetRenderTarget, 0, [xsi].pBackBuffer
    ICall [xsi].pBackBuffer::IUnknown.Release
    mov [xsi].pBackBuffer, NULL
  .endif
  xor ebx, ebx
  .repeat
    mov xax, [xsi].pSurface[xbx*sizeof(POINTER)]
    .if xax != NULL
      ICall xax::IUnknown.Release
      mov [xsi].pSurface[xbx*sizeof(POINTER)], NULL
    .endif
    mov xax, [xsi].pTexture[xbx*sizeof(POINTER)]
    .if xax != NULL
      ICall xax::IUnknown.Release
      mov [xsi].pTexture[xbx*sizeof(POINTER)], NULL
    .endif
    inc ebx
  .until ebx == 2
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Render
; Purpose:    Run the simulation steps that are due and draw one frame.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xsi
  local qNow:QWORD, r4Radius:REAL4

  SetObject xsi
  .if [xsi].pDevice == NULL || [xsi].pPointShader == NULL
    ExitMethod
  .endif
  .if [xsi].bDeviceLost != FALSE
    ICall [xsi].pDevice::IDirect3DDevice9.TestCooperativeLevel
    .if eax == D3DERR_DEVICELOST
      invoke Sleep, 50                                  ;Not yet possible to reset
      ExitMethod
    .elseif eax == D3DERR_DEVICENOTRESET
      OCall xsi.ResetDevice
      .if SDWORD ptr eax < 0
        invoke Sleep, 50
        ExitMethod
      .endif
    .endif
    mov [xsi].bDeviceLost, FALSE
  .endif
  .if [xsi].pTexture[0] == NULL || [xsi].pTexture[sizeof(POINTER)] == NULL
    ExitMethod
  .endif

  ICall [xsi].pDevice::IDirect3DDevice9.BeginScene
  .if SDWORD ptr eax >= 0
    ;Simulation steps that are due
    .if [xsi].bPaused == FALSE
      invoke QueryPerformanceCounter, addr qNow
      xor ebx, ebx
      .while ebx < MAX_STEPS
        mov eax, DWORD ptr qNow
        mov edx, DWORD ptr qNow[4]
        sub eax, DWORD ptr [xsi].qNextStep
        sbb edx, DWORD ptr [xsi].qNextStep[4]
        .break .if SIGN?                                ;Not yet due
        OCall xsi.Step
        mov eax, DWORD ptr [xsi].qStepPeriod
        mov edx, DWORD ptr [xsi].qStepPeriod[4]
        add DWORD ptr [xsi].qNextStep, eax
        adc DWORD ptr [xsi].qNextStep[4], edx
        inc ebx
      .endw
      .if ebx == MAX_STEPS                              ;Too far behind (e.g. window dragged)
        mov eax, DWORD ptr qNow
        mov edx, DWORD ptr qNow[4]
        add eax, DWORD ptr [xsi].qStepPeriod
        adc edx, DWORD ptr [xsi].qStepPeriod[4]
        mov DWORD ptr [xsi].qNextStep, eax
        mov DWORD ptr [xsi].qNextStep[4], edx
      .endif
    .endif

    ;Current frame + flash => back buffer. c1 = light x, light y, 1/radius, gain
    mov eax, [xsi].dFlashIntensity
    shr eax, 1                                          ;Light radius, as in the CPU version
    .if eax >= 2 && [xsi].bEffects != FALSE
      mov r4Radius, eax
      fild r4Radius
      fld1
      fdivrp st(1), st(0)                               ;1/radius
      fstp [xsi].r4Constants[6*sizeof(REAL4)]
      fld1
      fstp [xsi].r4Constants[7*sizeof(REAL4)]
    .else
      mov [xsi].r4Constants[6*sizeof(REAL4)], 0
      mov [xsi].r4Constants[7*sizeof(REAL4)], 0         ;No light
    .endif
    fild [xsi].LightPosition.x
    fstp [xsi].r4Constants[4*sizeof(REAL4)]
    fild [xsi].LightPosition.y
    fstp [xsi].r4Constants[5*sizeof(REAL4)]
    ICall [xsi].pDevice::IDirect3DDevice9.SetRenderTarget, 0, [xsi].pBackBuffer
    ICall [xsi].pDevice::IDirect3DDevice9.SetPixelShaderConstantF, 0, addr [xsi].r4Constants, 2
    mov eax, [xsi].dCurrent
    mov xbx, [xsi].pTexture[xax*sizeof(POINTER)]
    OCall xsi.DrawQuad, [xsi].pFlashShader, xbx
    ICall [xsi].pDevice::IDirect3DDevice9.EndScene
  .endif
  ICall [xsi].pDevice::IDirect3DDevice9.Present, NULL, NULL, NULL, NULL
  .if eax == D3DERR_DEVICELOST
    mov [xsi].bDeviceLost, TRUE
  .elseif [xsi].bPaused == FALSE
    inc [xsi].dFrames
    OCall xsi.ShowTitle, 1
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ResetDevice
; Purpose:    Reset the device to the current client size and recreate the frame textures.
; Arguments:  None.
; Return:     eax = HRESULT.

Method Application.ResetDevice, uses xbx xsi
  local Rct:RECT

  SetObject xsi
  invoke GetClientRect, [xsi].hWnd, addr Rct
  .if Rct.right == 0 || Rct.bottom == 0
    mov eax, D3DERR_DEVICENOTRESET
    ExitMethod
  .endif
  OCall xsi.ReleaseTargets                              ;D3DPOOL_DEFAULT resources
  m2m [xsi].PresentParams.BackBufferWidth, Rct.right, eax
  m2m [xsi].PresentParams.BackBufferHeight, Rct.bottom, eax
  ICall [xsi].pDevice::IDirect3DDevice9.Reset, addr [xsi].PresentParams
  mov ebx, eax
  .if SDWORD ptr eax >= 0
    OCall xsi.SetupDevice                               ;Reset discards all states
    OCall xsi.CreateTargets
    .if eax == FALSE
      OCall xsi.ReleaseTargets
      mov ebx, D3DERR_DEVICENOTRESET
      mov [xsi].bDeviceLost, TRUE
    .endif
  .else
    mov [xsi].bDeviceLost, TRUE
  .endif
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.SetupDevice
; Purpose:    Set the render and sampler states.
; Arguments:  None.
; Return:     Nothing.
; Note:       Point sampling and a black border: the blur reads exact texel values and the
;             frame edges fade like the inner pixels.

Method Application.SetupDevice, uses xsi
  SetObject xsi
  ICall [xsi].pDevice::IDirect3DDevice9.SetRenderState, D3DRS_ZENABLE, FALSE
  ICall [xsi].pDevice::IDirect3DDevice9.SetRenderState, D3DRS_CULLMODE, D3DCULL_NONE
  ICall [xsi].pDevice::IDirect3DDevice9.SetSamplerState, 0, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER
  ICall [xsi].pDevice::IDirect3DDevice9.SetSamplerState, 0, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER
  ICall [xsi].pDevice::IDirect3DDevice9.SetSamplerState, 0, D3DSAMP_BORDERCOLOR, 0
  ICall [xsi].pDevice::IDirect3DDevice9.SetSamplerState, 0, D3DSAMP_MAGFILTER, D3DTEXF_POINT
  ICall [xsi].pDevice::IDirect3DDevice9.SetSamplerState, 0, D3DSAMP_MINFILTER, D3DTEXF_POINT
  ICall [xsi].pDevice::IDirect3DDevice9.SetSamplerState, 0, D3DSAMP_MIPFILTER, D3DTEXF_NONE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ShowTitle
; Purpose:    Show size, frames per second and modes in the title bar.
; Arguments:  Arg1: TRUE = only once per second (FPS update), FALSE = now.
; Return:     Nothing.

Method Application.ShowTitle, uses xbx xdi xsi, dPeriodic:DWORD
  local qNow:QWORD, qDelta:QWORD, dFps:DWORD, cTitle[256]:CHR

  SetObject xsi
  invoke QueryPerformanceCounter, addr qNow
  mov eax, DWORD ptr qNow
  mov edx, DWORD ptr qNow[4]
  sub eax, DWORD ptr [xsi].qFpsStart
  sbb edx, DWORD ptr [xsi].qFpsStart[4]
  mov DWORD ptr qDelta, eax
  mov DWORD ptr qDelta[4], edx
  .if dPeriodic != FALSE
    ;Compare delta with the frequency (both are positive)
    .if edx < DWORD ptr [xsi].qFrequency[4]
      ExitMethod
    .elseif edx == DWORD ptr [xsi].qFrequency[4]
      .if eax < DWORD ptr [xsi].qFrequency
        ExitMethod
      .endif
    .endif
  .endif
  .if [xsi].bPaused != FALSE
    ExitMethod
  .endif
  ;fps = frames * frequency / delta
  fild [xsi].dFrames
  fild [xsi].qFrequency
  fmulp st(1), st(0)
  fild qDelta
  fdivp st(1), st(0)
  fistp dFps
  .if [xsi].bGravity != FALSE
    mov xbx, $OfsCStr("atmosphere")
  .else
    mov xbx, $OfsCStr("outer space")
  .endif
  .if [xsi].bEffects != FALSE
    mov xdi, $OfsCStr("on")
  .else
    mov xdi, $OfsCStr("off")
  .endif
  invoke wsprintf, addr cTitle, $OfsCStr("%s  -  %u x %u  -  %u fps  -  G: %s, E: %s"), \
                   offset szAppTitle, [xsi].dWidth, [xsi].dHeight, dFps, xbx, xdi
  invoke SetWindowText, [xsi].hWnd, addr cTitle
  .if dPeriodic != FALSE
    m2m DWORD ptr [xsi].qFpsStart, DWORD ptr qNow, eax
    m2m DWORD ptr [xsi].qFpsStart[4], DWORD ptr qNow[4], eax
    mov [xsi].dFrames, 0
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Startup
; Purpose:    Register the window class.
; Arguments:  None.
; Return:     Nothing.

Method Application.Startup
  local WC:WNDCLASSEX

  mov WC.cbSize, sizeof(WNDCLASSEX)
  mov WC.style, CLSSTYLE
  m2m WC.lpfnWndProc, $MethodAddr(Application.WndProc), xax
  m2z WC.cbClsExtra
  m2z WC.cbWndExtra
  m2m WC.hInstance, hInstance, xax
  m2z WC.hbrBackground
  m2z WC.lpszMenuName
  c2m WC.lpszClassName, offset szFireworksClass, xax
  mov WC.hIcon, $invoke(LoadIcon, hInstance, $OfsCStr("ICON_APP"))
  mov WC.hCursor, $invoke(LoadCursor, 0, IDC_ARROW)
  m2z WC.hIconSm
  invoke RegisterClassEx, addr WC
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Step
; Purpose:    One simulation step (one frame of the CPU version): move all sparks through the
;             motion substeps, then blur the previous frame and draw the sparks into it.
; Arguments:  None.
; Return:     Nothing.
; Note:       Must be called between BeginScene and EndScene.

Method Application.Step, uses xbx xdi xsi
  local dMotion:DWORD, dColor:DWORD, dPosX:DWORD, dPosY:DWORD, pSrc:POINTER, pDst:POINTER

  SetObject xsi
  ;The CPU version decays the flash after displaying it, i.e. before the next step
  fild [xsi].dFlashIntensity
  fmul [xsi].r4FlashFactor
  fistp [xsi].dFlashIntensity

  ;Simulation, as in Fireworks.FireThread. Each substep adds the visible sparks to the point list.
  mov [xsi].dVertexCount, 0
  m2m dMotion, [xsi].dMotion, eax
  align ALIGN_CODE
  .repeat
    mov ebx, [xsi].dFireShellCount                      ;ebx = ColorIndex
    mov xdi, [xsi].pFireShellsMemory
    align ALIGN_CODE
    .repeat
      lea xax, Fireworks_ChemTable
      m2m dColor, [xax + xbx*sizeof(DWORD) - sizeof(DWORD)], ecx
      OCall xsi.FireShellRender, xdi, dColor            ;xdi -> FireShell
      .if [xsi].bGravity != FALSE
        OCall xsi.FireShellExpodeAG, xdi
      .else
        OCall xsi.FireShellExpodeOS, xdi
      .endif
      test eax, eax
      .if SIGN?                                         ;Expired?
        mov dPosY, $32($invoke(Random32, [xsi].dHeight))
        mov eax, [xsi].dWidth
        shl eax, 1
        invoke Random32, eax
        mov edx, [xsi].dWidth
        shr edx, 1
        sub eax, edx
        mov dPosX, eax
        OCall xsi.FireShellRecycle, xdi, dPosX, dPosY
      .endif
      mov eax, [xsi].dFireShellSize
      add xdi, xax                                      ;Move to next FireShell
      dec ebx
    .until ZERO?
    dec dMotion
  .until ZERO?

  ;GPU: blur the previous frame into the other texture, which becomes the current one
  mov eax, [xsi].dCurrent
  mov xcx, [xsi].pTexture[xax*sizeof(POINTER)]
  mov pSrc, xcx
  xor eax, 1
  mov [xsi].dCurrent, eax
  mov xcx, [xsi].pSurface[xax*sizeof(POINTER)]
  mov pDst, xcx
  ICall [xsi].pDevice::IDirect3DDevice9.SetRenderTarget, 0, pDst
  .if [xsi].bEffects != FALSE
    mov dPosX, FADE_LEVEL
    fild dPosX
    fstp [xsi].r4Constants[2*sizeof(REAL4)]
    ICall [xsi].pDevice::IDirect3DDevice9.SetPixelShaderConstantF, 0, addr [xsi].r4Constants, 1
    OCall xsi.DrawQuad, [xsi].pBlurShader, pSrc
  .else
    ICall [xsi].pDevice::IDirect3DDevice9.Clear, 0, NULL, D3DCLEAR_TARGET, 0, 0, 0
  .endif

  ;Sparks as 1 pixel points
  .if [xsi].dVertexCount != 0
    ICall [xsi].pDevice::IDirect3DDevice9.SetVertexShader, NULL
    ICall [xsi].pDevice::IDirect3DDevice9.SetPixelShader, [xsi].pPointShader
    ICall [xsi].pDevice::IDirect3DDevice9.SetFVF, POINT_FVF
    ICall [xsi].pDevice::IDirect3DDevice9.DrawPrimitiveUP, D3DPT_POINTLIST, [xsi].dVertexCount, \
                                                          [xsi].pVertices, sizeof(PointVertex)
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ToggleFillScreen
; Purpose:    F11: switch between the normal window and a borderless window that covers the whole
;             monitor the window is on. The placement before is saved and restored.
;             WM_SIZE adapts the rendering to the new size.
; Arguments:  None.
; Return:     Nothing.

Method Application.ToggleFillScreen, uses xsi
  local MonInfo:MONITORINFO, dWidth:DWORD, dHeight:DWORD

  SetObject xsi
  .if [xsi].bFillScreen == FALSE
    mov [xsi].SavedPlacement.length_, sizeof WINDOWPLACEMENT
    invoke GetWindowPlacement, [xsi].hWnd, addr [xsi].SavedPlacement
    mov MonInfo.cbSize, sizeof MONITORINFO
    invoke MonitorFromWindow, [xsi].hWnd, MONITOR_DEFAULTTONEAREST
    invoke GetMonitorInfo, xax, addr MonInfo
    mov eax, MonInfo.rcMonitor.right
    sub eax, MonInfo.rcMonitor.left
    mov dWidth, eax
    mov eax, MonInfo.rcMonitor.bottom
    sub eax, MonInfo.rcMonitor.top
    mov dHeight, eax
    mov [xsi].bFillScreen, TRUE
    invoke SetWindowLongPtr, [xsi].hWnd, GWL_STYLE, WS_POPUP or WS_VISIBLE
    invoke SetWindowPos, [xsi].hWnd, HWND_TOP, MonInfo.rcMonitor.left, MonInfo.rcMonitor.top, \
                         dWidth, dHeight, SWP_FRAMECHANGED or SWP_NOOWNERZORDER
  .else
    mov [xsi].bFillScreen, FALSE
    invoke SetWindowLongPtr, [xsi].hWnd, GWL_STYLE, APPSTYLE or WS_VISIBLE
    invoke SetWindowPlacement, [xsi].hWnd, addr [xsi].SavedPlacement
    invoke SetWindowPos, [xsi].hWnd, NULL, 0, 0, 0, 0, SWP_NOMOVE or SWP_NOSIZE or SWP_NOZORDER or \
                         SWP_NOOWNERZORDER or SWP_FRAMECHANGED
  .endif
MethodEnd
