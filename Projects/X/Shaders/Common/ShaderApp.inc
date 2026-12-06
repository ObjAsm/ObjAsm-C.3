; ==================================================================================================
; Title:      ShaderApp.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm shader demos: SDI application that draws a full screen pixel shader with
;             Direct3D 9.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;               - The pixel shader source is the RCDATA resource "SHADER" of the demo. It is
;                 compiled at runtime by D3DCompile (d3dcompiler_47.dll) for ps_3_0, entry point
;                 ps_main. A pass-through vs_3_0 vertex shader is compiled with it.
;               - Each frame sets c0 = (width, height, width / height, time in seconds) and draws
;                 a quad that covers the client area. The shader reads the pixel position from
;                 VPOS (top-left corner of the pixel, y down).
;               - Rendering runs in OnIdle, paced by vsync (D3DPRESENT_INTERVAL_ONE).
;               - The demo must define szAppTitle before including this file.
;               - Keys: Esc = quit, Space = pause.
; ==================================================================================================


CLSSTYLE        equ   CS_BYTEALIGNWINDOW or CS_BYTEALIGNCLIENT
APPSTYLE        equ   WS_OVERLAPPEDWINDOW
APPEXSTYLE      equ   WS_EX_APPWINDOW

CLIENT_WIDTH    equ   800
CLIENT_HEIGHT   equ   600

CStr szShaderClass, "OAC_ShaderDemo"

.const
;Pass-through vertex shader: the quad is given in clip space
cVertexShader   CHRA  "float4 vs_main(float3 p:POSITION):POSITION { return float4(p, 1.0); }"
VERTEX_SHADER_SIZE equ $ - cVertexShader

;Triangle strip that covers the viewport (x, y, z)
QUAD_STRIDE     equ   3*sizeof(REAL4)
QuadVertices    REAL4 -1.0, -1.0, 0.0
                REAL4 -1.0,  1.0, 0.0
                REAL4  1.0, -1.0, 0.0
                REAL4  1.0,  1.0, 0.0


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    SDI application that animates a pixel shader.

Object Application,, SdiApp
  RedefineMethod    Done
  RedefineMethod    Init
  RedefineMethod    OnIdle,         XWORD
  RedefineMethod    OnSize,         WPARAM, LPARAM
  StaticMethod      Startup
  VirtualMethod     CompileShader,  POINTER, XWORD, POINTER, POINTER, POINTER
  VirtualMethod     CreateDevice
  VirtualMethod     CreateShaders
  VirtualMethod     Render
  VirtualMethod     ResetDevice
  VirtualMethod     SetupDevice
  VirtualMethod     ShowFps

  VirtualEvent      OnEraseBkgnd,   WM_ERASEBKGND
  VirtualEvent      OnKeyDown,      WM_KEYDOWN
  VirtualEvent      OnPaint,        WM_PAINT

  DefineVariable    pD3D,           POINTER,    NULL
  DefineVariable    pDevice,        POINTER,    NULL
  DefineVariable    pVertexShader,  POINTER,    NULL
  DefineVariable    pPixelShader,   POINTER,    NULL
  DefineVariable    PresentParams,  D3DPRESENT_PARAMETERS, {}
  DefineVariable    qFrequency,     QWORD,      0       ;Performance counter frequency
  DefineVariable    qStart,         QWORD,      0       ;Counter at time 0
  DefineVariable    qPause,         QWORD,      0       ;Counter when paused
  DefineVariable    qFpsStart,      QWORD,      0       ;Counter at the start of the FPS period
  DefineVariable    dFrames,        DWORD,      0       ;Frames in the FPS period
  DefineVariable    bDeviceLost,    DWORD,      FALSE
  DefineVariable    bPaused,        DWORD,      FALSE
  DefineVariable    r4Constants,    REAL4,      4 dup(0.0)  ;c0 = width, height, aspect, time
ObjectEnd


