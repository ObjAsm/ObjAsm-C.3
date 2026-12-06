; ==================================================================================================
; Title:      DxShadowDemo.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 16: shadow mapping with percentage closer filtering.
; Notes:      Version 2.0.0, December 2026
;               - New demo, not part of the ObjAsm32 DirectX samples.
;               - A sun (directional light) turns slowly around a tumbling torus and five
;                 bouncing balls on a floor.
;               - Pass 1 draws the scene seen from the sun into a 2048 x 2048 depth texture (no
;                 pixel shader, orthographic projection, slope scaled depth bias in the rasterizer
;                 state). Pass 2 draws the scene from the camera; each pixel is moved into the
;                 light's space and compared with the stored depth.
;               - Filters: one point sample (hard edges) or 3 x 3 / 5 x 5 percentage closer
;                 filtering with a comparison sampler. Each SampleCmp tests 2 x 2 texels and
;                 blends them bilinearly, so the edges are smooth.
;               - F2 next filter, F3 shows the shadow map in the corner, F4 depth bias on/off
;                 (without it the lit surfaces get "shadow acne"), F5 pause. Mouse drag orbits
;                 the camera, the wheel zooms.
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

include DxShadowDemo_Shared.inc                         ;Application information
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
  Nrm       DXVECTOR3   <>
VERTEX ends

;Constant buffer, see DxShadowDemo.hlsl
SCENE_CONSTANTS struct
  mWorld          DXMATRIX    <>
  mViewProj       DXMATRIX    <>
  mLightViewProj  DXMATRIX    <>
  vEyePos         DXVECTOR4   <>
  vLightDir       DXVECTOR4   <>                        ;Direction to the light
  vMaterial       DXVECTOR4   <>
  vParams         DXVECTOR4   <>                        ;Filter, 1 / shadow map size
SCENE_CONSTANTS ends

FILTER_HARD     equ   0
FILTER_PCF3     equ   1
FILTER_PCF5     equ   2

SHADOW_SIZE     equ   2048                              ;Shadow map
SHOWMAP_SIZE    equ   200                               ;Shadow map view in the corner
BALLS           equ   5

MESH_SEGMENTS   equ   64                                ;Around the ring
MESH_SIDES      equ   32                                ;Around the tube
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

;Floor: two clockwise triangles seen from above
FloorVertices   VERTEX  {{-10.0, 0.0, -10.0}, {0.0, 1.0, 0.0}}, {{-10.0, 0.0,  10.0}, {0.0, 1.0, 0.0}}, \
                        {{ 10.0, 0.0,  10.0}, {0.0, 1.0, 0.0}}, {{-10.0, 0.0, -10.0}, {0.0, 1.0, 0.0}}, \
                        {{ 10.0, 0.0,  10.0}, {0.0, 1.0, 0.0}}, {{ 10.0, 0.0, -10.0}, {0.0, 1.0, 0.0}}
FLOOR_SIZE      equ   $ - FloorVertices

FloorMaterial   DXVECTOR4   {0.55, 0.55, 0.52, 0.0}
TorusMaterial   DXVECTOR4   {0.85, 0.35, 0.15, 0.0}
BallMaterials   DXVECTOR4   {0.20, 0.45, 0.85, 0.0}, {0.25, 0.70, 0.30, 0.0}, \
                            {0.85, 0.75, 0.20, 0.0}, {0.70, 0.25, 0.60, 0.0}, \
                            {0.80, 0.80, 0.80, 0.0}

vOrigin     DXVECTOR3   {0.0, 0.0, 0.0}
vTorusAt    DXVECTOR3   {0.0, 1.0, 0.0}                 ;Camera target
vUpDir      DXVECTOR3   {0.0, 1.0, 0.0}

r4StepA     REAL4   0.09817477                          ;2 Pi / MESH_SEGMENTS
r4StepB     REAL4   0.19634954                          ;2 Pi / MESH_SIDES
r4BallStep  REAL4   1.2566371                           ;2 Pi / BALLS

.data
Setup       D3D11_SETUP   {}                            ;Current settings

.data?
TorusVertices   VERTEX    MESH_VERTICES dup(<>)
SphereVertices  VERTEX    MESH_VERTICES dup(<>)
MeshIndices     WORD      MESH_INDICES dup(?)


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Shadow mapping demo with a mouse controlled orbit camera.

