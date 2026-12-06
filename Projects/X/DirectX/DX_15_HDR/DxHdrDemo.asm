; ==================================================================================================
; Title:      DxHdrDemo.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 15: HDR rendering, bloom and tone mapping.
; Notes:      Version 2.0.0, December 2026
;               - New demo, not part of the ObjAsm32 DirectX samples.
;               - Render to texture: the scene is drawn into a 16-bit float target (and its own
;                 depth buffer), where colors may be far above 1.0. Four colored point lights
;                 circle a shiny torus over a floor; their bulbs are 10 to 20 times brighter
;                 than white.
;               - Post effects, each a full screen triangle drawn into a texture:
;                   bright pass   the light above luminance 1.0, at half size
;                   blur          separable Gaussian filter, horizontal and vertical, twice
;                                 (the second time with double distance between the taps)
;                   tone mapping  scene + bloom, times the exposure, mapped to 0..1 (clamp,
;                                 Reinhard or the ACES filmic curve), gamma 2.2, into the
;                                 back buffer
;               - The targets are created again when the window size changes (ResizeScene).
;               - F2 bloom on/off, F3 next tone mapping, F4 shows the bloom buffer, F5 pause,
;                 + and - change the exposure. Mouse drag orbits the camera, the wheel zooms.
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

include DxHdrDemo_Shared.inc                            ;Application information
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

LIGHTS          equ   4                                 ;Must match DxHdrDemo.hlsl

VERTEX struct
  Pos       DXVECTOR3   <>
  Nrm       DXVECTOR3   <>
VERTEX ends

;Constant buffers, see DxHdrDemo.hlsl
SCENE_CONSTANTS struct
  mWorld      DXMATRIX    <>
  mViewProj   DXMATRIX    <>
  vEyePos     DXVECTOR4   <>
  vMaterial   DXVECTOR4   <>                            ;Albedo, emissive factor
  vLightPos   DXVECTOR4   LIGHTS dup(<>)
  vLightColor DXVECTOR4   LIGHTS dup(<>)
SCENE_CONSTANTS ends

POST_CONSTANTS struct
  vTexel      DXVECTOR4   <>                            ;Step between the blur taps
  vParams     DXVECTOR4   <>                            ;Exposure, bloom, tone mapping, threshold
POST_CONSTANTS ends

LIGHT_ORBIT struct
  r4Radius    REAL4   ?
  r4Speed     REAL4   ?                                 ;rad/s
  r4Phase     REAL4   ?
  r4Height    REAL4   ?
LIGHT_ORBIT ends

TONE_CLAMP      equ   0
TONE_REINHARD   equ   1
TONE_ACES       equ   2
TONE_BLOOM_ONLY equ   3                                 ;Shader value for "bloom buffer only"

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
FloorVertices   VERTEX  {{-8.0, -1.6, -8.0}, {0.0, 1.0, 0.0}}, {{-8.0, -1.6,  8.0}, {0.0, 1.0, 0.0}}, \
                        {{ 8.0, -1.6,  8.0}, {0.0, 1.0, 0.0}}, {{-8.0, -1.6, -8.0}, {0.0, 1.0, 0.0}}, \
                        {{ 8.0, -1.6,  8.0}, {0.0, 1.0, 0.0}}, {{ 8.0, -1.6, -8.0}, {0.0, 1.0, 0.0}}
FLOOR_SIZE      equ   $ - FloorVertices

;Lights: color times intensity, orbit radius, angular speed (rad/s), phase, height
LightColors     DXVECTOR4   {6.0, 1.2, 0.6, 0.0}, {1.2, 5.0, 1.5, 0.0}, \
                            {1.0, 2.0, 7.0, 0.0}, {5.0, 4.0, 1.2, 0.0}
LightOrbits     LIGHT_ORBIT {2.3,  0.7, 0.0, 0.6}, {2.0, -0.9, 1.6, 1.0}, \
                            {2.6,  0.5, 3.1, 0.3}, {1.7, -0.6, 4.7, 1.3}

