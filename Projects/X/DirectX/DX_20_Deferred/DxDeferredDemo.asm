; ==================================================================================================
; Title:      DxDeferredDemo.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 20: deferred shading with many point lights.
; Notes:      Version 2.0.0, December 2026
;               - New demo, not part of the ObjAsm32 DirectX samples.
;               - Up to 1024 colored point lights fly over a floor with 49 objects.
;               - Pass 1 (geometry) draws the scene once into the G-buffer: albedo and specular
;                 (RGBA8), normal (RGBA16F) and position (RGBA32F), all in world space, with its
;                 own depth buffer.
;               - Pass 2 (light) writes into a 16 bit float image: a full screen triangle adds the
;                 ambient and moon light, then one sphere per light (instanced, front faces
;                 culled so it works with the eye inside) adds that light to the pixels it
;                 covers. The cost depends on the lit pixels, not on objects x lights.
;               - Small glowing spheres show the lights, then the image is tone mapped into the
;                 back buffer.
;               - The light positions are computed in the vertex shader from fixed orbits and
;                 the time, so the instance buffer never changes.
;               - F2 light volumes, F3 G-buffer views, F5 pause, + and - number of lights. Mouse
;                 drag orbits the camera, the wheel zooms.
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

include DxDeferredDemo_Shared.inc                       ;Application information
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

;Instance data of a light, see DxDeferredDemo.hlsl
LIGHT struct
  vOrbit    DXVECTOR4   <>                              ;Radius, height, speed, phase
  vColor    DXVECTOR4   <>                              ;rgb = color, a = range
LIGHT ends

;Constant buffer, see DxDeferredDemo.hlsl
SCENE_CONSTANTS struct
  mViewProj       DXMATRIX    <>
  mWorld          DXMATRIX    <>
  vAlbedo         DXVECTOR4   <>                        ;rgb = color, a = specular, a < 0: floor
  vEyePos         DXVECTOR4   <>
  vParams         DXVECTOR4   <>                        ;Time, view index, marker size
SCENE_CONSTANTS ends

MAX_LIGHTS      equ   1024
MIN_LIGHTS      equ   16
OBJECTS_PER_ROW equ   7
OBJECTS         equ   OBJECTS_PER_ROW*OBJECTS_PER_ROW

MESH_SEGMENTS   equ   48                                ;Objects
MESH_SIDES      equ   24
MESH_VERTICES   equ   (MESH_SEGMENTS + 1)*(MESH_SIDES + 1)
MESH_INDICES    equ   MESH_SEGMENTS*MESH_SIDES*6
VOLUME_SEGMENTS equ   16                                ;Light spheres
VOLUME_SIDES    equ   8
VOLUME_VERTICES equ   (VOLUME_SEGMENTS + 1)*(VOLUME_SIDES + 1)
VOLUME_INDICES  equ   VOLUME_SEGMENTS*VOLUME_SIDES*6

TEXT_COLOR      equ   0FFFFFFFFh

.const
szPosition  CHRA  "POSITION", 0
szNormal    CHRA  "NORMAL", 0
szTexCoord  CHRA  "TEXCOORD", 0
InputLayout D3D11_INPUT_ELEMENT_DESC \
              {offset szPosition, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, VERTEX.Pos, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset szNormal, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, VERTEX.Nrm, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}
;Light spheres: the sphere from slot 0, one LIGHT per instance from slot 1
LightLayout D3D11_INPUT_ELEMENT_DESC \
              {offset szPosition, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, VERTEX.Pos, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset szTexCoord, 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, LIGHT.vOrbit, \
               D3D11_INPUT_PER_INSTANCE_DATA, 1}, \
              {offset szTexCoord, 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, LIGHT.vColor, \
               D3D11_INPUT_PER_INSTANCE_DATA, 1}

;Floor: two clockwise triangles seen from above
FloorVertices   VERTEX  {{-15.0, 0.0, -15.0}, {0.0, 1.0, 0.0}}, {{-15.0, 0.0,  15.0}, {0.0, 1.0, 0.0}}, \
                        {{ 15.0, 0.0,  15.0}, {0.0, 1.0, 0.0}}, {{-15.0, 0.0, -15.0}, {0.0, 1.0, 0.0}}, \
                        {{ 15.0, 0.0,  15.0}, {0.0, 1.0, 0.0}}, {{ 15.0, 0.0, -15.0}, {0.0, 1.0, 0.0}}
FLOOR_SIZE      equ   $ - FloorVertices
FloorAlbedo     DXVECTOR4   {0.0, 0.0, 0.0, -1.0}       ;a < 0: tiles in the pixel shader

ObjectPalette   DXVECTOR4   {0.85, 0.85, 0.85, 0.8}, {0.90, 0.55, 0.35, 0.6}, \
                            {0.40, 0.65, 0.90, 0.7}, {0.60, 0.85, 0.45, 0.5}
