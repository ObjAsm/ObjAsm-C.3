; ==================================================================================================
; Title:      DxComputeDemo.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 19: particles moved by a compute shader.
; Notes:      Version 2.0.0, December 2026
;               - New demo, not part of the ObjAsm32 DirectX samples. Needs feature level 11_0.
;               - Up to 1 million particles live in a structured buffer on the GPU. The CPU never
;                 touches them: a compute shader moves them through an unordered access view,
;                 the vertex shader reads them through a shader resource view (there is no
;                 vertex buffer), a geometry shader makes a quad of each and they are added to
;                 the image.
;               - Modes: three moving attractors, a fountain with bouncing drops, a galaxy with
;                 two spiral arms.
;               - F2 next mode, F3 reset, F5 pause, + and - change the number of particles
;                 (64 K to 1 M). Mouse drag orbits the camera, the wheel zooms.
;               - The settings come from ..\DxSetup.dxs (saved by DX_01_Setup). File/Setup changes
;                 them at runtime.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND)            ;Load OOP files and OS related objects

;DX_DEBUG_LAYER equ 1                                   ;D3D11 debug layer messages
% include &COMPath&COM.inc
% include &IncPath&Windows\commdlg.inc
% includelib &LibPath&Windows\comdlg32.lib
% includelib &LibPath&Windows\shell32.lib

include ..\Common\D3D11.inc
include ..\Common\D3D11Setup.inc
include ..\Common\DXMath.inc

% include &IncPath&Windows\Richedit.inc                 ;TextView zoom messages (D3D11About)
% include &IncPath&Windows\CommCtrl.inc                 ;TextView tooltips (D3D11About)
;Load or build the following objects
MakeObjects Primer, Stream, WinPrimer, Window, Button, Hyperlink
MakeObjects Collection, DataCollection, SortedCollection, SortedDataCollection, XWCollection
MakeObjects Dialog, DialogModal, TextView
MakeObjects WinApp, SdiApp

include DxComputeDemo_Shared.inc                        ;Application information
%CStr szAppTitle, "&APP_TITLE"
CStr szSetupFile, "..\DxSetup.dxs"                     ;Saved by DX_01_Setup

D3DAPP_WIDTH    equ   800
D3DAPP_HEIGHT   equ   600

include ..\Common\DialogDX11Setup.inc
include ..\Common\Direct3D11.inc
include ..\Common\D3D11Target.inc
include ..\Common\D3D11Font.inc
include ..\Common\D3D11Camera.inc
include ..\Common\D3D11App.inc

;Particle in the structured buffer, see DxComputeDemo.hlsl
PARTICLE struct
  Pos       DXVECTOR3   <>
  r4Age     REAL4       ?
  Vel       DXVECTOR3   <>
  r4Life    REAL4       ?
PARTICLE ends

;Constant buffer of all stages
SCENE_CONSTANTS struct
  mViewProj       DXMATRIX    <>
  vCamRight       DXVECTOR4   <>                        ;Camera axes in world space
  vCamUp          DXVECTOR4   <>
  vParams         DXVECTOR4   <>                        ;Time step, time, mode, particles
  vAttractor      DXVECTOR4   3 dup(<>)                 ;Position, strength
  vLook           DXVECTOR4   <>                        ;Size, brightness
SCENE_CONSTANTS ends

MODE_ATTRACTORS equ   0
MODE_FOUNTAIN   equ   1
MODE_GALAXY     equ   2

THREADS         equ   256                               ;numthreads of the compute shaders
MAX_PARTICLES   equ   1024*1024
MIN_PARTICLES   equ   64*1024

TEXT_COLOR      equ   0FFFFFFFFh

.const
vTarget     DXVECTOR3   {0.0, 1.0, 0.0}                 ;Camera target
vUpDir      DXVECTOR3   {0.0, 1.0, 0.0}

.data
Setup       D3D11_SETUP   {}                            ;Current settings


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Compute shader particle demo with a mouse controlled orbit camera.

