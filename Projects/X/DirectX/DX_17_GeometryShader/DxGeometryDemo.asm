; ==================================================================================================
; Title:      DxGeometryDemo.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 17: geometry shaders.
; Notes:      Version 2.0.0, December 2026
;               - New demo, not part of the ObjAsm32 DirectX samples.
;               - A spinning torus in front of a star field. Three geometry shaders change the
;                 primitives between the vertex and the pixel shader:
;                 gs_main gets whole triangles. It computes the face normal, shrinks each
;                 triangle around its center and moves it along the face normal (explode). It
;                 also gives each corner a barycentric coordinate, which the pixel shader uses to
;                 draw the edges of a solid wireframe.
;                 gs_normals turns each vertex (point list) into a line along its normal.
;                 gs_star turns each star (one point) into a quad that faces the camera.
;               - F2 next mode (shaded, exploded, solid wireframe), F3 normals, F4 stars, F5
;                 pause. Mouse drag orbits the camera, the wheel zooms.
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

include DxGeometryDemo_Shared.inc                       ;Application information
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

VERTEX struct
  Pos       DXVECTOR3   <>
  Nrm       DXVECTOR3   <>                              ;Stars: brightness, size, color
VERTEX ends

;Constant buffer, see DxGeometryDemo.hlsl
SCENE_CONSTANTS struct
  mWorld          DXMATRIX    <>
  mViewProj       DXMATRIX    <>
  vEyePos         DXVECTOR4   <>
  vLightDir       DXVECTOR4   <>                        ;Direction to the light
  vCamRight       DXVECTOR4   <>                        ;Camera axes in world space
  vCamUp          DXVECTOR4   <>
  vParams         DXVECTOR4   <>                        ;Explode distance, shrink, mode, normal length
SCENE_CONSTANTS ends

MODE_SHADED     equ   0
MODE_EXPLODE    equ   1
MODE_WIREFRAME  equ   2

STARS           equ   1500
STAR_RADIUS     equ   40

MESH_SEGMENTS   equ   48                                ;Around the ring
MESH_SIDES      equ   24                                ;Around the tube
MESH_VERTICES   equ   (MESH_SEGMENTS + 1)*(MESH_SIDES + 1)
MESH_INDICES    equ   MESH_SEGMENTS*MESH_SIDES*6

TEXT_COLOR      equ   0FFFFFFFFh

.const
szPosition  CHRA  "POSITION", 0
szNormal    CHRA  "NORMAL", 0
InputLayout D3D11_INPUT_ELEMENT_DESC \
              {offset szPosition, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, VERTEX.Pos, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset szNormal, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, VERTEX.Nrm, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}

vOrigin     DXVECTOR3   {0.0, 0.0, 0.0}                 ;Camera target
vUpDir      DXVECTOR3   {0.0, 1.0, 0.0}
vLight      DXVECTOR4   {0.398, 0.6965, -0.597, 0.0}    ;Direction to the light, normalized

r4StepA     REAL4   0.13089969                          ;2 Pi / MESH_SEGMENTS
r4StepB     REAL4   0.26179939                          ;2 Pi / MESH_SIDES
r4TwoPi     REAL4   6.2831853

.data
Setup       D3D11_SETUP   {}                            ;Current settings
dRandSeed   DWORD   12345678h