LightPalette    DXVECTOR4   {1.00, 0.25, 0.15, 0.0}, {1.00, 0.60, 0.10, 0.0}, \
                            {1.00, 0.95, 0.30, 0.0}, {0.30, 1.00, 0.30, 0.0}, \
                            {0.20, 0.80, 1.00, 0.0}, {0.30, 0.40, 1.00, 0.0}, \
                            {1.00, 0.30, 0.90, 0.0}
LIGHT_COLORS    equ   7

vTarget     DXVECTOR3   {0.0, 0.5, 0.0}                 ;Camera target
vUpDir      DXVECTOR3   {0.0, 1.0, 0.0}
r4TwoPi     REAL4   6.2831853
r4Pi        REAL4   3.1415927
r4HalfPi    REAL4   1.5707963

.data
Setup       D3D11_SETUP   {}                            ;Current settings
dRandSeed   DWORD   5EED1234h

.data?
TorusVertices   VERTEX      MESH_VERTICES dup(<>)
SphereVertices  VERTEX      MESH_VERTICES dup(<>)
VolumeVertices  VERTEX      VOLUME_VERTICES dup(<>)
MeshIndices     WORD        MESH_INDICES dup(?)
VolumeIndices   WORD        VOLUME_INDICES dup(?)
Lights          LIGHT       MAX_LIGHTS dup(<>)
ObjWorld        DXMATRIX    OBJECTS dup(<>)
ObjAlbedo       DXVECTOR4   OBJECTS dup(<>)


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Deferred shading demo with a mouse controlled orbit camera.

Object Application,, D3D11App
  RedefineMethod    CreateScene
  RedefineMethod    Move,           REAL4
  RedefineMethod    ReleaseScene
  RedefineMethod    Render
  RedefineMethod    ResizeScene
  VirtualMethod     DrawMesh,       POINTER, PDXMATRIX, POINTER, DWORD
  VirtualMethod     RenderText
  VirtualMethod     SetTargets,     DWORD, DWORD, POINTER
  VirtualMethod     Toggle,         DWORD, POINTER

  RedefineMethod    OnCommand,      WPARAM, LPARAM
  RedefineMethod    OnKeyDown,      WPARAM, LPARAM
  VirtualEvent      OnLButtonDown,  WM_LBUTTONDOWN
  RedefineMethod    OnLButtonUp,    WPARAM, LPARAM      ;Window uses them too
  RedefineMethod    OnMouseMove,    WPARAM, LPARAM
  VirtualEvent      OnMouseWheel,   WM_MOUSEWHEEL

  DefineVariable    pFont,          $ObjPtr(D3D11Font),     NULL
  DefineVariable    pCamera,        $ObjPtr(D3D11Camera),   NULL
  DefineVariable    pVS,            POINTER,    NULL    ;ID3D11VertexShader (geometry pass)
  DefineVariable    pPS,            POINTER,    NULL    ;ID3D11PixelShader (geometry pass)
  DefineVariable    pLayout,        POINTER,    NULL    ;ID3D11InputLayout
  DefineVariable    pVSQuad,        POINTER,    NULL    ;Full screen passes
  DefineVariable    pPSAmbient,     POINTER,    NULL
  DefineVariable    pPSFinal,       POINTER,    NULL
  DefineVariable    pPSShow,        POINTER,    NULL
  DefineVariable    pVSLight,       POINTER,    NULL    ;Light spheres
  DefineVariable    pLightLayout,   POINTER,    NULL
  DefineVariable    pPSLight,       POINTER,    NULL
  DefineVariable    pPSVolume,      POINTER,    NULL
  DefineVariable    pVSMarker,      POINTER,    NULL
  DefineVariable    pPSMarker,      POINTER,    NULL
  DefineVariable    pTorusVB,       POINTER,    NULL    ;ID3D11Buffer
  DefineVariable    pSphereVB,      POINTER,    NULL
  DefineVariable    pFloorVB,       POINTER,    NULL
  DefineVariable    pVolumeVB,      POINTER,    NULL
  DefineVariable    pLightVB,       POINTER,    NULL    ;Instances
  DefineVariable    pIB,            POINTER,    NULL    ;Torus and sphere share the indices
  DefineVariable    pVolumeIB,      POINTER,    NULL
  DefineVariable    pCB,            POINTER,    NULL    ;SCENE_CONSTANTS
  DefineVariable    pSampler,       POINTER,    NULL    ;ID3D11SamplerState
  DefineVariable    pBlendAdd,      POINTER,    NULL    ;ID3D11BlendState
  DefineVariable    pNoDepth,       POINTER,    NULL    ;ID3D11DepthStencilState
  DefineVariable    pRSCullFront,   POINTER,    NULL    ;ID3D11RasterizerState
  DefineVariable    pRSWire,        POINTER,    NULL
  DefineVariable    GAlbedo,        RENDER_TARGET, {}   ;G-buffer
  DefineVariable    GNormal,        RENDER_TARGET, {}
  DefineVariable    GPosition,      RENDER_TARGET, {}
  DefineVariable    LightBuffer,    RENDER_TARGET, {}   ;Lit image, 16 bit float
  DefineVariable    Depth,          RENDER_TARGET, {}
  DefineVariable    Scene,          SCENE_CONSTANTS, {}
  DefineVariable    dLineHeight,    DWORD,      20
  DefineVariable    dLights,        DWORD,      128
  DefineVariable    bVolumes,       DWORD,      FALSE
  DefineVariable    bGBuffer,       DWORD,      TRUE
  DefineVariable    bDragging,      DWORD,      FALSE
  DefineVariable    sdLastX,        SDWORD,     0
  DefineVariable    sdLastY,        SDWORD,     0
  DefineVariable    r4Yaw,          REAL4,      0.4     ;Orbit angles in radians
  DefineVariable    r4Pitch,        REAL4,      0.6
  DefineVariable    r4Distance,     REAL4,      24.0    ;Orbit radius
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
; Procedure:  BuildMesh
; Purpose:    Fill a vertex array with a torus or a sphere. Angle a goes around the y axis in
;             dSegs steps, angle b from r4BStart over r4BRange in dSides steps:
;               Position = ((R + r cos b) cos a, r sin b, (R + r cos b) sin a)
;               Normal   = (cos b cos a, sin b, cos b sin a)
;             Torus: b = 0 to 2 Pi. Sphere: R = 0, b = -Pi/2 to Pi/2.
; Arguments:  Arg1: -> Vertex array ((dSegs + 1)*(dSides + 1) elements).
;             Arg2: Ring radius R.
;             Arg3: Tube radius r.
;             Arg4: Number of segments around the y axis.
;             Arg5: Number of sides.
;             Arg6: First angle b.
;             Arg7: Range of angle b.
; Return:     Nothing.