.code
; ==================================================================================================
;    Application implementation
; ==================================================================================================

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
         D3DCOMPILE_OPTIMIZATION_LEVEL3 or D3DCOMPILE_ENABLE_BACKWARDS_COMPATIBILITY, 0, \
         ppCode, addr pErrors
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
; Purpose:    Compile the vertex shader and the pixel shader resource and create them.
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

  ;Pixel shader from the resource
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
  mov pCode, NULL
  OCall xsi.CompileShader, xbx, xSize, $OfsCStrA("ps_main"), $OfsCStrA("ps_3_0"), addr pCode
  .if SDWORD ptr eax < 0
    xor eax, eax
    ExitMethod
  .endif
  ICall pCode::ID3DBlob.GetBufferPointer
  mov xbx, xax
  ICall [xsi].pDevice::IDirect3DDevice9.CreatePixelShader, xbx, addr [xsi].pPixelShader
  mov edi, eax
  ICall pCode::ID3DBlob.Release
  .if SDWORD ptr edi < 0
    mov [xsi].pPixelShader, NULL
    invoke MessageBox, [xsi].hWnd, $OfsCStr("CreatePixelShader failed."), \
                       offset szAppTitle, MB_OK or MB_ICONERROR
    xor eax, eax
    ExitMethod
  .endif
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Done
; Purpose:    Release all resources.
; Arguments:  None.
; Return:     Nothing.

Method Application.Done, uses xsi
  SetObject xsi
  .if [xsi].pPixelShader != NULL
    ICall [xsi].pPixelShader::IUnknown.Release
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
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Init
; Purpose:    Create the main window, the device and the shaders.
; Arguments:  None.
; Return:     Nothing.

Method Application.Init, uses xsi
  local Rct:RECT

  SetObject xsi
  ACall xsi.Init
  invoke QueryPerformanceFrequency, addr [xsi].qFrequency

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
  invoke CreateWindowEx, APPEXSTYLE, offset szShaderClass, offset szAppTitle, APPSTYLE, \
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

  invoke QueryPerformanceCounter, addr [xsi].qStart
  m2m DWORD ptr [xsi].qFpsStart, DWORD ptr [xsi].qStart, eax
  m2m DWORD ptr [xsi].qFpsStart[4], DWORD ptr [xsi].qStart[4], eax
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
  .if [xsi].pPixelShader == NULL || [xsi].bPaused != FALSE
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
; Purpose:    Esc = quit, Space = pause / resume.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method Application.OnKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  local qNow:QWORD

  SetObject xsi
  mov xax, wParam
  .if eax == VK_ESCAPE
    invoke SendMessage, [xsi].hWnd, WM_CLOSE, 0, 0
  .elseif eax == VK_SPACE
    invoke QueryPerformanceCounter, addr qNow
    .if [xsi].bPaused == FALSE
      m2m DWORD ptr [xsi].qPause, DWORD ptr qNow, eax
      m2m DWORD ptr [xsi].qPause[4], DWORD ptr qNow[4], eax
      mov [xsi].bPaused, TRUE
      invoke SetWindowText, [xsi].hWnd, $OfsCStr("Paused - press Space to resume")
    .else
      ;Shift the start so that the shader time continues where it stopped
      mov eax, DWORD ptr qNow
      mov edx, DWORD ptr qNow[4]
      sub eax, DWORD ptr [xsi].qPause
      sbb edx, DWORD ptr [xsi].qPause[4]
      add DWORD ptr [xsi].qStart, eax
      adc DWORD ptr [xsi].qStart[4], edx
      m2m DWORD ptr [xsi].qFpsStart, DWORD ptr qNow, eax
      m2m DWORD ptr [xsi].qFpsStart[4], DWORD ptr qNow[4], eax
      mov [xsi].dFrames, 0
      mov [xsi].bPaused, FALSE
    .endif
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
; Purpose:    Resize the back buffer.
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
; Method:     Application.Render
; Purpose:    Update c0 and draw one frame.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xsi
  local qNow:QWORD

  SetObject xsi
  .if [xsi].pDevice == NULL || [xsi].pPixelShader == NULL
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

  ;c0.w = seconds since the start (frozen while paused)
  .if [xsi].bPaused != FALSE
    m2m DWORD ptr qNow, DWORD ptr [xsi].qPause, eax
    m2m DWORD ptr qNow[4], DWORD ptr [xsi].qPause[4], eax
  .else
    invoke QueryPerformanceCounter, addr qNow
  .endif
  fild qNow
  fild [xsi].qStart
  fsubp st(1), st(0)
  fild [xsi].qFrequency
  fdivp st(1), st(0)
  fstp [xsi].r4Constants[3*sizeof(REAL4)]
  ;c0.xyz = width, height, aspect ratio
  fild [xsi].PresentParams.BackBufferWidth
  fst [xsi].r4Constants[0*sizeof(REAL4)]
  fild [xsi].PresentParams.BackBufferHeight
  fst [xsi].r4Constants[1*sizeof(REAL4)]
  fdivp st(1), st(0)
  fstp [xsi].r4Constants[2*sizeof(REAL4)]

  ICall [xsi].pDevice::IDirect3DDevice9.BeginScene
  .if SDWORD ptr eax >= 0
    ICall [xsi].pDevice::IDirect3DDevice9.SetPixelShaderConstantF, 0, addr [xsi].r4Constants, 1
    ICall [xsi].pDevice::IDirect3DDevice9.DrawPrimitiveUP, D3DPT_TRIANGLESTRIP, 2, \
                                                          offset QuadVertices, QUAD_STRIDE
    ICall [xsi].pDevice::IDirect3DDevice9.EndScene
  .endif
  ICall [xsi].pDevice::IDirect3DDevice9.Present, NULL, NULL, NULL, NULL
  .if eax == D3DERR_DEVICELOST
    mov [xsi].bDeviceLost, TRUE
  .elseif [xsi].bPaused == FALSE
    inc [xsi].dFrames
    OCall xsi.ShowFps
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ResetDevice
; Purpose:    Reset the device to the current client size and restore its state.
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
  m2m [xsi].PresentParams.BackBufferWidth, Rct.right, eax
  m2m [xsi].PresentParams.BackBufferHeight, Rct.bottom, eax
  ICall [xsi].pDevice::IDirect3DDevice9.Reset, addr [xsi].PresentParams
  mov ebx, eax
  .if SDWORD ptr eax >= 0
    OCall xsi.SetupDevice                               ;Reset discards all states
  .else
    mov [xsi].bDeviceLost, TRUE
  .endif
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.SetupDevice
; Purpose:    Set the shaders and the render states.
; Arguments:  None.
; Return:     Nothing.