Object Application,, D3D11App
  RedefineMethod    CreateScene
  RedefineMethod    Move,           REAL4
  RedefineMethod    ReleaseScene
  RedefineMethod    Render
  RedefineMethod    ResizeScene
  VirtualMethod     RenderText
  VirtualMethod     SetMode,        DWORD
  VirtualMethod     Toggle,         DWORD, POINTER

  RedefineMethod    OnCommand,      WPARAM, LPARAM
  RedefineMethod    OnKeyDown,      WPARAM, LPARAM
  VirtualEvent      OnLButtonDown,  WM_LBUTTONDOWN
  RedefineMethod    OnLButtonUp,    WPARAM, LPARAM      ;Window uses them too
  RedefineMethod    OnMouseMove,    WPARAM, LPARAM
  VirtualEvent      OnMouseWheel,   WM_MOUSEWHEEL

  DefineVariable    pFont,          $ObjPtr(D3D11Font),     NULL
  DefineVariable    pCamera,        $ObjPtr(D3D11Camera),   NULL
  DefineVariable    pCS,            POINTER,    NULL    ;ID3D11ComputeShader (move)
  DefineVariable    pCSReset,       POINTER,    NULL    ;ID3D11ComputeShader (start positions)
  DefineVariable    pVS,            POINTER,    NULL    ;ID3D11VertexShader
  DefineVariable    pGS,            POINTER,    NULL    ;ID3D11GeometryShader
  DefineVariable    pPS,            POINTER,    NULL    ;ID3D11PixelShader
  DefineVariable    pBuffer,        POINTER,    NULL    ;ID3D11Buffer (structured, particles)
  DefineVariable    pUAV,           POINTER,    NULL    ;ID3D11UnorderedAccessView
  DefineVariable    pSRV,           POINTER,    NULL    ;ID3D11ShaderResourceView
  DefineVariable    pCB,            POINTER,    NULL    ;SCENE_CONSTANTS
  DefineVariable    pBlendAdd,      POINTER,    NULL    ;ID3D11BlendState
  DefineVariable    pNoDepth,       POINTER,    NULL    ;ID3D11DepthStencilState
  DefineVariable    Scene,          SCENE_CONSTANTS, {}
  DefineVariable    dLineHeight,    DWORD,      20
  DefineVariable    dMode,          DWORD,      MODE_ATTRACTORS
  DefineVariable    dParticles,     DWORD,      256*1024
  DefineVariable    bReset,         DWORD,      TRUE    ;Run cs_reset before the next step
  DefineVariable    bDragging,      DWORD,      FALSE
  DefineVariable    sdLastX,        SDWORD,     0
  DefineVariable    sdLastY,        SDWORD,     0
  DefineVariable    r4Yaw,          REAL4,      0.0     ;Orbit angles in radians
  DefineVariable    r4Pitch,        REAL4,      0.45
  DefineVariable    r4Distance,     REAL4,      14.0    ;Orbit radius
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  Wave
; Purpose:    Compute Amplitude * sin(Frequency * Time + Phase).
; Arguments:  Arg1: Amplitude.
;             Arg2: Frequency.
;             Arg3: Phase.
;             Arg4: Time.
; Return:     xmm0 = Result.

Wave proc r4Amp:REAL4, r4Freq:REAL4, r4Phase:REAL4, r4T:REAL4
  local r4Result:REAL4

  fld r4T
  fmul r4Freq
  fadd r4Phase
  fsin
  fmul r4Amp
  fstp r4Result
  movss xmm0, r4Result
  ret
Wave endp


; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateScene
; Purpose:    Create the font, the camera, the shaders, the particle buffer, its views and the
;             states.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xdi xsi
  local pDevice:POINTER, pSource:POINTER, xSize:XWORD, hDC:HDC
  local BD:D3D11_BUFFER_DESC, UAVD:D3D11_UNORDERED_ACCESS_VIEW_DESC
  local SRVD:D3D11_SHADER_RESOURCE_VIEW_DESC, BlD:D3D11_BLEND_DESC, DSD:D3D11_DEPTH_STENCIL_DESC

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  .if [xbx].$Obj(Direct3D11).Setup.dFeatureLevel < D3D_FEATURE_LEVEL_11_0
    invoke MessageBox, [xsi].hWnd, $OfsCStr("Compute shaders 5.0 need a Direct3D feature level 11_0 device."), \
                       offset szAppTitle, MB_OK or MB_ICONERROR
    xor eax, eax
    ExitMethod
  .endif
  mov eax, 3C23D70Ah                                    ;Night: 0.01, 0.01, 0.02
  mov [xsi].r4ClearColor[0], eax
  mov [xsi].r4ClearColor[4], eax
  mov eax, 3CA3D70Ah
  mov [xsi].r4ClearColor[8], eax
  mov [xsi].bReset, TRUE

  ;14 points at the screen resolution
  mov hDC, $invoke(GetDC, 0)
  invoke GetDeviceCaps, hDC, LOGPIXELSY
  invoke MulDiv, eax, 14, 72
  mov [xsi].dLineHeight, eax
  invoke ReleaseDC, 0, hDC

  mov xdi, $New(D3D11Font)
  mov [xsi].pFont, xdi
  OCall xdi::D3D11Font.Init, xsi, xbx, $OfsCStr("Arial"), [xsi].dLineHeight, FW_BOLD
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  mov xdi, $New(D3D11Camera)
  mov [xsi].pCamera, xdi
  OCall xdi::D3D11Camera.Init, xsi
  m2m [xdi].$Obj(D3D11Camera).r4FOV, $CReal4(0.8), eax
  m2m [xdi].$Obj(D3D11Camera).r4ZNear, $CReal4(0.1), eax
  m2m [xdi].$Obj(D3D11Camera).r4ZFar, $CReal4(100.0), eax

  ;Shaders
  invoke DX_GetResource, $OfsCStr("SHADER"), addr xSize
  .if xax == NULL
    xor eax, eax
    ExitMethod
  .endif
  mov pSource, xax
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("cs_main"), $OfsCStrA("cs_5_0"), \
                          addr [xsi].pCS
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("cs_reset"), $OfsCStrA("cs_5_0"), \
                          addr [xsi].pCSReset
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("vs_main"), $OfsCStrA("vs_5_0"), \
                          addr [xsi].pVS
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("gs_main"), $OfsCStrA("gs_5_0"), \
                          addr [xsi].pGS
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_main"), $OfsCStrA("ps_5_0"), \
                          addr [xsi].pPS
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  ;Particle buffer: written by the compute shader, read by the vertex shader
  invoke MemZero, addr BD, sizeof BD
  mov BD.ByteWidth, MAX_PARTICLES*sizeof PARTICLE
  mov BD.Usage, D3D11_USAGE_DEFAULT
  mov BD.BindFlags, D3D11_BIND_UNORDERED_ACCESS or D3D11_BIND_SHADER_RESOURCE
  mov BD.MiscFlags, D3D11_RESOURCE_MISC_BUFFER_STRUCTURED
  mov BD.StructureByteStride, sizeof PARTICLE
  ICall pDevice::ID3D11Device.CreateBuffer, addr BD, NULL, addr [xsi].pBuffer
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke MemZero, addr UAVD, sizeof UAVD
  mov UAVD.Format, DXGI_FORMAT_UNKNOWN
  mov UAVD.ViewDimension, D3D11_UAV_DIMENSION_BUFFER
  mov UAVD.Buffer.NumElements, MAX_PARTICLES
  ICall pDevice::ID3D11Device.CreateUnorderedAccessView, [xsi].pBuffer, addr UAVD, addr [xsi].pUAV
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke MemZero, addr SRVD, sizeof SRVD
  mov SRVD.Format, DXGI_FORMAT_UNKNOWN
  mov SRVD.ViewDimension, D3D11_SRV_DIMENSION_BUFFER
  mov SRVD.Buffer.NumElements, MAX_PARTICLES
  ICall pDevice::ID3D11Device.CreateShaderResourceView, [xsi].pBuffer, addr SRVD, addr [xsi].pSRV
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_CONSTANT_BUFFER, sizeof SCENE_CONSTANTS, \
                                      NULL, D3D11_USAGE_DEFAULT, addr [xsi].pCB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  ;Additive blending without depth buffer: the order does not matter
  invoke MemZero, addr BlD, sizeof BlD
  mov BlD.RenderTarget[0].BlendEnable, TRUE
  mov BlD.RenderTarget[0].SrcBlend, D3D11_BLEND_ONE
  mov BlD.RenderTarget[0].DestBlend, D3D11_BLEND_ONE
  mov BlD.RenderTarget[0].BlendOp, D3D11_BLEND_OP_ADD
  mov BlD.RenderTarget[0].SrcBlendAlpha, D3D11_BLEND_ZERO
  mov BlD.RenderTarget[0].DestBlendAlpha, D3D11_BLEND_ONE
  mov BlD.RenderTarget[0].BlendOpAlpha, D3D11_BLEND_OP_ADD
  mov BlD.RenderTarget[0].RenderTargetWriteMask, D3D11_COLOR_WRITE_ENABLE_ALL
  ICall pDevice::ID3D11Device.CreateBlendState, addr BlD, addr [xsi].pBlendAdd
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke MemZero, addr DSD, sizeof DSD
  mov DSD.DepthEnable, FALSE
  mov DSD.DepthWriteMask, D3D11_DEPTH_WRITE_MASK_ZERO
  mov DSD.DepthFunc, D3D11_COMPARISON_ALWAYS
  mov DSD.FrontFace.StencilFailOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilDepthFailOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilPassOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilFunc, D3D11_COMPARISON_ALWAYS
  invoke MemClone, addr DSD.BackFace, addr DSD.FrontFace, sizeof D3D11_DEPTH_STENCILOP_DESC
  ICall pDevice::ID3D11Device.CreateDepthStencilState, addr DSD, addr [xsi].pNoDepth
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Move
; Purpose:    Set the time step, move the attractors and place the orbit camera.
; Arguments:  Arg1: Time since the last frame in seconds.
; Return:     Nothing.