TorusMaterial   DXVECTOR4   {0.90, 0.88, 0.85, 0.0}
FloorMaterial   DXVECTOR4   {0.20, 0.20, 0.22, 0.0}

vOrigin     DXVECTOR3   {0.0, 0.0, 0.0}
vUpDir      DXVECTOR3   {0.0, 1.0, 0.0}

r4StepA     REAL4   0.09817477                          ;2 Pi / MESH_SEGMENTS
r4StepB     REAL4   0.19634954                          ;2 Pi / MESH_SIDES

.data
Setup       D3D11_SETUP   {}                            ;Current settings

.data?
TorusVertices   VERTEX    MESH_VERTICES dup(<>)
SphereVertices  VERTEX    MESH_VERTICES dup(<>)
MeshIndices     WORD      MESH_INDICES dup(?)


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    HDR scene with bloom and tone mapping, mouse controlled orbit camera.

Object Application,, D3D11App
  RedefineMethod    CreateScene
  RedefineMethod    Move,           REAL4
  RedefineMethod    ReleaseScene
  RedefineMethod    Render
  RedefineMethod    ResizeScene
  VirtualMethod     DrawMesh,       POINTER, PDXMATRIX, POINTER, DWORD
  VirtualMethod     PostPass,       POINTER, PRENDER_TARGET, POINTER, POINTER, REAL4, REAL4
  VirtualMethod     RenderText
  VirtualMethod     SetToneMapping, DWORD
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
  DefineVariable    pVSQuad,        POINTER,    NULL    ;Full screen triangle
  DefineVariable    pPSBright,      POINTER,    NULL    ;Post effect pixel shaders
  DefineVariable    pPSBlurH,       POINTER,    NULL
  DefineVariable    pPSBlurV,       POINTER,    NULL
  DefineVariable    pPSToneMap,     POINTER,    NULL
  DefineVariable    pTorusVB,       POINTER,    NULL    ;ID3D11Buffer
  DefineVariable    pSphereVB,      POINTER,    NULL
  DefineVariable    pFloorVB,       POINTER,    NULL
  DefineVariable    pIB,            POINTER,    NULL    ;Torus and sphere share the indices
  DefineVariable    pSceneCB,       POINTER,    NULL
  DefineVariable    pPostCB,        POINTER,    NULL
  DefineVariable    pSampler,       POINTER,    NULL    ;Linear, clamp
  DefineVariable    HdrTarget,      RENDER_TARGET, {}   ;R16G16B16A16_FLOAT, window size
  DefineVariable    DepthTarget,    RENDER_TARGET, {}   ;D32_FLOAT, window size
  DefineVariable    BloomA,         RENDER_TARGET, {}   ;R16G16B16A16_FLOAT, half size
  DefineVariable    BloomB,         RENDER_TARGET, {}
  DefineVariable    Scene,          SCENE_CONSTANTS, {}
  DefineVariable    Post,           POST_CONSTANTS, {}
  DefineVariable    dLineHeight,    DWORD,      20
  DefineVariable    bBloom,         DWORD,      TRUE
  DefineVariable    bBloomOnly,     DWORD,      FALSE
  DefineVariable    dToneMapping,   DWORD,      TONE_ACES
  DefineVariable    r4Exposure,     REAL4,      1.0
  DefineVariable    bDragging,      DWORD,      FALSE
  DefineVariable    sdLastX,        SDWORD,     0
  DefineVariable    sdLastY,        SDWORD,     0
  DefineVariable    r4Yaw,          REAL4,      0.0     ;Orbit angles in radians
  DefineVariable    r4Pitch,        REAL4,      0.35
  DefineVariable    r4Distance,     REAL4,      6.5     ;Orbit radius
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
; Purpose:    Create the font, the camera, the meshes, the shaders and the states. The render
;             targets depend on the window size and are made in ResizeScene.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xdi xsi
  local pDevice:POINTER, pSource:POINTER, xSize:XWORD, hDC:HDC, SD:D3D11_SAMPLER_DESC

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax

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
  m2m [xdi].$Obj(D3D11Camera).r4ZNear, $CReal4(0.05), eax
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
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("vs_quad"), $OfsCStrA("vs_4_0"), \
                          addr [xsi].pVSQuad
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_bright"), $OfsCStrA("ps_4_0"), \
                          addr [xsi].pPSBright
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_blurh"), $OfsCStrA("ps_4_0"), \
                          addr [xsi].pPSBlurH
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_blurv"), $OfsCStrA("ps_4_0"), \
                          addr [xsi].pPSBlurV
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_tonemap"), $OfsCStrA("ps_4_0"), \
                          addr [xsi].pPSToneMap
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  ;Meshes
  invoke BuildMesh, offset TorusVertices, $CReal4(1.0), $CReal4(0.45)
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
                                      NULL, D3D11_USAGE_DEFAULT, addr [xsi].pSceneCB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_CONSTANT_BUFFER, sizeof POST_CONSTANTS, \
                                      NULL, D3D11_USAGE_DEFAULT, addr [xsi].pPostCB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  invoke MemZero, addr SD, sizeof SD
  mov SD.Filter, D3D11_FILTER_MIN_MAG_MIP_LINEAR
  mov SD.AddressU, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SD.AddressV, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SD.AddressW, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SD.ComparisonFunc, D3D11_COMPARISON_NEVER
  m2m SD.MaxLOD, $CReal4(3.402823466e+38), eax
  ICall pDevice::ID3D11Device.CreateSamplerState, addr SD, addr [xsi].pSampler
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  invoke MemClone, addr [xsi].Scene.vLightColor, offset LightColors, sizeof LightColors
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DrawMesh
; Purpose:    Update the scene constant buffer and draw a mesh.
; Arguments:  Arg1: -> ID3D11Buffer with the vertices.
;             Arg2: -> World matrix.
;             Arg3: -> Material (DXVECTOR4: albedo, emissive factor).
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
  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pSceneCB, 0, NULL, \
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
; Method:     Application.Move
; Purpose:    Move the lights and place the orbit camera.
; Arguments:  Arg1: Time since the last frame in seconds.
; Return:     Nothing.