.data?
TorusVertices   VERTEX    MESH_VERTICES dup(<>)
StarVertices    VERTEX    STARS dup(<>)
MeshIndices     WORD      MESH_INDICES dup(?)


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Geometry shader demo with a mouse controlled orbit camera.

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
  DefineVariable    pVS,            POINTER,    NULL    ;ID3D11VertexShader (torus)
  DefineVariable    pPS,            POINTER,    NULL    ;ID3D11PixelShader (torus)
  DefineVariable    pLayout,        POINTER,    NULL    ;ID3D11InputLayout
  DefineVariable    pGS,            POINTER,    NULL    ;ID3D11GeometryShader (triangles)
  DefineVariable    pGSNormals,     POINTER,    NULL    ;Vertex normals
  DefineVariable    pPSColor,       POINTER,    NULL
  DefineVariable    pVSStar,        POINTER,    NULL    ;Stars
  DefineVariable    pGSStar,        POINTER,    NULL
  DefineVariable    pPSStar,        POINTER,    NULL
  DefineVariable    pTorusVB,       POINTER,    NULL    ;ID3D11Buffer
  DefineVariable    pStarVB,        POINTER,    NULL
  DefineVariable    pIB,            POINTER,    NULL
  DefineVariable    pCB,            POINTER,    NULL    ;SCENE_CONSTANTS
  DefineVariable    pBlendAdd,      POINTER,    NULL    ;ID3D11BlendState (stars)
  DefineVariable    pDepthNoWrite,  POINTER,    NULL    ;ID3D11DepthStencilState (stars)
  DefineVariable    pRSNoCull,      POINTER,    NULL    ;ID3D11RasterizerState (stars)
  DefineVariable    Scene,          SCENE_CONSTANTS, {}
  DefineVariable    dLineHeight,    DWORD,      20
  DefineVariable    dMode,          DWORD,      MODE_EXPLODE
  DefineVariable    bNormals,       DWORD,      FALSE
  DefineVariable    bStars,         DWORD,      TRUE
  DefineVariable    bDragging,      DWORD,      FALSE
  DefineVariable    sdLastX,        SDWORD,     0
  DefineVariable    sdLastY,        SDWORD,     0
  DefineVariable    r4Yaw,          REAL4,      0.3     ;Orbit angles in radians
  DefineVariable    r4Pitch,        REAL4,      0.35
  DefineVariable    r4Distance,     REAL4,      5.0     ;Orbit radius
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  RandFloat
; Purpose:    Linear congruential random number generator.
; Arguments:  None.
; Return:     xmm0 = Random number in [0, 1).

RandFloat proc
  imul eax, dRandSeed, 1664525
  add eax, 1013904223
  mov dRandSeed, eax
  shr eax, 9                                            ;23 bit mantissa
  or eax, 3F800000h                                     ;[1, 2)
  movd xmm0, eax
  subss xmm0, $CReal4(1.0)
  ret
RandFloat endp

; --------------------------------------------------------------------------------------------------
; Procedure:  BuildStars
; Purpose:    Fill StarVertices with stars evenly spread on a sphere around the origin. The
;             normal holds the brightness, the size and the color temperature.
;               y = 2 u - 1, a = 2 Pi v, Position = R (sqrt(1 - y^2) cos a, y, sqrt(1 - y^2) sin a)
; Arguments:  None.
; Return:     Nothing.

BuildStars proc uses xdi
  local dStar:DWORD, r4Y:REAL4, r4Ring:REAL4, r4Rand:REAL4

  lea xdi, StarVertices
  mov dStar, 0
  .while dStar < STARS
    invoke RandFloat
    addss xmm0, xmm0
    subss xmm0, $CReal4(1.0)
    movss r4Y, xmm0
    mulss xmm0, xmm0
    movss xmm1, $CReal4(1.0)
    subss xmm1, xmm0
    sqrtss xmm1, xmm1
    mulss xmm1, $CReal4(40.0)                           ;STAR_RADIUS
    movss r4Ring, xmm1
    movss xmm0, r4Y
    mulss xmm0, $CReal4(40.0)
    movss [xdi].VERTEX.Pos.y, xmm0

    invoke RandFloat
    movss r4Rand, xmm0
    fld r4Rand
    fmul r4TwoPi
    fsincos
    fmul r4Ring
    fstp [xdi].VERTEX.Pos.x
    fmul r4Ring
    fstp [xdi].VERTEX.Pos.z

    ;Many faint small stars, few bright large ones
    invoke RandFloat
    movss xmm1, xmm0
    mulss xmm1, xmm1                                    ;u^2
    movss xmm2, xmm1
    mulss xmm1, $CReal4(0.85)
    addss xmm1, $CReal4(0.15)
    movss [xdi].VERTEX.Nrm.x, xmm1                      ;Brightness
    mulss xmm2, xmm2                                    ;u^4
    mulss xmm2, $CReal4(0.35)
    addss xmm2, $CReal4(0.12)
    movss [xdi].VERTEX.Nrm.y, xmm2                      ;Size
    invoke RandFloat
    movss [xdi].VERTEX.Nrm.z, xmm0                      ;Color temperature

    add xdi, sizeof VERTEX
    inc dStar
  .endw
  ret
BuildStars endp

; --------------------------------------------------------------------------------------------------
; Procedure:  BuildMesh
; Purpose:    Fill TorusVertices. Angle a goes around the ring (y axis), angle b around the tube:
;               Position = ((R + r cos b) cos a, r sin b, (R + r cos b) sin a)
;               Normal   = (cos b cos a, sin b, cos b sin a)
; Arguments:  Arg1: Ring radius R.
;             Arg2: Tube radius r.
; Return:     Nothing.