BuildMesh proc uses xdi pVertices:POINTER, r4Major:REAL4, r4Minor:REAL4, dSegs:DWORD, \
                        dSides:DWORD, r4BStart:REAL4, r4BRange:REAL4
  local dSeg:DWORD, dSide:DWORD, r4SinA:REAL4, r4CosA:REAL4, r4SinB:REAL4, r4CosB:REAL4
  local r4StepA:REAL4, r4StepB:REAL4

  fld r4TwoPi
  fidiv dSegs
  fstp r4StepA
  fld r4BRange
  fidiv dSides
  fstp r4StepB
  mov xdi, pVertices
  mov dSeg, 0
  mov eax, dSeg
  .while eax <= dSegs
    fild dSeg
    fmul r4StepA
    fsincos
    fstp r4CosA
    fstp r4SinA
    mov dSide, 0
    mov eax, dSide
    .while eax <= dSides
      fild dSide
      fmul r4StepB
      fadd r4BStart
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
      mov eax, dSide
    .endw
    inc dSeg
    mov eax, dSeg
  .endw
  ret
BuildMesh endp

; --------------------------------------------------------------------------------------------------
; Procedure:  BuildIndices
; Purpose:    Fill an index array: two clockwise triangles per quad, seen from outside,
;             (v0, v2, v1) and (v1, v2, v3) with v0 = (a, b), v1 = (a + 1, b), v2 = (a, b + 1),
;             v3 = (a + 1, b + 1).
; Arguments:  Arg1: -> Index array (dSegs*dSides*6 WORDs).
;             Arg2: Number of segments.
;             Arg3: Number of sides.
; Return:     Nothing.

BuildIndices proc uses xbx xdi pIndices:POINTER, dSegs:DWORD, dSides:DWORD
  local dRow:DWORD

  mov eax, dSides
  inc eax
  mov dRow, eax
  mov xdi, pIndices
  xor ebx, ebx                                          ;Segment
  .while ebx < dSegs
    mov eax, dRow
    imul eax, ebx                                       ;v0 of the first quad
    xor ecx, ecx
    .while ecx < dSides
      mov edx, eax
      add edx, dRow                                     ;v1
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

; --------------------------------------------------------------------------------------------------
; Procedure:  BuildObjects
; Purpose:    Place 7 x 7 objects on the floor: spheres and standing tori, alternating.
; Arguments:  None.
; Return:     Nothing.