Method Application.Move, uses xbx xsi, r4Delta:REAL4
  local vEye:DXVECTOR3, r4T:REAL4
  local r4SinY:REAL4, r4CosY:REAL4, r4SinP:REAL4, r4CosP:REAL4

  SetObject xsi
  ;Time step, at most 1/30 s so the simulation stays stable when a frame is late
  .if [xsi].bPaused != FALSE
    mov [xsi].Scene.vParams.x, 0
  .else
    movss xmm0, r4Delta
    minss xmm0, $CReal4(0.0333333)
    movss [xsi].Scene.vParams.x, xmm0
  .endif
  m2m r4T, [xsi].r4Time, eax
  m2m [xsi].Scene.vParams.y, r4T, eax
  cvtsi2ss xmm0, [xsi].dMode
  movss [xsi].Scene.vParams.z, xmm0
  cvtsi2ss xmm0, [xsi].dParticles
  movss [xsi].Scene.vParams.w, xmm0

  ;Attractors on Lissajous curves
  invoke Wave, $CReal4(3.5), $CReal4(0.70), $CReal4(0.0), r4T
  movss [xsi].Scene.vAttractor[0*sizeof DXVECTOR4].x, xmm0
  invoke Wave, $CReal4(1.5), $CReal4(1.10), $CReal4(0.0), r4T
  addss xmm0, $CReal4(1.0)
  movss [xsi].Scene.vAttractor[0*sizeof DXVECTOR4].y, xmm0
  invoke Wave, $CReal4(3.5), $CReal4(0.50), $CReal4(1.5707963), r4T
  movss [xsi].Scene.vAttractor[0*sizeof DXVECTOR4].z, xmm0
  invoke Wave, $CReal4(3.5), $CReal4(0.60), $CReal4(1.5707963), r4T
  movss [xsi].Scene.vAttractor[1*sizeof DXVECTOR4].x, xmm0
  invoke Wave, $CReal4(2.0), $CReal4(0.90), $CReal4(2.5707963), r4T
  addss xmm0, $CReal4(1.0)
  movss [xsi].Scene.vAttractor[1*sizeof DXVECTOR4].y, xmm0
  invoke Wave, $CReal4(-3.5), $CReal4(0.80), $CReal4(0.0), r4T
  movss [xsi].Scene.vAttractor[1*sizeof DXVECTOR4].z, xmm0
  invoke Wave, $CReal4(-3.0), $CReal4(0.40), $CReal4(2.0), r4T
  movss [xsi].Scene.vAttractor[2*sizeof DXVECTOR4].x, xmm0
  invoke Wave, $CReal4(1.5), $CReal4(0.70), $CReal4(0.5), r4T
  addss xmm0, $CReal4(1.0)
  movss [xsi].Scene.vAttractor[2*sizeof DXVECTOR4].y, xmm0
  invoke Wave, $CReal4(3.0), $CReal4(0.90), $CReal4(1.5707963), r4T
  movss [xsi].Scene.vAttractor[2*sizeof DXVECTOR4].z, xmm0
  mov eax, 41400000h                                    ;Strength 12.0
  mov [xsi].Scene.vAttractor[0*sizeof DXVECTOR4].w, eax
  mov [xsi].Scene.vAttractor[1*sizeof DXVECTOR4].w, eax
  mov [xsi].Scene.vAttractor[2*sizeof DXVECTOR4].w, eax
  m2m [xsi].Scene.vLook.x, $CReal4(0.03), eax           ;Size
  ;Brightness = 0.25 * sqrt(256 K / particles): more particles, less light each
  cvtsi2ss xmm0, [xsi].dParticles
  movss xmm1, $CReal4(262144.0)
  divss xmm1, xmm0
  sqrtss xmm1, xmm1
  mulss xmm1, $CReal4(0.25)
  movss [xsi].Scene.vLook.y, xmm1

  ;Eye = Distance * (sin(yaw) cos(pitch), sin(pitch), -cos(yaw) cos(pitch)) + target
  invoke DXM_SinCos, [xsi].r4Yaw, addr r4SinY, addr r4CosY
  invoke DXM_SinCos, [xsi].r4Pitch, addr r4SinP, addr r4CosP
  movss xmm0, r4SinY
  mulss xmm0, r4CosP
  mulss xmm0, [xsi].r4Distance
  movss vEye.x, xmm0
  movss xmm0, r4SinP
  mulss xmm0, [xsi].r4Distance
  addss xmm0, vTarget.y
  movss vEye.y, xmm0
  movss xmm0, r4CosY
  mulss xmm0, r4CosP
  mulss xmm0, [xsi].r4Distance
  xorps xmm1, xmm1
  subss xmm1, xmm0
  movss vEye.z, xmm1
  mov xbx, [xsi].pCamera
  OCall xbx::D3D11Camera.LookAtPoint, addr vEye, offset vTarget, offset vUpDir
  OCall xbx::D3D11Camera.Update, r4Delta
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnCommand
; Purpose:    Event procedure for WM_COMMAND: File/Setup and the View menu, the rest goes to
;             D3D11App.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnCommand, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  .if ax == IDM_FILE_SETUP
    mov xbx, $New(DialogDX11Setup)
    OCall xbx::DialogDX11Setup.Init, xsi, [xsi].hWnd, offset Setup, NULL
    OCall xbx::DialogDX11Setup.Show
    .if eax == IDOK
      OCall xsi.Recreate, offset Setup
    .else
      invoke QueryPerformanceCounter, addr [xsi].qLast  ;Don't jump over the time in the dialog
    .endif
    Destroy xbx
    xor eax, eax
  .elseif ax >= IDM_VIEW_ATTRACTORS && ax <= IDM_VIEW_GALAXY
    movzx eax, ax
    sub eax, IDM_VIEW_ATTRACTORS
    OCall xsi.SetMode, eax
  .elseif ax == IDM_VIEW_RESET
    mov [xsi].bReset, TRUE
    xor eax, eax
  .elseif ax == IDM_VIEW_PAUSE
    OCall xsi.Toggle, IDM_VIEW_PAUSE, addr [xsi].bPaused
  .elseif ax == IDM_VIEW_MORE
    .if [xsi].dParticles < MAX_PARTICLES
      shl [xsi].dParticles, 1
      mov [xsi].bReset, TRUE                            ;The new ones would wait in the ball
    .endif
    xor eax, eax
  .elseif ax == IDM_VIEW_LESS
    .if [xsi].dParticles > MIN_PARTICLES
      shr [xsi].dParticles, 1
    .endif
    xor eax, eax
  .else
    ACall xsi.OnCommand, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnKeyDown
; Purpose:    Event procedure for WM_KEYDOWN: F2, F3, F5, + and - are View menu items.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method Application.OnKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  .if eax == VK_F2
    mov eax, [xsi].dMode                                ;Next mode
    inc eax
    .if eax > MODE_GALAXY
      xor eax, eax
    .endif
    add eax, IDM_VIEW_ATTRACTORS
  .elseif eax == VK_F3
    mov eax, IDM_VIEW_RESET
  .elseif eax == VK_F5
    mov eax, IDM_VIEW_PAUSE
  .elseif eax == VK_ADD || eax == VK_OEM_PLUS
    mov eax, IDM_VIEW_MORE
  .elseif eax == VK_SUBTRACT || eax == VK_OEM_MINUS
    mov eax, IDM_VIEW_LESS
  .else
    ACall xsi.OnKeyDown, wParam, lParam
    ExitMethod
  .endif
  invoke SendMessage, [xsi].hWnd, WM_COMMAND, eax, 0
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnLButtonDown / OnLButtonUp / OnMouseMove / OnMouseWheel
; Purpose:    Orbit camera: drag to turn, wheel to zoom.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method Application.OnLButtonDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  invoke SetCapture, [xsi].hWnd
  mov [xsi].bDragging, TRUE
  mov xax, lParam
  movsx ecx, ax
  mov [xsi].sdLastX, ecx
  shr eax, 16
  movsx ecx, ax
  mov [xsi].sdLastY, ecx
  xor eax, eax