BuildMesh proc uses xdi r4Major:REAL4, r4Minor:REAL4
  local dSeg:DWORD, dSide:DWORD, r4SinA:REAL4, r4CosA:REAL4, r4SinB:REAL4, r4CosB:REAL4

  lea xdi, TorusVertices
  mov dSeg, 0
  .while dSeg <= MESH_SEGMENTS
    fild dSeg
    fmul r4StepA
    fsincos
    fstp r4CosA
    fstp r4SinA
    mov dSide, 0
    .while dSide <= MESH_SIDES
      fild dSide
      fmul r4StepB
      fsincos
      fstp r4CosB
      fstp r4SinB

      fld r4CosB                                        ;Distance from the y axis
      fmul r4Minor
      fadd r4Major
      fld st(0)
      fmul r4CosA
      fstp [xdi].VERTEX.Pos.x
      fmul r4SinA
      fstp [xdi].VERTEX.Pos.z
      fld r4SinB
      fmul r4Minor
      fstp [xdi].VERTEX.Pos.y

      fld r4CosB
      fmul r4CosA
      fstp [xdi].VERTEX.Nrm.x
      m2m [xdi].VERTEX.Nrm.y, r4SinB, eax
      fld r4CosB
      fmul r4SinA
      fstp [xdi].VERTEX.Nrm.z

      add xdi, sizeof VERTEX
      inc dSide
    .endw
    inc dSeg
  .endw
  ret
BuildMesh endp

; --------------------------------------------------------------------------------------------------
; Procedure:  BuildIndices
; Purpose:    Fill MeshIndices: two clockwise triangles per quad, seen from outside,
;             (v0, v2, v1) and (v1, v2, v3) with v0 = (a, b), v1 = (a + 1, b), v2 = (a, b + 1),
;             v3 = (a + 1, b + 1).
; Arguments:  None.
; Return:     Nothing.

BuildIndices proc uses xbx xdi
  lea xdi, MeshIndices
  xor ebx, ebx                                          ;Segment
  .while ebx < MESH_SEGMENTS
    imul eax, ebx, MESH_SIDES + 1                       ;v0 of the first quad
    xor ecx, ecx
    .while ecx < MESH_SIDES
      lea edx, [eax + MESH_SIDES + 1]                   ;v1
      mov [xdi], ax                                     ;v0
      inc eax
      mov [xdi + 2], ax                                 ;v2
      mov [xdi + 4], dx                                 ;v1
      mov [xdi + 6], dx                                 ;v1
      mov [xdi + 8], ax                                 ;v2
      inc edx
      mov [xdi + 10], dx                                ;v3
      add xdi, 12
      inc ecx
    .endw
    inc ebx
  .endw
  ret
BuildIndices endp


; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateScene
; Purpose:    Create the font, the camera, the meshes, the shaders and the states.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xdi xsi
  local pDevice:POINTER, pSource:POINTER, xSize:XWORD, hDC:HDC
  local BD:D3D11_BLEND_DESC, DSD:D3D11_DEPTH_STENCIL_DESC, RD:D3D11_RASTERIZER_DESC

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  mov eax, 3C23D70Ah                                    ;Night sky: 0.01, 0.01, 0.03
  mov [xsi].r4ClearColor[0], eax
  mov [xsi].r4ClearColor[4], eax
  mov eax, 3CF5C28Fh
  mov [xsi].r4ClearColor[8], eax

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
  OCall xbx::Direct3D11.CreateShaders, pSource, xSize, offset InputLayout, lengthof InputLayout, \
                                       addr [xsi].pVS, addr [xsi].pLayout, addr [xsi].pPS
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("gs_main"), $OfsCStrA("gs_4_0"), \
                          addr [xsi].pGS
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("gs_normals"), $OfsCStrA("gs_4_0"), \
                          addr [xsi].pGSNormals
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_color"), $OfsCStrA("ps_4_0"), \
                          addr [xsi].pPSColor
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("vs_star"), $OfsCStrA("vs_4_0"), \
                          addr [xsi].pVSStar
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("gs_star"), $OfsCStrA("gs_4_0"), \
                          addr [xsi].pGSStar
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_star"), $OfsCStrA("ps_4_0"), \
                          addr [xsi].pPSStar
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  ;Meshes
  invoke BuildMesh, $CReal4(1.0), $CReal4(0.45)
  invoke BuildIndices
  mov dRandSeed, 12345678h                              ;The same sky after File/Setup
  invoke BuildStars
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, sizeof TorusVertices, \
                                      offset TorusVertices, D3D11_USAGE_IMMUTABLE, \
                                      addr [xsi].pTorusVB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, sizeof StarVertices, \
                                      offset StarVertices, D3D11_USAGE_IMMUTABLE, \
                                      addr [xsi].pStarVB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_INDEX_BUFFER, sizeof MeshIndices, \
                                      offset MeshIndices, D3D11_USAGE_IMMUTABLE, addr [xsi].pIB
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

  ;Stars: added to the background, depth test without depth writes, both sides
  invoke MemZero, addr BD, sizeof BD
  mov BD.RenderTarget[0].BlendEnable, TRUE
  mov BD.RenderTarget[0].SrcBlend, D3D11_BLEND_ONE
  mov BD.RenderTarget[0].DestBlend, D3D11_BLEND_ONE
  mov BD.RenderTarget[0].BlendOp, D3D11_BLEND_OP_ADD
  mov BD.RenderTarget[0].SrcBlendAlpha, D3D11_BLEND_ZERO
  mov BD.RenderTarget[0].DestBlendAlpha, D3D11_BLEND_ONE
  mov BD.RenderTarget[0].BlendOpAlpha, D3D11_BLEND_OP_ADD
  mov BD.RenderTarget[0].RenderTargetWriteMask, D3D11_COLOR_WRITE_ENABLE_ALL
  ICall pDevice::ID3D11Device.CreateBlendState, addr BD, addr [xsi].pBlendAdd
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  invoke MemZero, addr DSD, sizeof DSD
  mov DSD.DepthEnable, TRUE
  mov DSD.DepthWriteMask, D3D11_DEPTH_WRITE_MASK_ZERO
  mov DSD.DepthFunc, D3D11_COMPARISON_LESS
  mov DSD.StencilReadMask, 0FFh
  mov DSD.StencilWriteMask, 0FFh
  mov DSD.FrontFace.StencilFailOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilDepthFailOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilPassOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilFunc, D3D11_COMPARISON_ALWAYS
  invoke MemClone, addr DSD.BackFace, addr DSD.FrontFace, sizeof D3D11_DEPTH_STENCILOP_DESC
  ICall pDevice::ID3D11Device.CreateDepthStencilState, addr DSD, addr [xsi].pDepthNoWrite
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  invoke MemZero, addr RD, sizeof RD
  mov RD.FillMode, D3D11_FILL_SOLID
  mov RD.CullMode, D3D11_CULL_NONE
  mov RD.DepthClipEnable, TRUE
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRSNoCull
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Move
; Purpose:    Turn the torus, set the explode parameters and place the orbit camera.
; Arguments:  Arg1: Time since the last frame in seconds.
; Return:     Nothing.