Object Application,, D3D11App
  RedefineMethod    CreateScene
  RedefineMethod    Move,           REAL4
  RedefineMethod    ReleaseScene
  RedefineMethod    Render
  RedefineMethod    ResizeScene
  VirtualMethod     DrawMesh,       POINTER, PDXMATRIX, POINTER, DWORD
  VirtualMethod     DrawScene
  VirtualMethod     RenderText
  VirtualMethod     SetFilter,      DWORD
  VirtualMethod     Toggle,         DWORD, POINTER

  RedefineMethod    OnCommand,      WPARAM, LPARAM
  RedefineMethod    OnKeyDown,      WPARAM, LPARAM
  VirtualEvent      OnLButtonDown,  WM_LBUTTONDOWN
  RedefineMethod    OnLButtonUp,    WPARAM, LPARAM      ;Window uses them too
  RedefineMethod    OnMouseMove,    WPARAM, LPARAM
  VirtualEvent      OnMouseWheel,   WM_MOUSEWHEEL

  DefineVariable    pFont,          $ObjPtr(D3D11Font),     NULL
  DefineVariable    pCamera,        $ObjPtr(D3D11Camera),   NULL
  DefineVariable    pVS,            POINTER,    NULL    ;ID3D11VertexShader (scene)
  DefineVariable    pPS,            POINTER,    NULL    ;ID3D11PixelShader (scene)
  DefineVariable    pLayout,        POINTER,    NULL    ;ID3D11InputLayout
  DefineVariable    pVSShadow,      POINTER,    NULL    ;Shadow map pass
  DefineVariable    pVSQuad,        POINTER,    NULL    ;Shadow map view
  DefineVariable    pPSShowMap,     POINTER,    NULL
  DefineVariable    pTorusVB,       POINTER,    NULL    ;ID3D11Buffer
  DefineVariable    pSphereVB,      POINTER,    NULL
  DefineVariable    pFloorVB,       POINTER,    NULL
  DefineVariable    pIB,            POINTER,    NULL    ;Torus and sphere share the indices
  DefineVariable    pCB,            POINTER,    NULL    ;SCENE_CONSTANTS
  DefineVariable    pCmpSampler,    POINTER,    NULL    ;ID3D11SamplerState
  DefineVariable    pPointSampler,  POINTER,    NULL
  DefineVariable    pRSBias,        POINTER,    NULL    ;ID3D11RasterizerState (shadow pass)
  DefineVariable    pRSNoBias,      POINTER,    NULL
  DefineVariable    ShadowMap,      RENDER_TARGET, {}   ;D32_FLOAT
  DefineVariable    Scene,          SCENE_CONSTANTS, {}
  DefineVariable    mTorus,         DXMATRIX,   {}      ;World matrices of the moving objects
  DefineVariable    mBalls,         DXMATRIX,   BALLS dup({})
  DefineVariable    dLineHeight,    DWORD,      20
  DefineVariable    dFilter,        DWORD,      FILTER_PCF5
  DefineVariable    bShowMap,       DWORD,      TRUE
  DefineVariable    bBias,          DWORD,      TRUE
  DefineVariable    bDragging,      DWORD,      FALSE
  DefineVariable    sdLastX,        SDWORD,     0
  DefineVariable    sdLastY,        SDWORD,     0
  DefineVariable    r4Yaw,          REAL4,      0.5     ;Orbit angles in radians
  DefineVariable    r4Pitch,        REAL4,      0.55
  DefineVariable    r4Distance,     REAL4,      12.0    ;Orbit radius
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  BuildMesh
; Purpose:    Fill a vertex array with a torus. Angle a goes around the ring (y axis), angle b
;             around the tube:
;               Position = ((R + r cos b) cos a, r sin b, (R + r cos b) sin a)
;               Normal   = (cos b cos a, sin b, cos b sin a)
;             With R = 0 the torus is a sphere of radius r, covered twice: the half with
;             cos b < 0 faces inwards and is culled.
; Arguments:  Arg1: -> Vertex array (MESH_VERTICES elements).
;             Arg2: Ring radius R.
;             Arg3: Tube radius r.
; Return:     Nothing.