Method Application.Move, uses xbx xdi xsi, r4Delta:REAL4
  local vEye:DXVECTOR3, r4SinY:REAL4, r4CosY:REAL4, r4SinP:REAL4, r4CosP:REAL4

  SetObject xsi
  ;Light i: angle = speed * t + phase; x = radius cos(angle), z = radius sin(angle),
  ;         y = height * sin(1.7 angle) + 0.2
  lea xbx, LightOrbits
  lea xdi, [xsi].Scene.vLightPos
  xor ecx, ecx
  .while ecx < LIGHTS
    fld [xsi].r4Time
    fmul [xbx].LIGHT_ORBIT.r4Speed
    fadd [xbx].LIGHT_ORBIT.r4Phase
    fld st(0)
    fsincos
    fmul [xbx].LIGHT_ORBIT.r4Radius
    fstp [xdi].DXVECTOR4.x
    fmul [xbx].LIGHT_ORBIT.r4Radius
    fstp [xdi].DXVECTOR4.z
    fmul $CReal4(1.7)
    fsin
    fmul [xbx].LIGHT_ORBIT.r4Height
    fadd $CReal4(0.2)
    fstp [xdi].DXVECTOR4.y
    mov [xdi].DXVECTOR4.w, 3F800000h
    add xdi, sizeof DXVECTOR4
    add xbx, sizeof LIGHT_ORBIT
    inc ecx
  .endw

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
  .elseif ax == IDM_VIEW_BLOOM
    OCall xsi.Toggle, IDM_VIEW_BLOOM, addr [xsi].bBloom
  .elseif ax >= IDM_VIEW_CLAMP && ax <= IDM_VIEW_ACES
    movzx eax, ax
    sub eax, IDM_VIEW_CLAMP
    OCall xsi.SetToneMapping, eax
  .elseif ax == IDM_VIEW_BLOOMONLY
    OCall xsi.Toggle, IDM_VIEW_BLOOMONLY, addr [xsi].bBloomOnly
  .elseif ax == IDM_VIEW_PAUSE
    OCall xsi.Toggle, IDM_VIEW_PAUSE, addr [xsi].bPaused
  .elseif ax == IDM_VIEW_BRIGHTER
    movss xmm0, [xsi].r4Exposure
    mulss xmm0, $CReal4(1.25)
    minss xmm0, $CReal4(20.0)
    movss [xsi].r4Exposure, xmm0
    xor eax, eax
  .elseif ax == IDM_VIEW_DARKER
    movss xmm0, [xsi].r4Exposure
    mulss xmm0, $CReal4(0.8)
    maxss xmm0, $CReal4(0.05)
    movss [xsi].r4Exposure, xmm0
    xor eax, eax
  .else
    ACall xsi.OnCommand, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnKeyDown
; Purpose:    Event procedure for WM_KEYDOWN: F2 to F5, + and - are View menu items.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method Application.OnKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  .if eax == VK_F2
    mov eax, IDM_VIEW_BLOOM
  .elseif eax == VK_F3
    mov eax, [xsi].dToneMapping                         ;Next tone mapping
    inc eax
    .if eax > TONE_ACES
      xor eax, eax
    .endif
    add eax, IDM_VIEW_CLAMP
  .elseif eax == VK_F4
    mov eax, IDM_VIEW_BLOOMONLY
  .elseif eax == VK_F5
    mov eax, IDM_VIEW_PAUSE
  .elseif eax == VK_ADD || eax == VK_OEM_PLUS
    mov eax, IDM_VIEW_BRIGHTER
  .elseif eax == VK_SUBTRACT || eax == VK_OEM_MINUS
    mov eax, IDM_VIEW_DARKER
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
    maxss xmm1, $CReal4(-0.2)                           ;Stay above the floor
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
; Method:     Application.PostPass
; Purpose:    Draw a full screen triangle with a post effect pixel shader.
; Arguments:  Arg1: -> ID3D11PixelShader.
;             Arg2: -> RENDER_TARGET or NULL for the back buffer.
;             Arg3: -> ID3D11ShaderResourceView for t0.
;             Arg4: -> ID3D11ShaderResourceView for t1 or NULL.
;             Arg5: Horizontal step between the blur taps in uv units.
;             Arg6: Vertical step between the blur taps in uv units.
; Return:     Nothing.

Method Application.PostPass, uses xbx xdi xsi, pPS:POINTER, pTarget:PRENDER_TARGET, \
                             pSRV0:POINTER, pSRV1:POINTER, r4StepX:REAL4, r4StepY:REAL4
  local pContext:POINTER, SRVs[2]:POINTER

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax

  ;A texture can't be input and target at once: unbind the inputs first
  mov SRVs[0], NULL
  mov SRVs[sizeof POINTER], NULL
  ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 2, addr SRVs
  mov xdi, pTarget
  .if xdi != NULL
    ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 1, \
                                        addr [xdi].RENDER_TARGET.pRTV, NULL
    ICall pContext::ID3D11DeviceContext.RSSetViewports, 1, addr [xdi].RENDER_TARGET.Viewport
  .else
    ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 1, \
                                        addr [xbx].$Obj(Direct3D11).pRTV, NULL
    ICall pContext::ID3D11DeviceContext.RSSetViewports, 1, addr [xbx].$Obj(Direct3D11).Viewport
  .endif

  m2m [xsi].Post.vTexel.x, r4StepX, eax
  m2m [xsi].Post.vTexel.y, r4StepY, eax
  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pPostCB, 0, NULL, \
                                                         addr [xsi].Post, 0, 0
  m2m SRVs[0], pSRV0, xax
  m2m SRVs[sizeof POINTER], pSRV1, xax
  ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 2, addr SRVs
  ICall pContext::ID3D11DeviceContext.PSSetShader, pPS, NULL, 0
  ICall pContext::ID3D11DeviceContext.Draw, 3, 0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ReleaseScene
; Purpose:    Release the scene resources.
; Arguments:  None.
; Return:     Nothing.