Method Application.Move, uses xbx xsi, r4Delta:REAL4
  local vEye:DXVECTOR3, mPart:DXMATRIX, r4Angle:REAL4, r4Explode:REAL4
  local r4SinY:REAL4, r4CosY:REAL4, r4SinP:REAL4, r4CosP:REAL4

  SetObject xsi
  ;Torus: tumbling around x and y
  fld [xsi].r4Time
  fmul $CReal4(0.5)
  fstp r4Angle
  invoke DXM_MatrixRotationX, addr [xsi].Scene.mWorld, r4Angle
  fld [xsi].r4Time
  fmul $CReal4(0.3)
  fstp r4Angle
  invoke DXM_MatrixRotationY, addr mPart, r4Angle
  invoke DXM_MatrixMultiply, addr [xsi].Scene.mWorld, addr [xsi].Scene.mWorld, addr mPart

  ;Explode: e = 0.5 (1 - cos(1.2 t)) goes smoothly from 0 to 1 and back.
  ;Distance = 0.9 e, shrink = 1 - 0.5 e
  .if [xsi].dMode == MODE_EXPLODE
    fld [xsi].r4Time
    fmul $CReal4(1.2)
    fcos
    fld1
    fsubrp st(1), st(0)
    fmul $CReal4(0.5)
    fst r4Explode
    fmul $CReal4(0.9)
    fstp [xsi].Scene.vParams.x
    fld r4Explode
    fmul $CReal4(-0.5)
    fld1
    faddp st(1), st(0)
    fstp [xsi].Scene.vParams.y
  .else
    mov [xsi].Scene.vParams.x, 0
    m2m [xsi].Scene.vParams.y, $CReal4(1.0), eax
  .endif
  cvtsi2ss xmm0, [xsi].dMode
  movss [xsi].Scene.vParams.z, xmm0
  m2m [xsi].Scene.vParams.w, $CReal4(0.15), eax         ;Normal length

  ;Eye = Distance * (sin(yaw) cos(pitch), sin(pitch), -cos(yaw) cos(pitch))
  invoke DXM_SinCos, [xsi].r4Yaw, addr r4SinY, addr r4CosY
  invoke DXM_SinCos, [xsi].r4Pitch, addr r4SinP, addr r4CosP
  movss xmm0, r4SinY
  mulss xmm0, r4CosP
  mulss xmm0, [xsi].r4Distance
  movss vEye.x, xmm0
  movss xmm0, r4SinP
  mulss xmm0, [xsi].r4Distance
  movss vEye.y, xmm0
  movss xmm0, r4CosY
  mulss xmm0, r4CosP
  mulss xmm0, [xsi].r4Distance
  xorps xmm1, xmm1
  subss xmm1, xmm0
  movss vEye.z, xmm1
  mov xbx, [xsi].pCamera
  OCall xbx::D3D11Camera.LookAtPoint, addr vEye, offset vOrigin, offset vUpDir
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
  .elseif ax >= IDM_VIEW_SHADED && ax <= IDM_VIEW_WIREFRAME
    movzx eax, ax
    sub eax, IDM_VIEW_SHADED
    OCall xsi.SetMode, eax
  .elseif ax == IDM_VIEW_NORMALS
    OCall xsi.Toggle, IDM_VIEW_NORMALS, addr [xsi].bNormals
  .elseif ax == IDM_VIEW_STARS
    OCall xsi.Toggle, IDM_VIEW_STARS, addr [xsi].bStars
  .elseif ax == IDM_VIEW_PAUSE
    OCall xsi.Toggle, IDM_VIEW_PAUSE, addr [xsi].bPaused
  .else
    ACall xsi.OnCommand, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnKeyDown
; Purpose:    Event procedure for WM_KEYDOWN: F2 to F5 are View menu items.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method Application.OnKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  .if eax == VK_F2
    mov eax, [xsi].dMode                                ;Next mode
    inc eax
    .if eax > MODE_WIREFRAME
      xor eax, eax
    .endif
    add eax, IDM_VIEW_SHADED
  .elseif eax == VK_F3
    mov eax, IDM_VIEW_NORMALS
  .elseif eax == VK_F4
    mov eax, IDM_VIEW_STARS
  .elseif eax == VK_F5
    mov eax, IDM_VIEW_PAUSE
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
  minss xmm0, $CReal4(20.0)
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
  SAFE_RELEASE_AND_NULLIFY [xsi].pRSNoCull
  SAFE_RELEASE_AND_NULLIFY [xsi].pDepthNoWrite
  SAFE_RELEASE_AND_NULLIFY [xsi].pBlendAdd
  SAFE_RELEASE_AND_NULLIFY [xsi].pCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pIB
  SAFE_RELEASE_AND_NULLIFY [xsi].pStarVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pTorusVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pPSStar
  SAFE_RELEASE_AND_NULLIFY [xsi].pGSStar
  SAFE_RELEASE_AND_NULLIFY [xsi].pVSStar
  SAFE_RELEASE_AND_NULLIFY [xsi].pPSColor
  SAFE_RELEASE_AND_NULLIFY [xsi].pGSNormals
  SAFE_RELEASE_AND_NULLIFY [xsi].pGS
  SAFE_RELEASE_AND_NULLIFY [xsi].pLayout
  SAFE_RELEASE_AND_NULLIFY [xsi].pPS
  SAFE_RELEASE_AND_NULLIFY [xsi].pVS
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
; Purpose:    Draw the stars, the torus, the normals and the text.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xdi xsi
  local pContext:POINTER, dStride:DWORD, dOffset:DWORD

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  mov xdi, [xsi].pCamera

  ;Constants
  invoke MemClone, addr [xsi].Scene.mViewProj, addr [xdi].$Obj(D3D11Camera).mViewProj, \
                   sizeof DXMATRIX
  m2m [xsi].Scene.vEyePos.x, [xdi].$Obj(D3D11Camera).vPosition.x, eax
  m2m [xsi].Scene.vEyePos.y, [xdi].$Obj(D3D11Camera).vPosition.y, eax
  m2m [xsi].Scene.vEyePos.z, [xdi].$Obj(D3D11Camera).vPosition.z, eax
  m2m [xsi].Scene.vCamRight.x, [xdi].$Obj(D3D11Camera).vRight.x, eax
  m2m [xsi].Scene.vCamRight.y, [xdi].$Obj(D3D11Camera).vRight.y, eax
  m2m [xsi].Scene.vCamRight.z, [xdi].$Obj(D3D11Camera).vRight.z, eax
  m2m [xsi].Scene.vCamUp.x, [xdi].$Obj(D3D11Camera).vUp.x, eax
  m2m [xsi].Scene.vCamUp.y, [xdi].$Obj(D3D11Camera).vUp.y, eax
  m2m [xsi].Scene.vCamUp.z, [xdi].$Obj(D3D11Camera).vUp.z, eax
  invoke MemClone, addr [xsi].Scene.vLightDir, offset vLight, sizeof DXVECTOR4
  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCB, 0, NULL, \
                                                         addr [xsi].Scene, 0, 0
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.GSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.PSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLayout
  mov dStride, sizeof VERTEX
  mov dOffset, 0

  ;Stars: one point each, the GS makes the quads
  .if [xsi].bStars != FALSE
    ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_POINTLIST
    ICall pContext::ID3D11DeviceContext.IASetVertexBuffers, 0, 1, addr [xsi].pStarVB, \
                                                            addr dStride, addr dOffset
    ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVSStar, NULL, 0
    ICall pContext::ID3D11DeviceContext.GSSetShader, [xsi].pGSStar, NULL, 0
    ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPSStar, NULL, 0
    ICall pContext::ID3D11DeviceContext.OMSetBlendState, [xsi].pBlendAdd, NULL, 0FFFFFFFFh
    ICall pContext::ID3D11DeviceContext.OMSetDepthStencilState, [xsi].pDepthNoWrite, 0
    ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRSNoCull
    ICall pContext::ID3D11DeviceContext.Draw, STARS, 0
    ICall pContext::ID3D11DeviceContext.OMSetBlendState, NULL, NULL, 0FFFFFFFFh
    ICall pContext::ID3D11DeviceContext.OMSetDepthStencilState, NULL, 0
    ICall pContext::ID3D11DeviceContext.RSSetState, NULL
  .endif

  ;Torus: the GS gets whole triangles
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
  ICall pContext::ID3D11DeviceContext.IASetVertexBuffers, 0, 1, addr [xsi].pTorusVB, \
                                                          addr dStride, addr dOffset
  ICall pContext::ID3D11DeviceContext.IASetIndexBuffer, [xsi].pIB, DXGI_FORMAT_R16_UINT, 0
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.GSSetShader, [xsi].pGS, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
  ICall pContext::ID3D11DeviceContext.DrawIndexed, MESH_INDICES, 0, 0

  ;Normals: the same vertices as points, the GS makes a line of each
  .if [xsi].bNormals != FALSE
    ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_POINTLIST
    ICall pContext::ID3D11DeviceContext.GSSetShader, [xsi].pGSNormals, NULL, 0
    ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPSColor, NULL, 0
    ICall pContext::ID3D11DeviceContext.Draw, MESH_VERTICES, 0
  .endif

  ;The font doesn't use a GS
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
  .if [xsi].dMode == MODE_SHADED
    mov xdi, $OfsCStr("F2: Shaded")
  .elseif [xsi].dMode == MODE_EXPLODE
    mov xdi, $OfsCStr("F2: Exploded")
  .else
    mov xdi, $OfsCStr("F2: Solid wireframe")
  .endif
  OCall xbx::D3D11Font.DrawAt, 4, sdY, xdi, TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("F3: Normals   F4: Stars   F5: Pause"), \
                              TEXT_COLOR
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
; Purpose:    Select the drawing mode and set the radio mark in the View menu.
; Arguments:  Arg1: MODE_SHADED, MODE_EXPLODE or MODE_WIREFRAME.
; Return:     eax = Zero.

Method Application.SetMode, uses xbx xsi, dMode:DWORD
  SetObject xsi
  m2m [xsi].dMode, dMode, eax
  mov ebx, dMode
  add ebx, IDM_VIEW_SHADED
  invoke GetMenu, [xsi].hWnd
  invoke CheckMenuRadioItem, xax, IDM_VIEW_SHADED, IDM_VIEW_WIREFRAME, ebx, MF_BYCOMMAND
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