BuildMesh proc uses xdi pVertices:POINTER, r4Major:REAL4, r4Minor:REAL4
  local dSeg:DWORD, dSide:DWORD, r4SinA:REAL4, r4CosA:REAL4, r4SinB:REAL4, r4CosB:REAL4

  mov xdi, pVertices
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
; Purpose:    Create the font, the camera, the meshes, the shaders, the shadow map and the states.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xdi xsi
  local pDevice:POINTER, pSource:POINTER, xSize:XWORD, hDC:HDC
  local SD:D3D11_SAMPLER_DESC, RD:D3D11_RASTERIZER_DESC

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  mov eax, 3E4CCCCDh                                    ;Sky: 0.2, 0.25, 0.32
  mov [xsi].r4ClearColor[0], eax
  mov eax, 3E800000h
  mov [xsi].r4ClearColor[4], eax
  mov eax, 3EA3D70Ah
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
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("vs_shadow"), $OfsCStrA("vs_4_0"), \
                          addr [xsi].pVSShadow
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("vs_quad"), $OfsCStrA("vs_4_0"), \
                          addr [xsi].pVSQuad
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_showmap"), $OfsCStrA("ps_4_0"), \
                          addr [xsi].pPSShowMap
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  ;Meshes
  invoke BuildMesh, offset TorusVertices, $CReal4(1.0), $CReal4(0.4)
  invoke BuildMesh, offset SphereVertices, $CReal4(0.0), $CReal4(1.0)
  invoke BuildIndices
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, sizeof TorusVertices, \
                                      offset TorusVertices, D3D11_USAGE_IMMUTABLE, \
                                      addr [xsi].pTorusVB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, sizeof SphereVertices, \
                                      offset SphereVertices, D3D11_USAGE_IMMUTABLE, \
                                      addr [xsi].pSphereVB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, FLOOR_SIZE, \
                                      offset FloorVertices, D3D11_USAGE_IMMUTABLE, \
                                      addr [xsi].pFloorVB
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

  invoke RT_Create, pDevice, addr [xsi].ShadowMap, SHADOW_SIZE, SHADOW_SIZE, DXGI_FORMAT_D32_FLOAT
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  ;Comparison sampler: returns 1 where the stored depth >= the pixel depth, filtered 2 x 2
  invoke MemZero, addr SD, sizeof SD
  mov SD.Filter, D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT
  mov SD.AddressU, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SD.AddressV, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SD.AddressW, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SD.ComparisonFunc, D3D11_COMPARISON_LESS_EQUAL
  m2m SD.MaxLOD, $CReal4(3.402823466e+38), eax
  ICall pDevice::ID3D11Device.CreateSamplerState, addr SD, addr [xsi].pCmpSampler
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  mov SD.Filter, D3D11_FILTER_MIN_MAG_MIP_POINT
  mov SD.ComparisonFunc, D3D11_COMPARISON_NEVER
  ICall pDevice::ID3D11Device.CreateSamplerState, addr SD, addr [xsi].pPointSampler
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  ;Shadow pass rasterizer states. The bias moves the stored depth away from the light.
  invoke MemZero, addr RD, sizeof RD
  mov RD.FillMode, D3D11_FILL_SOLID
  mov RD.CullMode, D3D11_CULL_BACK
  mov RD.DepthClipEnable, TRUE
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRSNoBias
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  mov RD.DepthBias, 1000
  m2m RD.SlopeScaledDepthBias, $CReal4(3.0), eax
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRSBias
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DrawMesh
; Purpose:    Update the constant buffer and draw a mesh.
; Arguments:  Arg1: -> ID3D11Buffer with the vertices.
;             Arg2: -> World matrix.
;             Arg3: -> Material (DXVECTOR4).
;             Arg4: Number of vertices to draw without indices or 0 for the indexed mesh.
; Return:     Nothing.

Method Application.DrawMesh, uses xbx xsi, pVB:POINTER, pWorld:PDXMATRIX, pMaterial:POINTER, \
                                            dVertices:DWORD
  local pContext:POINTER, dStride:DWORD, dOffset:DWORD

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  invoke MemClone, addr [xsi].Scene.mWorld, pWorld, sizeof DXMATRIX
  invoke MemClone, addr [xsi].Scene.vMaterial, pMaterial, sizeof DXVECTOR4
  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCB, 0, NULL, \
                                                         addr [xsi].Scene, 0, 0
  mov dStride, sizeof VERTEX
  mov dOffset, 0
  ICall pContext::ID3D11DeviceContext.IASetVertexBuffers, 0, 1, addr pVB, addr dStride, \
                                                          addr dOffset
  .if dVertices != 0
    ICall pContext::ID3D11DeviceContext.Draw, dVertices, 0
  .else
    ICall pContext::ID3D11DeviceContext.DrawIndexed, MESH_INDICES, 0, 0
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DrawScene
; Purpose:    Draw the floor, the torus and the balls with the shaders that are set.
; Arguments:  None.
; Return:     Nothing.