Method Application.ReleaseScene, uses xsi
  SetObject xsi
  invoke RT_Release, addr [xsi].BloomB
  invoke RT_Release, addr [xsi].BloomA
  invoke RT_Release, addr [xsi].DepthTarget
  invoke RT_Release, addr [xsi].HdrTarget
  SAFE_RELEASE_AND_NULLIFY [xsi].pSampler
  SAFE_RELEASE_AND_NULLIFY [xsi].pPostCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pSceneCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pIB
  SAFE_RELEASE_AND_NULLIFY [xsi].pFloorVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pSphereVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pTorusVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pPSToneMap
  SAFE_RELEASE_AND_NULLIFY [xsi].pPSBlurV
  SAFE_RELEASE_AND_NULLIFY [xsi].pPSBlurH
  SAFE_RELEASE_AND_NULLIFY [xsi].pPSBright
  SAFE_RELEASE_AND_NULLIFY [xsi].pVSQuad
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
; Purpose:    Draw the scene into the HDR target, make the bloom and tone map both into the back
;             buffer. Then the text.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xdi xsi
  local pContext:POINTER, mWorld:DXMATRIX, mPart:DXMATRIX, r4Angle:REAL4, vMaterial:DXVECTOR4
  local r4StepX:REAL4, r4StepY:REAL4, SRVs[2]:POINTER, r4Clear[4]:REAL4

  SetObject xsi
  ;No targets, e.g. if they could not be created
  .if [xsi].HdrTarget.pRTV == NULL || [xsi].DepthTarget.pDSV == NULL
    ExitMethod
  .endif
  .if [xsi].BloomA.pRTV == NULL || [xsi].BloomB.pRTV == NULL
    ExitMethod
  .endif
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  mov xdi, [xsi].pCamera

  ;Scene into the HDR target -----------------------------------------------------------------------
  ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 1, addr [xsi].HdrTarget.pRTV, \
                                                          [xsi].DepthTarget.pDSV
  ICall pContext::ID3D11DeviceContext.RSSetViewports, 1, addr [xsi].HdrTarget.Viewport
  mov eax, 3C23D70Ah                                    ;0.01
  mov r4Clear[0], eax
  mov r4Clear[4], eax
  mov eax, 3C75C28Fh                                    ;0.015
  mov r4Clear[8], eax
  mov eax, 3F800000h
  mov r4Clear[12], eax
  ICall pContext::ID3D11DeviceContext.ClearRenderTargetView, [xsi].HdrTarget.pRTV, addr r4Clear
  ICall pContext::ID3D11DeviceContext.ClearDepthStencilView, [xsi].DepthTarget.pDSV, \
                                                             D3D11_CLEAR_DEPTH, $CReal4(1.0), 0

  invoke MemClone, addr [xsi].Scene.mViewProj, addr [xdi].$Obj(D3D11Camera).mViewProj, \
                   sizeof DXMATRIX
  m2m [xsi].Scene.vEyePos.x, [xdi].$Obj(D3D11Camera).vPosition.x, eax
  m2m [xsi].Scene.vEyePos.y, [xdi].$Obj(D3D11Camera).vPosition.y, eax
  m2m [xsi].Scene.vEyePos.z, [xdi].$Obj(D3D11Camera).vPosition.z, eax

  ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLayout
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
  ICall pContext::ID3D11DeviceContext.IASetIndexBuffer, [xsi].pIB, DXGI_FORMAT_R16_UINT, 0
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pSceneCB
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetConstantBuffers, 0, 1, addr [xsi].pSceneCB
  ICall pContext::ID3D11DeviceContext.RSSetState, NULL

  ;Floor
  invoke DXM_MatrixIdentity, addr mWorld
  OCall xsi.DrawMesh, [xsi].pFloorVB, addr mWorld, offset FloorMaterial, 6

  ;Torus, tumbling slowly
  fld [xsi].r4Time
  fmul $CReal4(0.4)
  fstp r4Angle
  invoke DXM_MatrixRotationX, addr mWorld, r4Angle
  fld [xsi].r4Time
  fmul $CReal4(0.25)
  fstp r4Angle
  invoke DXM_MatrixRotationY, addr mPart, r4Angle
  invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr mPart
  OCall xsi.DrawMesh, [xsi].pTorusVB, addr mWorld, offset TorusMaterial, 0

  ;Light bulbs: emissive spheres in the light color
  xor ebx, ebx
  .while ebx < LIGHTS
    mov eax, ebx
    shl eax, 4                                          ;* sizeof DXVECTOR4
    lea xdi, [xsi].Scene.vLightPos
    add xdi, xax
    invoke DXM_MatrixScaling, addr mWorld, $CReal4(0.1), $CReal4(0.1), $CReal4(0.1)
    invoke DXM_MatrixTranslation, addr mPart, [xdi].DXVECTOR4.x, [xdi].DXVECTOR4.y, \
                                  [xdi].DXVECTOR4.z
    invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr mPart
    lea xdi, [xsi].Scene.vLightColor
    mov eax, ebx
    shl eax, 4
    add xdi, xax
    invoke MemClone, addr vMaterial, xdi, sizeof DXVECTOR4
    m2m vMaterial.w, $CReal4(2.0), eax
    OCall xsi.DrawMesh, [xsi].pSphereVB, addr mWorld, addr vMaterial, 0
    inc ebx
  .endw

  ;Post effects ------------------------------------------------------------------------------------
  mov xbx, [xsi].pD3D
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, NULL
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVSQuad, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetConstantBuffers, 1, 1, addr [xsi].pPostCB
  ICall pContext::ID3D11DeviceContext.PSSetSamplers, 0, 1, addr [xsi].pSampler

  m2m [xsi].Post.vParams.x, [xsi].r4Exposure, eax
  xor eax, eax
  .if [xsi].bBloom != FALSE
    mov eax, 3F4CCCCDh                                  ;0.8
  .endif
  mov [xsi].Post.vParams.y, eax
  .if [xsi].bBloomOnly != FALSE
    mov eax, TONE_BLOOM_ONLY
  .else
    mov eax, [xsi].dToneMapping
  .endif
  cvtsi2ss xmm0, eax
  movss [xsi].Post.vParams.z, xmm0
  m2m [xsi].Post.vParams.w, $CReal4(1.0), eax           ;Threshold

  .if [xsi].bBloom != FALSE || [xsi].bBloomOnly != FALSE
    OCall xsi.PostPass, [xsi].pPSBright, addr [xsi].BloomA, [xsi].HdrTarget.pSRV, NULL, \
                        $CReal4(0.0), $CReal4(0.0)
    ;Step = 1 / size, the second time 2 / size
    fld1
    fidiv [xsi].BloomA.dWidth
    fstp r4StepX
    fld1
    fidiv [xsi].BloomA.dHeight
    fstp r4StepY
    xor edi, edi
    .while edi < 2
      OCall xsi.PostPass, [xsi].pPSBlurH, addr [xsi].BloomB, [xsi].BloomA.pSRV, NULL, \
                          r4StepX, $CReal4(0.0)
      OCall xsi.PostPass, [xsi].pPSBlurV, addr [xsi].BloomA, [xsi].BloomB.pSRV, NULL, \
                          $CReal4(0.0), r4StepY
      movss xmm0, r4StepX
      addss xmm0, xmm0
      movss r4StepX, xmm0
      movss xmm0, r4StepY
      addss xmm0, xmm0
      movss r4StepY, xmm0
      inc edi
    .endw
  .endif
  OCall xsi.PostPass, [xsi].pPSToneMap, NULL, [xsi].HdrTarget.pSRV, [xsi].BloomA.pSRV, \
                      $CReal4(0.0), $CReal4(0.0)

  ;Unbind the targets as inputs for the next frame
  mov SRVs[0], NULL
  mov SRVs[sizeof POINTER], NULL
  ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 2, addr SRVs

  OCall xsi.RenderText
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.RenderText
; Purpose:    Draw the frame rate, the settings and the help.
; Arguments:  None.
; Return:     Nothing.