BuildObjects proc uses xbx xdi xsi
  local dCol:DWORD, dLine:DWORD, r4X:REAL4, r4Z:REAL4, r4Angle:REAL4, mPart:DXMATRIX

  lea xdi, ObjWorld
  lea xsi, ObjAlbedo
  xor ebx, ebx                                          ;Object index
  mov dLine, 0
  .while dLine < OBJECTS_PER_ROW
    mov dCol, 0
    .while dCol < OBJECTS_PER_ROW
      mov eax, dCol
      sub eax, OBJECTS_PER_ROW/2
      cvtsi2ss xmm0, eax
      mulss xmm0, $CReal4(3.6)
      movss r4X, xmm0
      mov eax, dLine
      sub eax, OBJECTS_PER_ROW/2
      cvtsi2ss xmm0, eax
      mulss xmm0, $CReal4(3.6)
      movss r4Z, xmm0
      mov eax, dCol
      add eax, dLine
      .if eax & 1
        ;Torus, standing and turned
        invoke DXM_MatrixRotationX, xdi, r4HalfPi
        cvtsi2ss xmm0, ebx
        mulss xmm0, $CReal4(0.7)
        movss r4Angle, xmm0
        invoke DXM_MatrixRotationY, addr mPart, r4Angle
        invoke DXM_MatrixMultiply, xdi, xdi, addr mPart
        invoke DXM_MatrixTranslation, addr mPart, r4X, $CReal4(1.0), r4Z
      .else
        invoke DXM_MatrixScaling, xdi, $CReal4(0.8), $CReal4(0.8), $CReal4(0.8)
        invoke DXM_MatrixTranslation, addr mPart, r4X, $CReal4(0.8), r4Z
      .endif
      invoke DXM_MatrixMultiply, xdi, xdi, addr mPart
      mov eax, ebx
      and eax, 3
      shl eax, 4                                        ;* sizeof DXVECTOR4
      lea xdx, ObjectPalette
      add xdx, xax
      invoke MemClone, xsi, xdx, sizeof DXVECTOR4
      add xdi, sizeof DXMATRIX
      add xsi, sizeof DXVECTOR4
      inc ebx
      inc dCol
    .endw
    inc dLine
  .endw
  ret
BuildObjects endp

; --------------------------------------------------------------------------------------------------
; Procedure:  BuildLights
; Purpose:    Give each light a random orbit, color and range.
; Arguments:  None.
; Return:     Nothing.

BuildLights proc uses xbx xdi
  local dLight:DWORD, r4Scale:REAL4

  mov dRandSeed, 5EED1234h                              ;The same lights after File/Setup
  lea xdi, Lights
  mov dLight, 0
  .while dLight < MAX_LIGHTS
    invoke RandFloat
    mulss xmm0, $CReal4(12.5)
    addss xmm0, $CReal4(1.5)
    movss [xdi].LIGHT.vOrbit.x, xmm0                    ;Orbit radius 1.5 to 14
    invoke RandFloat
    mulss xmm0, $CReal4(2.2)
    addss xmm0, $CReal4(0.4)
    movss [xdi].LIGHT.vOrbit.y, xmm0                    ;Height 0.4 to 2.6
    invoke RandFloat
    mulss xmm0, $CReal4(0.45)
    addss xmm0, $CReal4(0.15)
    movss [xdi].LIGHT.vOrbit.z, xmm0                    ;Speed 0.15 to 0.6 rad/s
    invoke RandFloat
    comiss xmm0, $CReal4(0.5)
    .if CARRY?                                          ;Half of them turn the other way
      movss xmm0, [xdi].LIGHT.vOrbit.z
      xorps xmm1, xmm1
      subss xmm1, xmm0
      movss [xdi].LIGHT.vOrbit.z, xmm1
    .endif
    invoke RandFloat
    mulss xmm0, r4TwoPi
    movss [xdi].LIGHT.vOrbit.w, xmm0                    ;Phase

    ;Color from the palette, intensity 0.6 to 1.0
    invoke RandFloat
    mulss xmm0, $CReal4(7.0)                            ;LIGHT_COLORS
    cvttss2si ebx, xmm0
    shl ebx, 4                                          ;* sizeof DXVECTOR4
    invoke RandFloat
    mulss xmm0, $CReal4(0.4)
    addss xmm0, $CReal4(0.6)
    movss r4Scale, xmm0
    lea xdx, LightPalette
    add xdx, xbx
    movss xmm0, [xdx].DXVECTOR4.x
    mulss xmm0, r4Scale
    movss [xdi].LIGHT.vColor.x, xmm0
    movss xmm0, [xdx].DXVECTOR4.y
    mulss xmm0, r4Scale
    movss [xdi].LIGHT.vColor.y, xmm0
    movss xmm0, [xdx].DXVECTOR4.z
    mulss xmm0, r4Scale
    movss [xdi].LIGHT.vColor.z, xmm0
    invoke RandFloat
    mulss xmm0, $CReal4(2.0)
    addss xmm0, $CReal4(2.0)
    movss [xdi].LIGHT.vColor.w, xmm0                    ;Range 2 to 4

    add xdi, sizeof LIGHT
    inc dLight
  .endw
  ret
BuildLights endp


; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateScene
; Purpose:    Create the font, the camera, the meshes, the shaders and the states. The render
;             targets are created in ResizeScene.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xdi xsi
  local pDevice:POINTER, pSource:POINTER, xSize:XWORD, hDC:HDC, pBlob:POINTER
  local pCode:POINTER, xCodeSize:XWORD, hResult:DWORD
  local SD:D3D11_SAMPLER_DESC, RD:D3D11_RASTERIZER_DESC, BlD:D3D11_BLEND_DESC
  local DSD:D3D11_DEPTH_STENCIL_DESC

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
  m2m [xdi].$Obj(D3D11Camera).r4ZNear, $CReal4(0.1), eax
  m2m [xdi].$Obj(D3D11Camera).r4ZFar, $CReal4(150.0), eax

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
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_ambient"), $OfsCStrA("ps_4_0"), \
                          addr [xsi].pPSAmbient
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_final"), $OfsCStrA("ps_4_0"), \
                          addr [xsi].pPSFinal
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_show"), $OfsCStrA("ps_4_0"), \
                          addr [xsi].pPSShow
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_light"), $OfsCStrA("ps_4_0"), \
                          addr [xsi].pPSLight
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_volume"), $OfsCStrA("ps_4_0"), \
                          addr [xsi].pPSVolume
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("vs_marker"), $OfsCStrA("vs_4_0"), \
                          addr [xsi].pVSMarker
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_marker"), $OfsCStrA("ps_4_0"), \
                          addr [xsi].pPSMarker
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  ;Light vertex shader and its input layout with the instance data
  OCall xbx::Direct3D11.CompileShader, pSource, xSize, $OfsCStrA("vs_light"), \
                                       $OfsCStrA("vs_4_0"), addr pBlob
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  mov pCode, $ICall(pBlob::ID3D10Blob.GetBufferPointer)
  mov xCodeSize, $ICall(pBlob::ID3D10Blob.GetBufferSize)
  ICall pDevice::ID3D11Device.CreateVertexShader, pCode, xCodeSize, NULL, addr [xsi].pVSLight
  mov hResult, eax
  .if SUCCEEDED(eax)
    ICall pDevice::ID3D11Device.CreateInputLayout, offset LightLayout, lengthof LightLayout, \
                                                   pCode, xCodeSize, addr [xsi].pLightLayout
    mov hResult, eax
  .endif
  ICall pBlob::ID3D10Blob.Release
  .if SDWORD ptr hResult < 0
    xor eax, eax
    ExitMethod
  .endif

  ;Meshes, objects and lights
  invoke BuildMesh, offset TorusVertices, $CReal4(0.7), $CReal4(0.28), MESH_SEGMENTS, \
                    MESH_SIDES, $CReal4(0.0), r4TwoPi
  invoke BuildMesh, offset SphereVertices, $CReal4(0.0), $CReal4(1.0), MESH_SEGMENTS, \
                    MESH_SIDES, $CReal4(-1.5707963), r4Pi
  invoke BuildMesh, offset VolumeVertices, $CReal4(0.0), $CReal4(1.0), VOLUME_SEGMENTS, \
                    VOLUME_SIDES, $CReal4(-1.5707963), r4Pi
  invoke BuildIndices, offset MeshIndices, MESH_SEGMENTS, MESH_SIDES
  invoke BuildIndices, offset VolumeIndices, VOLUME_SEGMENTS, VOLUME_SIDES
  invoke BuildObjects
  invoke BuildLights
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
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, sizeof VolumeVertices, \
                                      offset VolumeVertices, D3D11_USAGE_IMMUTABLE, \
                                      addr [xsi].pVolumeVB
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
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, sizeof Lights, \
                                      offset Lights, D3D11_USAGE_IMMUTABLE, addr [xsi].pLightVB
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
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_INDEX_BUFFER, sizeof VolumeIndices, \
                                      offset VolumeIndices, D3D11_USAGE_IMMUTABLE, \
                                      addr [xsi].pVolumeIB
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

  ;States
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

  ;Light spheres: the back faces, so a sphere around the eye still works
  invoke MemZero, addr RD, sizeof RD
  mov RD.FillMode, D3D11_FILL_SOLID
  mov RD.CullMode, D3D11_CULL_FRONT
  mov RD.DepthClipEnable, FALSE                         ;Spheres behind the far plane too
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRSCullFront
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  mov RD.FillMode, D3D11_FILL_WIREFRAME
  mov RD.CullMode, D3D11_CULL_BACK
  mov RD.DepthClipEnable, TRUE
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRSWire
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DrawMesh
; Purpose:    Update the constant buffer and draw a mesh into the G-buffer.
; Arguments:  Arg1: -> ID3D11Buffer with the vertices.
;             Arg2: -> World matrix.
;             Arg3: -> Albedo (DXVECTOR4).
;             Arg4: Number of vertices to draw without indices or 0 for an indexed mesh.
; Return:     Nothing.

Method Application.DrawMesh, uses xbx xsi, pVB:POINTER, pWorld:PDXMATRIX, pAlbedo:POINTER, \
                                            dVertices:DWORD
  local pContext:POINTER, dStride:DWORD, dOffset:DWORD

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  invoke MemClone, addr [xsi].Scene.mWorld, pWorld, sizeof DXMATRIX
  invoke MemClone, addr [xsi].Scene.vAlbedo, pAlbedo, sizeof DXVECTOR4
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
; Method:     Application.Move
; Purpose:    Place the orbit camera.
; Arguments:  Arg1: Time since the last frame in seconds.
; Return:     Nothing.