Method Application.DrawScene, uses xbx xdi xsi
  local mWorld:DXMATRIX, dBall:DWORD

  SetObject xsi
  invoke DXM_MatrixIdentity, addr mWorld
  OCall xsi.DrawMesh, [xsi].pFloorVB, addr mWorld, offset FloorMaterial, 6
  OCall xsi.DrawMesh, [xsi].pTorusVB, addr [xsi].mTorus, offset TorusMaterial, 0
  lea xdi, [xsi].mBalls
  lea xbx, BallMaterials
  mov dBall, 0
  .while dBall < BALLS
    OCall xsi.DrawMesh, [xsi].pSphereVB, xdi, xbx, 0
    add xdi, sizeof DXMATRIX
    add xbx, sizeof DXVECTOR4
    inc dBall
  .endw
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Move
; Purpose:    Move the sun, the torus and the balls and place the orbit camera.
; Arguments:  Arg1: Time since the last frame in seconds.
; Return:     Nothing.

Method Application.Move, uses xbx xdi xsi, r4Delta:REAL4
  local vEye:DXVECTOR3, vLightEye:DXVECTOR3, mView:DXMATRIX, mProj:DXMATRIX, mPart:DXMATRIX
  local r4SinY:REAL4, r4CosY:REAL4, r4SinP:REAL4, r4CosP:REAL4, r4Angle:REAL4, r4Y:REAL4
  local dBall:DWORD, r4X:REAL4, r4Z:REAL4

  SetObject xsi
  ;Sun: 0.9 rad above the horizon, turning 0.2 rad/s around the y axis
  ;Direction to the sun = (cos e cos t, sin e, cos e sin t)
  fld [xsi].r4Time
  fmul $CReal4(0.2)
  fsincos
  fmul $CReal4(0.62160997)                              ;cos(0.9)
  fstp [xsi].Scene.vLightDir.x
  fmul $CReal4(0.62160997)
  fstp [xsi].Scene.vLightDir.z
  m2m [xsi].Scene.vLightDir.y, $CReal4(0.78332691), eax ;sin(0.9)

  ;Light view: from 20 units towards the sun, looking at the origin. The orthographic box
  ;holds the scene in every direction of the sun.
  invoke DXM_Vec3Scale, addr vLightEye, addr [xsi].Scene.vLightDir, $CReal4(20.0)
  invoke DXM_MatrixLookAtLH, addr mView, addr vLightEye, offset vOrigin, offset vUpDir
  invoke DXM_MatrixOrthoOffCenterLH, addr mProj, $CReal4(-9.0), $CReal4(9.0), $CReal4(-9.0), \
                                     $CReal4(9.0), $CReal4(5.0), $CReal4(35.0)
  invoke DXM_MatrixMultiply, addr [xsi].Scene.mLightViewProj, addr mView, addr mProj

  ;Torus: standing at y = 1.5, tumbling
  fld [xsi].r4Time
  fmul $CReal4(0.7)
  fstp r4Angle
  invoke DXM_MatrixRotationX, addr [xsi].mTorus, r4Angle
  fld [xsi].r4Time
  fmul $CReal4(0.45)
  fstp r4Angle
  invoke DXM_MatrixRotationY, addr mPart, r4Angle
  invoke DXM_MatrixMultiply, addr [xsi].mTorus, addr [xsi].mTorus, addr mPart
  invoke DXM_MatrixTranslation, addr mPart, $CReal4(0.0), $CReal4(1.5), $CReal4(0.0)
  invoke DXM_MatrixMultiply, addr [xsi].mTorus, addr [xsi].mTorus, addr mPart

  ;Balls (radius 0.5) on a circle of radius 3.5, bouncing:
  ;angle = i 2 Pi / BALLS, y = 0.5 + 1.8 |sin(2.5 t + i)|
  lea xdi, [xsi].mBalls
  mov dBall, 0
  .while dBall < BALLS
    fild dBall
    fmul r4BallStep
    fsincos
    fmul $CReal4(3.5)
    fstp r4X
    fmul $CReal4(3.5)
    fstp r4Z
    fld [xsi].r4Time
    fmul $CReal4(2.5)
    fiadd dBall
    fsin
    fabs
    fmul $CReal4(1.8)
    fadd $CReal4(0.5)
    fstp r4Y
    invoke DXM_MatrixScaling, xdi, $CReal4(0.5), $CReal4(0.5), $CReal4(0.5)
    invoke DXM_MatrixTranslation, addr mPart, r4X, r4Y, r4Z
    invoke DXM_MatrixMultiply, xdi, xdi, addr mPart
    add xdi, sizeof DXMATRIX
    inc dBall
  .endw

  ;Eye = Distance * (sin(yaw) cos(pitch), sin(pitch), -cos(yaw) cos(pitch)) + target
  invoke DXM_SinCos, [xsi].r4Yaw, addr r4SinY, addr r4CosY
  invoke DXM_SinCos, [xsi].r4Pitch, addr r4SinP, addr r4CosP
  movss xmm0, r4SinY
  mulss xmm0, r4CosP
  mulss xmm0, [xsi].r4Distance
  movss vEye.x, xmm0
  movss xmm0, r4SinP
  mulss xmm0, [xsi].r4Distance
  addss xmm0, vTorusAt.y
  movss vEye.y, xmm0
  movss xmm0, r4CosY
  mulss xmm0, r4CosP
  mulss xmm0, [xsi].r4Distance
  xorps xmm1, xmm1
  subss xmm1, xmm0
  movss vEye.z, xmm1
  mov xbx, [xsi].pCamera
  OCall xbx::D3D11Camera.LookAtPoint, addr vEye, offset vTorusAt, offset vUpDir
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
  .elseif ax >= IDM_VIEW_HARD && ax <= IDM_VIEW_PCF5
    movzx eax, ax
    sub eax, IDM_VIEW_HARD
    OCall xsi.SetFilter, eax
  .elseif ax == IDM_VIEW_SHOWMAP
    OCall xsi.Toggle, IDM_VIEW_SHOWMAP, addr [xsi].bShowMap
  .elseif ax == IDM_VIEW_BIAS
    OCall xsi.Toggle, IDM_VIEW_BIAS, addr [xsi].bBias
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
    mov eax, [xsi].dFilter                              ;Next filter
    inc eax
    .if eax > FILTER_PCF5
      xor eax, eax
    .endif
    add eax, IDM_VIEW_HARD
  .elseif eax == VK_F3
    mov eax, IDM_VIEW_SHOWMAP
  .elseif eax == VK_F4
    mov eax, IDM_VIEW_BIAS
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
    maxss xmm1, $CReal4(0.05)                           ;Stay above the floor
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
  minss xmm0, $CReal4(30.0)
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
  invoke RT_Release, addr [xsi].ShadowMap
  SAFE_RELEASE_AND_NULLIFY [xsi].pRSNoBias
  SAFE_RELEASE_AND_NULLIFY [xsi].pRSBias
  SAFE_RELEASE_AND_NULLIFY [xsi].pPointSampler
  SAFE_RELEASE_AND_NULLIFY [xsi].pCmpSampler
  SAFE_RELEASE_AND_NULLIFY [xsi].pCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pIB
  SAFE_RELEASE_AND_NULLIFY [xsi].pFloorVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pSphereVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pTorusVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pPSShowMap
  SAFE_RELEASE_AND_NULLIFY [xsi].pVSQuad
  SAFE_RELEASE_AND_NULLIFY [xsi].pVSShadow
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
; Purpose:    Shadow map pass, scene pass, shadow map view and text.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xdi xsi
  local pContext:POINTER, pNull:POINTER, VP:D3D11_VIEWPORT, Samplers[2]:POINTER

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  mov xdi, [xsi].pCamera
  mov pNull, NULL

  ;Constants of both passes
  invoke MemClone, addr [xsi].Scene.mViewProj, addr [xdi].$Obj(D3D11Camera).mViewProj, \
                   sizeof DXMATRIX
  m2m [xsi].Scene.vEyePos.x, [xdi].$Obj(D3D11Camera).vPosition.x, eax
  m2m [xsi].Scene.vEyePos.y, [xdi].$Obj(D3D11Camera).vPosition.y, eax
  m2m [xsi].Scene.vEyePos.z, [xdi].$Obj(D3D11Camera).vPosition.z, eax
  cvtsi2ss xmm0, [xsi].dFilter
  movss [xsi].Scene.vParams.x, xmm0
  m2m [xsi].Scene.vParams.y, $CReal4(0.00048828125), eax  ;1 / SHADOW_SIZE

  ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLayout
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
  ICall pContext::ID3D11DeviceContext.IASetIndexBuffer, [xsi].pIB, DXGI_FORMAT_R16_UINT, 0
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.PSSetConstantBuffers, 0, 1, addr [xsi].pCB

  ;Pass 1: depth from the sun ----------------------------------------------------------------------
  ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 1, addr pNull
  ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 0, NULL, [xsi].ShadowMap.pDSV
  ICall pContext::ID3D11DeviceContext.RSSetViewports, 1, addr [xsi].ShadowMap.Viewport
  ICall pContext::ID3D11DeviceContext.ClearDepthStencilView, [xsi].ShadowMap.pDSV, \
                                                             D3D11_CLEAR_DEPTH, $CReal4(1.0), 0
  .if [xsi].bBias != FALSE
    ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRSBias
  .else
    ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRSNoBias
  .endif
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVSShadow, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShader, NULL, NULL, 0
  OCall xsi.DrawScene

  ;Pass 2: scene from the camera -------------------------------------------------------------------
  ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 1, addr [xbx].$Obj(Direct3D11).pRTV, \
                                                          [xbx].$Obj(Direct3D11).pDSV
  ICall pContext::ID3D11DeviceContext.RSSetViewports, 1, addr [xbx].$Obj(Direct3D11).Viewport
  ICall pContext::ID3D11DeviceContext.RSSetState, NULL
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 1, addr [xsi].ShadowMap.pSRV
  m2m Samplers[0], [xsi].pCmpSampler, xax
  m2m Samplers[sizeof POINTER], [xsi].pPointSampler, xax
  ICall pContext::ID3D11DeviceContext.PSSetSamplers, 0, 2, addr Samplers
  OCall xsi.DrawScene

  ;Shadow map view: the full screen triangle in a small viewport in the top right corner
  .if [xsi].bShowMap != FALSE
    mov eax, [xsi].dWidth
    sub eax, SHOWMAP_SIZE + 8
    cvtsi2ss xmm0, eax
    movss VP.TopLeftX, xmm0
    m2m VP.TopLeftY, $CReal4(8.0), eax
    m2m VP.Width_, $CReal4(200.0), eax
    m2m VP.Height, $CReal4(200.0), eax
    mov VP.MinDepth, 0
    m2m VP.MaxDepth, $CReal4(1.0), eax
    ICall pContext::ID3D11DeviceContext.RSSetViewports, 1, addr VP
    ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 1, \
                                        addr [xbx].$Obj(Direct3D11).pRTV, NULL
    ICall pContext::ID3D11DeviceContext.IASetInputLayout, NULL
    ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVSQuad, NULL, 0
    ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPSShowMap, NULL, 0
    ICall pContext::ID3D11DeviceContext.Draw, 3, 0
    ICall pContext::ID3D11DeviceContext.RSSetViewports, 1, addr [xbx].$Obj(Direct3D11).Viewport
  .endif

  ;The shadow map is a depth target again in the next frame
  ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 1, addr pNull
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
  .if [xsi].dFilter == FILTER_HARD
    mov xdi, $OfsCStr("F2: Hard shadows (1 sample)")
  .elseif [xsi].dFilter == FILTER_PCF3
    mov xdi, $OfsCStr("F2: PCF 3 x 3")
  .else
    mov xdi, $OfsCStr("F2: PCF 5 x 5")
  .endif
  OCall xbx::D3D11Font.DrawAt, 4, sdY, xdi, TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  .if [xsi].bBias != FALSE
    mov xdi, $OfsCStr("F4: Depth bias ON")
  .else
    mov xdi, $OfsCStr("F4: Depth bias OFF")
  .endif
  OCall xbx::D3D11Font.DrawAt, 4, sdY, xdi, TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("F3: Shadow map   F5: Pause"), TEXT_COLOR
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
; Method:     Application.SetFilter
; Purpose:    Select the shadow filter and set the radio mark in the View menu.
; Arguments:  Arg1: FILTER_HARD, FILTER_PCF3 or FILTER_PCF5.
; Return:     eax = Zero.

Method Application.SetFilter, uses xbx xsi, dFilter:DWORD
  SetObject xsi
  m2m [xsi].dFilter, dFilter, eax
  mov ebx, dFilter
  add ebx, IDM_VIEW_HARD
  invoke GetMenu, [xsi].hWnd
  invoke CheckMenuRadioItem, xax, IDM_VIEW_HARD, IDM_VIEW_PCF5, ebx, MF_BYCOMMAND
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