MethodEnd

Method Application.OnLButtonUp, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  .if [xsi].bDragging != FALSE
    mov [xsi].bDragging, FALSE
    invoke ReleaseCapture
  .endif
  ACall xsi.OnLButtonUp, wParam, lParam
MethodEnd

Method Application.OnMouseMove, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  .if [xsi].bDragging != FALSE
    mov xax, lParam
    movsx ecx, ax
    shr eax, 16
    movsx edx, ax
    mov eax, ecx
    sub eax, [xsi].sdLastX
    mov [xsi].sdLastX, ecx
    cvtsi2ss xmm0, eax
    mulss xmm0, $CReal4(0.01)                           ;Radians per pixel
    movss xmm1, [xsi].r4Yaw
    subss xmm1, xmm0
    movss [xsi].r4Yaw, xmm1
    mov eax, edx
    sub eax, [xsi].sdLastY
    mov [xsi].sdLastY, edx
    cvtsi2ss xmm0, eax
    mulss xmm0, $CReal4(0.01)
    movss xmm1, [xsi].r4Pitch
    addss xmm1, xmm0
    maxss xmm1, $CReal4(-1.5)                           ;Don't turn over the poles
    minss xmm1, $CReal4(1.5)
    movss [xsi].r4Pitch, xmm1
  .endif
  ACall xsi.OnMouseMove, wParam, lParam
MethodEnd

Method Application.OnMouseWheel, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  shr eax, 16
  movss xmm0, [xsi].r4Distance
  .if SWORD ptr ax > 0
    mulss xmm0, $CReal4(0.9)
  .else
    mulss xmm0, $CReal4(1.1111111)
  .endif
  maxss xmm0, $CReal4(2.0)
  minss xmm0, $CReal4(50.0)
  movss [xsi].r4Distance, xmm0
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ReleaseScene
; Purpose:    Release the scene resources.
; Arguments:  None.
; Return:     Nothing.