Method Application.RenderText, uses xbx xdi xsi
  local cBuffer[128]:CHR, sdY:SDWORD, dHundredths:DWORD, dUnits:DWORD

  SetObject xsi
  mov xbx, [xsi].pFont
  OCall xbx::D3D11Font.BeginText
  mov sdY, 4
  fld [xsi].r4Exposure
  fmul $CReal4(100.0)
  fistp dHundredths
  mov eax, dHundredths
  xor edx, edx
  mov ecx, 100
  div ecx
  mov dUnits, eax
  mov dHundredths, edx
  invoke wsprintf, addr cBuffer, $OfsCStr("FPS: %u   Exposure: %u.%02u"), [xsi].dFps, dUnits, \
                   dHundredths
  OCall xbx::D3D11Font.DrawAt, 4, sdY, addr cBuffer, TEXT_COLOR

  mov eax, [xsi].dLineHeight
  add sdY, eax
  .if [xsi].bBloom != FALSE
    mov xdi, $OfsCStr("F2: Bloom ON")
  .else
    mov xdi, $OfsCStr("F2: Bloom OFF")
  .endif
  OCall xbx::D3D11Font.DrawAt, 4, sdY, xdi, TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  .if [xsi].dToneMapping == TONE_CLAMP
    mov xdi, $OfsCStr("F3: No tone mapping (clamp)")
  .elseif [xsi].dToneMapping == TONE_REINHARD
    mov xdi, $OfsCStr("F3: Tone mapping Reinhard")
  .else
    mov xdi, $OfsCStr("F3: Tone mapping ACES filmic")
  .endif
  OCall xbx::D3D11Font.DrawAt, 4, sdY, xdi, TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("F4: Bloom buffer   F5: Pause   +/-: Exposure"), \
                              TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("Drag: Orbit   Wheel: Zoom   Esc: Quit"), \
                              TEXT_COLOR
  OCall xbx::D3D11Font.EndText
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ResizeScene
; Purpose:    Adapt the camera projection and make the render targets for the new back buffer
;             size.
; Arguments:  None.
; Return:     Nothing.