Method Application.Move, uses xbx xsi, r4Delta:REAL4
  local vEye:DXVECTOR3, r4SinY:REAL4, r4CosY:REAL4, r4SinP:REAL4, r4CosP:REAL4

  SetObject xsi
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
  .elseif ax == IDM_VIEW_VOLUMES
    OCall xsi.Toggle, IDM_VIEW_VOLUMES, addr [xsi].bVolumes
  .elseif ax == IDM_VIEW_GBUFFER
    OCall xsi.Toggle, IDM_VIEW_GBUFFER, addr [xsi].bGBuffer
  .elseif ax == IDM_VIEW_PAUSE
    OCall xsi.Toggle, IDM_VIEW_PAUSE, addr [xsi].bPaused
  .elseif ax == IDM_VIEW_MORE
    .if [xsi].dLights < MAX_LIGHTS
      shl [xsi].dLights, 1
    .endif
    xor eax, eax
  .elseif ax == IDM_VIEW_LESS
    .if [xsi].dLights > MIN_LIGHTS
      shr [xsi].dLights, 1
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
    mov eax, IDM_VIEW_VOLUMES
  .elseif eax == VK_F3
    mov eax, IDM_VIEW_GBUFFER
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
  maxss xmm0, $CReal4(3.0)
  minss xmm0, $CReal4(60.0)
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
  invoke RT_Release, addr [xsi].Depth
  invoke RT_Release, addr [xsi].LightBuffer
  invoke RT_Release, addr [xsi].GPosition
  invoke RT_Release, addr [xsi].GNormal
  invoke RT_Release, addr [xsi].GAlbedo
  SAFE_RELEASE_AND_NULLIFY [xsi].pRSWire
  SAFE_RELEASE_AND_NULLIFY [xsi].pRSCullFront
  SAFE_RELEASE_AND_NULLIFY [xsi].pNoDepth
  SAFE_RELEASE_AND_NULLIFY [xsi].pBlendAdd
  SAFE_RELEASE_AND_NULLIFY [xsi].pSampler
  SAFE_RELEASE_AND_NULLIFY [xsi].pCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pVolumeIB
  SAFE_RELEASE_AND_NULLIFY [xsi].pIB
  SAFE_RELEASE_AND_NULLIFY [xsi].pLightVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pVolumeVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pFloorVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pSphereVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pTorusVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pPSMarker
  SAFE_RELEASE_AND_NULLIFY [xsi].pVSMarker
  SAFE_RELEASE_AND_NULLIFY [xsi].pPSVolume
  SAFE_RELEASE_AND_NULLIFY [xsi].pPSLight
  SAFE_RELEASE_AND_NULLIFY [xsi].pLightLayout
  SAFE_RELEASE_AND_NULLIFY [xsi].pVSLight
  SAFE_RELEASE_AND_NULLIFY [xsi].pPSShow
  SAFE_RELEASE_AND_NULLIFY [xsi].pPSFinal
  SAFE_RELEASE_AND_NULLIFY [xsi].pPSAmbient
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
; Purpose:    Geometry pass, light pass, light markers, tone mapping, overlays and text.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xdi xsi
  local pContext:POINTER, VP:D3D11_VIEWPORT, Zero[4]:REAL4
  local RTVs[3]:POINTER, SRVs[4]:POINTER, VBs[2]:POINTER, Strides[2]:DWORD, Offsets[2]:DWORD
  local dObject:DWORD, dView:DWORD, pAlbedo:POINTER, dVolumes:DWORD

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  mov xdi, [xsi].pCamera
  xor eax, eax
  mov Zero[0], eax
  mov Zero[4], eax
  mov Zero[8], eax
  mov Zero[12], eax
  mov SRVs[0*sizeof POINTER], xax
  mov SRVs[1*sizeof POINTER], xax
  mov SRVs[2*sizeof POINTER], xax
  mov SRVs[3*sizeof POINTER], xax

  ;Constants of all passes
  invoke MemClone, addr [xsi].Scene.mViewProj, addr [xdi].$Obj(D3D11Camera).mViewProj, \
                   sizeof DXMATRIX
  m2m [xsi].Scene.vEyePos.x, [xdi].$Obj(D3D11Camera).vPosition.x, eax
  m2m [xsi].Scene.vEyePos.y, [xdi].$Obj(D3D11Camera).vPosition.y, eax
  m2m [xsi].Scene.vEyePos.z, [xdi].$Obj(D3D11Camera).vPosition.z, eax
  m2m [xsi].Scene.vParams.x, [xsi].r4Time, eax
  mov [xsi].Scene.vParams.y, 0
  m2m [xsi].Scene.vParams.z, $CReal4(0.07), eax         ;Marker size
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.PSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.PSSetSamplers, 0, 1, addr [xsi].pSampler

  ;Pass 1: G-buffer ---------------------------------------------------------------------------------
  ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 4, addr SRVs
  m2m RTVs[0*sizeof POINTER], [xsi].GAlbedo.pRTV, xax
  m2m RTVs[1*sizeof POINTER], [xsi].GNormal.pRTV, xax
  m2m RTVs[2*sizeof POINTER], [xsi].GPosition.pRTV, xax
  ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 3, addr RTVs, [xsi].Depth.pDSV
  ICall pContext::ID3D11DeviceContext.RSSetViewports, 1, addr [xsi].GAlbedo.Viewport
  ICall pContext::ID3D11DeviceContext.ClearRenderTargetView, [xsi].GAlbedo.pRTV, addr Zero
  ICall pContext::ID3D11DeviceContext.ClearRenderTargetView, [xsi].GNormal.pRTV, addr Zero
  ICall pContext::ID3D11DeviceContext.ClearRenderTargetView, [xsi].GPosition.pRTV, addr Zero
  ICall pContext::ID3D11DeviceContext.ClearDepthStencilView, [xsi].Depth.pDSV, \
                                                             D3D11_CLEAR_DEPTH, $CReal4(1.0), 0
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLayout
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
  ICall pContext::ID3D11DeviceContext.IASetIndexBuffer, [xsi].pIB, DXGI_FORMAT_R16_UINT, 0
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
  invoke DXM_MatrixIdentity, addr [xsi].Scene.mWorld
  OCall xsi.DrawMesh, [xsi].pFloorVB, addr [xsi].Scene.mWorld, offset FloorAlbedo, 6
  lea xdi, ObjWorld
  mov dObject, 0
  .while dObject < OBJECTS
    mov eax, dObject
    shl eax, 4                                          ;* sizeof DXVECTOR4
    lea xdx, ObjAlbedo
    add xdx, xax
    mov pAlbedo, xdx                                    ;Not in a register: invoke uses rdx
    .if dObject & 1
      OCall xsi.DrawMesh, [xsi].pTorusVB, xdi, pAlbedo, 0
    .else
      OCall xsi.DrawMesh, [xsi].pSphereVB, xdi, pAlbedo, 0
    .endif
    add xdi, sizeof DXMATRIX
    inc dObject
  .endw

  ;Pass 2: light ------------------------------------------------------------------------------------
  ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 1, addr [xsi].LightBuffer.pRTV, NULL
  m2m SRVs[0*sizeof POINTER], [xsi].GAlbedo.pSRV, xax
  m2m SRVs[1*sizeof POINTER], [xsi].GNormal.pSRV, xax
  m2m SRVs[2*sizeof POINTER], [xsi].GPosition.pSRV, xax
  ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 3, addr SRVs
  ICall pContext::ID3D11DeviceContext.OMSetDepthStencilState, [xsi].pNoDepth, 0
  ;Ambient and moon light for every pixel
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, NULL
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVSQuad, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPSAmbient, NULL, 0
  ICall pContext::ID3D11DeviceContext.Draw, 3, 0
  ;One sphere per light, added
  ICall pContext::ID3D11DeviceContext.OMSetBlendState, [xsi].pBlendAdd, NULL, 0FFFFFFFFh
  ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRSCullFront
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLightLayout
  m2m VBs[0*sizeof POINTER], [xsi].pVolumeVB, xax
  m2m VBs[1*sizeof POINTER], [xsi].pLightVB, xax
  mov Strides[0], sizeof VERTEX
  mov Strides[4], sizeof LIGHT
  mov Offsets[0], 0
  mov Offsets[4], 0
  ICall pContext::ID3D11DeviceContext.IASetVertexBuffers, 0, 2, addr VBs, addr Strides, \
                                                          addr Offsets
  ICall pContext::ID3D11DeviceContext.IASetIndexBuffer, [xsi].pVolumeIB, DXGI_FORMAT_R16_UINT, 0
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVSLight, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPSLight, NULL, 0
  ICall pContext::ID3D11DeviceContext.DrawIndexedInstanced, VOLUME_INDICES, [xsi].dLights, 0, 0, 0
  ICall pContext::ID3D11DeviceContext.OMSetBlendState, NULL, NULL, 0FFFFFFFFh
  ICall pContext::ID3D11DeviceContext.RSSetState, NULL
  ICall pContext::ID3D11DeviceContext.OMSetDepthStencilState, NULL, 0

  ;Light markers, hidden by the objects in front of them
  ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 1, addr [xsi].LightBuffer.pRTV, \
                                                          [xsi].Depth.pDSV
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVSMarker, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPSMarker, NULL, 0
  ICall pContext::ID3D11DeviceContext.DrawIndexedInstanced, VOLUME_INDICES, [xsi].dLights, 0, 0, 0

  ;Tone mapping into the back buffer -----------------------------------------------------------------
  ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 1, addr [xbx].$Obj(Direct3D11).pRTV, NULL
  ICall pContext::ID3D11DeviceContext.RSSetViewports, 1, addr [xbx].$Obj(Direct3D11).Viewport
  ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 3, 1, addr [xsi].LightBuffer.pSRV
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, NULL
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVSQuad, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPSFinal, NULL, 0
  ICall pContext::ID3D11DeviceContext.Draw, 3, 0

  ;Light volumes as wire frames, at most 64, more would cover everything
  .if [xsi].bVolumes != FALSE
    mov eax, [xsi].dLights
    .if eax > 64
      mov eax, 64
    .endif
    mov dVolumes, eax
    ICall pContext::ID3D11DeviceContext.OMSetBlendState, [xsi].pBlendAdd, NULL, 0FFFFFFFFh
    ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRSWire
    ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLightLayout
    ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVSLight, NULL, 0
    ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPSVolume, NULL, 0
    ICall pContext::ID3D11DeviceContext.DrawIndexedInstanced, VOLUME_INDICES, dVolumes, 0, 0, 0
    ICall pContext::ID3D11DeviceContext.OMSetBlendState, NULL, NULL, 0FFFFFFFFh
    ICall pContext::ID3D11DeviceContext.RSSetState, NULL
  .endif

  ;G-buffer views in a row at the bottom: albedo, normal, distance, light
  .if [xsi].bGBuffer != FALSE
    ICall pContext::ID3D11DeviceContext.IASetInputLayout, NULL
    ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVSQuad, NULL, 0
    ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPSShow, NULL, 0
    mov eax, [xsi].dWidth
    shr eax, 2
    sub eax, 8
    cvtsi2ss xmm0, eax                                  ;Width = window / 4 - 8
    movss VP.Width_, xmm0
    mulss xmm0, $CReal4(0.75)
    movss VP.Height, xmm0
    cvtsi2ss xmm1, [xsi].dHeight
    subss xmm1, xmm0
    subss xmm1, $CReal4(4.0)
    movss VP.TopLeftY, xmm1
    mov VP.MinDepth, 0
    m2m VP.MaxDepth, $CReal4(1.0), eax
    mov dView, 0
    .while dView < 4
      cvtsi2ss xmm0, dView
      movss [xsi].Scene.vParams.y, xmm0
      ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCB, 0, NULL, \
                                                             addr [xsi].Scene, 0, 0
      cvtsi2ss xmm0, dView
      movss xmm1, VP.Width_
      addss xmm1, $CReal4(8.0)
      mulss xmm0, xmm1
      addss xmm0, $CReal4(4.0)
      movss VP.TopLeftX, xmm0
      ICall pContext::ID3D11DeviceContext.RSSetViewports, 1, addr VP
      ICall pContext::ID3D11DeviceContext.Draw, 3, 0
      inc dView
    .endw
    ICall pContext::ID3D11DeviceContext.RSSetViewports, 1, addr [xbx].$Obj(Direct3D11).Viewport
  .endif

  ;The G-buffer and the light buffer are targets again in the next frame
  mov SRVs[0*sizeof POINTER], NULL
  mov SRVs[1*sizeof POINTER], NULL
  mov SRVs[2*sizeof POINTER], NULL
  ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 4, addr SRVs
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
  invoke wsprintf, addr cBuffer, $OfsCStr("Lights: %u (+/-)"), [xsi].dLights
  OCall xbx::D3D11Font.DrawAt, 4, sdY, addr cBuffer, TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("F2: Light volumes   F3: G-buffer   F5: Pause"), \
                              TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("Drag: Orbit   Wheel: Zoom   Esc: Quit"), \
                              TEXT_COLOR
  OCall xbx::D3D11Font.EndText
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ResizeScene
; Purpose:    Create the G-buffer, the light buffer and the depth buffer in the window size and
;             adapt the camera projection.
; Arguments:  None.
; Return:     Nothing.