Method Application.ReleaseScene, uses xsi
  SetObject xsi
  SAFE_RELEASE_AND_NULLIFY [xsi].pNoDepth
  SAFE_RELEASE_AND_NULLIFY [xsi].pBlendAdd
  SAFE_RELEASE_AND_NULLIFY [xsi].pCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pSRV
  SAFE_RELEASE_AND_NULLIFY [xsi].pUAV
  SAFE_RELEASE_AND_NULLIFY [xsi].pBuffer
  SAFE_RELEASE_AND_NULLIFY [xsi].pPS
  SAFE_RELEASE_AND_NULLIFY [xsi].pGS
  SAFE_RELEASE_AND_NULLIFY [xsi].pVS
  SAFE_RELEASE_AND_NULLIFY [xsi].pCSReset
  SAFE_RELEASE_AND_NULLIFY [xsi].pCS
  .if [xsi].pCamera != NULL
    Destroy [xsi].pCamera
    mov [xsi].pCamera, NULL
  .endif
  .if [xsi].pFont != NULL
    Destroy [xsi].pFont
    mov [xsi].pFont, NULL
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Render
; Purpose:    Move the particles with the compute shader, then draw them and the text.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xdi xsi
  local pContext:POINTER, pNull:POINTER

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  mov xdi, [xsi].pCamera
  mov pNull, NULL

  ;Constants
  invoke MemClone, addr [xsi].Scene.mViewProj, addr [xdi].$Obj(D3D11Camera).mViewProj, \
                   sizeof DXMATRIX
  m2m [xsi].Scene.vCamRight.x, [xdi].$Obj(D3D11Camera).vRight.x, eax
  m2m [xsi].Scene.vCamRight.y, [xdi].$Obj(D3D11Camera).vRight.y, eax
  m2m [xsi].Scene.vCamRight.z, [xdi].$Obj(D3D11Camera).vRight.z, eax
  m2m [xsi].Scene.vCamUp.x, [xdi].$Obj(D3D11Camera).vUp.x, eax
  m2m [xsi].Scene.vCamUp.y, [xdi].$Obj(D3D11Camera).vUp.y, eax
  m2m [xsi].Scene.vCamUp.z, [xdi].$Obj(D3D11Camera).vUp.z, eax
  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCB, 0, NULL, \
                                                         addr [xsi].Scene, 0, 0
  ICall pContext::ID3D11DeviceContext.CSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.GSSetConstantBuffers, 0, 1, addr [xsi].pCB

  ;Simulation: one thread per particle
  ICall pContext::ID3D11DeviceContext.CSSetUnorderedAccessViews, 0, 1, addr [xsi].pUAV, NULL
  .if [xsi].bReset != FALSE
    mov [xsi].bReset, FALSE
    ICall pContext::ID3D11DeviceContext.CSSetShader, [xsi].pCSReset, NULL, 0
    ICall pContext::ID3D11DeviceContext.Dispatch, MAX_PARTICLES/THREADS, 1, 1
  .endif
  ICall pContext::ID3D11DeviceContext.CSSetShader, [xsi].pCS, NULL, 0
  mov ebx, [xsi].dParticles
  shr ebx, 8                                            ;/ THREADS
  ICall pContext::ID3D11DeviceContext.Dispatch, ebx, 1, 1
  ;The buffer can't be bound for writing and reading at the same time
  ICall pContext::ID3D11DeviceContext.CSSetUnorderedAccessViews, 0, 1, addr pNull, NULL

  ;Drawing: one point per particle, no vertex buffer
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, NULL
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_POINTLIST
  ICall pContext::ID3D11DeviceContext.VSSetShaderResources, 0, 1, addr [xsi].pSRV
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.GSSetShader, [xsi].pGS, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
  ICall pContext::ID3D11DeviceContext.OMSetBlendState, [xsi].pBlendAdd, NULL, 0FFFFFFFFh
  ICall pContext::ID3D11DeviceContext.OMSetDepthStencilState, [xsi].pNoDepth, 0
  ICall pContext::ID3D11DeviceContext.Draw, [xsi].dParticles, 0
  ICall pContext::ID3D11DeviceContext.OMSetBlendState, NULL, NULL, 0FFFFFFFFh
  ICall pContext::ID3D11DeviceContext.OMSetDepthStencilState, NULL, 0
  ICall pContext::ID3D11DeviceContext.VSSetShaderResources, 0, 1, addr pNull
  ICall pContext::ID3D11DeviceContext.GSSetShader, NULL, NULL, 0
  OCall xsi.RenderText
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.RenderText
; Purpose:    Draw the frame rate, the settings and the help.
; Arguments:  None.
; Return:     Nothing.