Method Application.ResizeScene, uses xbx xdi xsi
  local pDevice:POINTER, dHalfWidth:DWORD, dHalfHeight:DWORD

  SetObject xsi
  OCall [xsi].pCamera::D3D11Camera.SetProjection, [xsi].dWidth, [xsi].dHeight
  OCall [xsi].pCamera::D3D11Camera.Update, $CReal4(0.0)

  mov xbx, [xsi].pD3D
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  invoke RT_Create, pDevice, addr [xsi].HdrTarget, [xsi].dWidth, [xsi].dHeight, \
                    DXGI_FORMAT_R16G16B16A16_FLOAT
  invoke RT_Create, pDevice, addr [xsi].DepthTarget, [xsi].dWidth, [xsi].dHeight, \
                    DXGI_FORMAT_D32_FLOAT
  mov eax, [xsi].dWidth
  shr eax, 1
  adc eax, 0                                            ;Round up, at least 1
  mov dHalfWidth, eax
  mov eax, [xsi].dHeight
  shr eax, 1
  adc eax, 0
  mov dHalfHeight, eax
  invoke RT_Create, pDevice, addr [xsi].BloomA, dHalfWidth, dHalfHeight, \
                    DXGI_FORMAT_R16G16B16A16_FLOAT
  invoke RT_Create, pDevice, addr [xsi].BloomB, dHalfWidth, dHalfHeight, \
                    DXGI_FORMAT_R16G16B16A16_FLOAT
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.SetToneMapping
; Purpose:    Select the tone mapping and set the radio mark in the View menu.
; Arguments:  Arg1: TONE_CLAMP, TONE_REINHARD or TONE_ACES.
; Return:     eax = Zero.

Method Application.SetToneMapping, uses xbx xsi, dMode:DWORD
  SetObject xsi
  m2m [xsi].dToneMapping, dMode, eax
  mov ebx, dMode
  add ebx, IDM_VIEW_CLAMP
  invoke GetMenu, [xsi].hWnd
  invoke CheckMenuRadioItem, xax, IDM_VIEW_CLAMP, IDM_VIEW_ACES, ebx, MF_BYCOMMAND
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