Method Application.SetupDevice, uses xsi
  SetObject xsi
  ICall [xsi].pDevice::IDirect3DDevice9.SetRenderState, D3DRS_ZENABLE, FALSE
  ICall [xsi].pDevice::IDirect3DDevice9.SetRenderState, D3DRS_CULLMODE, D3DCULL_NONE
  ICall [xsi].pDevice::IDirect3DDevice9.SetFVF, D3DFVF_XYZ
  ICall [xsi].pDevice::IDirect3DDevice9.SetVertexShader, [xsi].pVertexShader
  ICall [xsi].pDevice::IDirect3DDevice9.SetPixelShader, [xsi].pPixelShader
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ShowFps
; Purpose:    Once per second, show frames per second and the size in the title bar.
; Arguments:  None.
; Return:     Nothing.

Method Application.ShowFps, uses xsi
  local qNow:QWORD, qDelta:QWORD, dFps:DWORD, cTitle[256]:CHR

  SetObject xsi
  invoke QueryPerformanceCounter, addr qNow
  mov eax, DWORD ptr qNow
  mov edx, DWORD ptr qNow[4]
  sub eax, DWORD ptr [xsi].qFpsStart
  sbb edx, DWORD ptr [xsi].qFpsStart[4]
  mov DWORD ptr qDelta, eax
  mov DWORD ptr qDelta[4], edx
  ;Compare delta with the frequency (both are positive)
  .if edx < DWORD ptr [xsi].qFrequency[4]
    ExitMethod
  .elseif edx == DWORD ptr [xsi].qFrequency[4]
    .if eax < DWORD ptr [xsi].qFrequency
      ExitMethod
    .endif
  .endif
  ;fps = frames * frequency / delta
  fild [xsi].dFrames
  fild [xsi].qFrequency
  fmulp st(1), st(0)
  fild qDelta
  fdivp st(1), st(0)
  fistp dFps
  invoke wsprintf, addr cTitle, $OfsCStr("%s  -  %u x %u  -  %u fps"), offset szAppTitle, \
                   [xsi].PresentParams.BackBufferWidth, [xsi].PresentParams.BackBufferHeight, dFps
  invoke SetWindowText, [xsi].hWnd, addr cTitle
  m2m DWORD ptr [xsi].qFpsStart, DWORD ptr qNow, eax
  m2m DWORD ptr [xsi].qFpsStart[4], DWORD ptr qNow[4], eax
  mov [xsi].dFrames, 0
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
  c2m WC.lpszClassName, offset szShaderClass, xax
  mov WC.hIcon, $invoke(LoadIcon, hInstance, $OfsCStr("ICON_APP"))
  mov WC.hCursor, $invoke(LoadCursor, 0, IDC_ARROW)
  m2z WC.hIconSm
  invoke RegisterClassEx, addr WC
MethodEnd