Method Application.RenderText, uses xbx xdi xsi
  local cBuffer[128]:CHR, sdY:SDWORD

  SetObject xsi
  mov xbx, [xsi].pFont
  OCall xbx::D3D11Font.BeginText
  mov sdY, 4
  invoke wsprintf, addr cBuffer, $OfsCStr("FPS: %u"), [xsi].dFps
  OCall xbx::D3D11Font.DrawAt, 4, sdY, addr cBuffer, TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  invoke wsprintf, addr cBuffer, $OfsCStr("Particles: %u (+/-)"), [xsi].dParticles
  OCall xbx::D3D11Font.DrawAt, 4, sdY, addr cBuffer, TEXT_COLOR

  mov eax, [xsi].dLineHeight
  add sdY, eax
  .if [xsi].dMode == MODE_ATTRACTORS
    mov xdi, $OfsCStr("F2: Attractors")
  .elseif [xsi].dMode == MODE_FOUNTAIN
    mov xdi, $OfsCStr("F2: Fountain")
  .else
    mov xdi, $OfsCStr("F2: Galaxy")
  .endif
  OCall xbx::D3D11Font.DrawAt, 4, sdY, xdi, TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("F3: Reset   F5: Pause"), TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("Drag: Orbit   Wheel: Zoom   Esc: Quit"), \
                              TEXT_COLOR
  OCall xbx::D3D11Font.EndText
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ResizeScene
; Purpose:    Adapt the camera projection to the new back buffer size.
; Arguments:  None.
; Return:     Nothing.

Method Application.ResizeScene, uses xsi
  SetObject xsi
  OCall [xsi].pCamera::D3D11Camera.SetProjection, [xsi].dWidth, [xsi].dHeight
  OCall [xsi].pCamera::D3D11Camera.Update, $CReal4(0.0)
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.SetMode
; Purpose:    Select the simulation, set the radio mark in the View menu and start again.
; Arguments:  Arg1: MODE_ATTRACTORS, MODE_FOUNTAIN or MODE_GALAXY.
; Return:     eax = Zero.

Method Application.SetMode, uses xbx xsi, dMode:DWORD
  SetObject xsi
  m2m [xsi].dMode, dMode, eax
  mov [xsi].bReset, TRUE
  mov ebx, dMode
  add ebx, IDM_VIEW_ATTRACTORS
  invoke GetMenu, [xsi].hWnd
  invoke CheckMenuRadioItem, xax, IDM_VIEW_ATTRACTORS, IDM_VIEW_GALAXY, ebx, MF_BYCOMMAND
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Toggle
; Purpose:    Toggle a switch and the check mark of its menu item.
; Arguments:  Arg1: Menu item ID.
;             Arg2: -> DWORD switch.
; Return:     eax = Zero.

Method Application.Toggle, uses xbx xsi, dItemID:DWORD, pSwitch:POINTER
  SetObject xsi
  mov xax, pSwitch
  xor DWORD ptr [xax], TRUE
  mov ebx, MF_BYCOMMAND or MF_UNCHECKED
  .if DWORD ptr [xax] != FALSE
    mov ebx, MF_BYCOMMAND or MF_CHECKED
  .endif
  invoke GetMenu, [xsi].hWnd
  invoke CheckMenuItem, xax, dItemID, ebx
  xor eax, eax
MethodEnd


.code
start proc                                              ;Program entry point
  SysInit                                               ;Runtime initialization of OOP model

  invoke D3D11Setup_Default, offset Setup
  invoke D3D11Setup_Load, offset szSetupFile, offset Setup

  OCall $ObjTmpl(Application)::Application.Init, offset Setup
  OCall $ObjTmpl(Application)::Application.Run
  OCall $ObjTmpl(Application)::Application.Done

  SysDone                                               ;Runtime finalization of the OOP model
  invoke ExitProcess, 0                                 ;Exit program returning 0 to the OS
start endp

end