Method Application.ResizeScene, uses xbx xsi
  SetObject xsi
  OCall xsi.SetTargets, [xsi].dWidth, [xsi].dHeight, NULL
  OCall [xsi].pCamera::D3D11Camera.SetProjection, [xsi].dWidth, [xsi].dHeight
  OCall [xsi].pCamera::D3D11Camera.Update, $CReal4(0.0)
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.SetTargets
; Purpose:    (Re)create the render targets.
; Arguments:  Arg1: Width in pixels.
;             Arg2: Height in pixels.
;             Arg3: Reserved, NULL.
; Return:     eax = HRESULT.

Method Application.SetTargets, uses xbx xsi, dTargetW:DWORD, dTargetH:DWORD, pReserved:POINTER
  local pDevice:POINTER

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  invoke RT_Create, pDevice, addr [xsi].GAlbedo, dTargetW, dTargetH, DXGI_FORMAT_R8G8B8A8_UNORM
  .if SUCCEEDED(eax)
    invoke RT_Create, pDevice, addr [xsi].GNormal, dTargetW, dTargetH, \
                      DXGI_FORMAT_R16G16B16A16_FLOAT
  .endif
  .if SUCCEEDED(eax)
    invoke RT_Create, pDevice, addr [xsi].GPosition, dTargetW, dTargetH, \
                      DXGI_FORMAT_R32G32B32A32_FLOAT
  .endif
  .if SUCCEEDED(eax)
    invoke RT_Create, pDevice, addr [xsi].LightBuffer, dTargetW, dTargetH, \
                      DXGI_FORMAT_R16G16B16A16_FLOAT
  .endif
  .if SUCCEEDED(eax)
    invoke RT_Create, pDevice, addr [xsi].Depth, dTargetW, dTargetH, DXGI_FORMAT_D32_FLOAT
  .endif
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
