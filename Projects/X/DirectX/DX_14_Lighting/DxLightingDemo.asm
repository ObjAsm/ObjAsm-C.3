; ==================================================================================================
; Title:      DxLightingDemo.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 14: per-pixel lighting with normal mapping.
; Notes:      Version 2.0.0, December 2026
;               - New demo, not part of the ObjAsm32 DirectX samples.
;               - A brick torus lit by a moving point light. The lighting model is Blinn-Phong,
;                 computed per pixel. The surface normal comes from a tangent space normal map;
;                 each vertex carries a tangent and a bitangent for it.
;               - The textures are not files: at startup a pixel shader draws the bricks into two
;                 512 x 512 render targets at once (color with a specular mask in alpha, and the
;                 normal map, derived from a height function). GenerateMips makes the mipmaps.
;               - The torus is generated here (64 x 32 segments).
;               - Mouse drag orbits the camera, the wheel zooms. F2 wireframe, F3 normal map on/off,
;                 F4 specular on/off, F5 pause.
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

include DxLightingDemo_Shared.inc                       ;Application information
%CStr szAppTitle, "&APP_TITLE"
CStr szSetupFile, "..\DxSetup.dxs"                     ;Saved by DX_01_Setup

D3DAPP_WIDTH    equ   800
D3DAPP_HEIGHT   equ   600

include ..\Common\DialogDX11Setup.inc
include ..\Common\Direct3D11.inc
include ..\Common\D3D11Font.inc
include ..\Common\D3D11Camera.inc
include ..\Common\D3D11App.inc

VERTEX struct
  Pos       DXVECTOR3   <>
  Nrm       DXVECTOR3   <>
  Tan       DXVECTOR3   <>                              ;Direction of increasing u
  Bit       DXVECTOR3   <>                              ;Direction of increasing v
  Tex       DXVECTOR2   <>
VERTEX ends

;Constant buffer, see DxLightingDemo.hlsl
SCENE_CONSTANTS struct
  mWorld    DXMATRIX    <>
  mViewProj DXMATRIX    <>
  vLightPos DXVECTOR4   <>
  vEyePos   DXVECTOR4   <>
  vParams   DXVECTOR4   <>                              ;Normal map, specular, emissive, shininess
SCENE_CONSTANTS ends

TORUS_SEGMENTS  equ   64                                ;Around the ring
TORUS_SIDES     equ   32                                ;Around the tube
TORUS_VERTICES  equ   (TORUS_SEGMENTS + 1)*(TORUS_SIDES + 1)
TORUS_INDICES   equ   TORUS_SEGMENTS*TORUS_SIDES*6
TEX_SIZE        equ   512                               ;Baked textures

TEXT_COLOR      equ   0FFFFFFFFh

.const
szPosition  CHRA  "POSITION", 0
szNormal    CHRA  "NORMAL", 0
szTangent   CHRA  "TANGENT", 0
szBinormal  CHRA  "BINORMAL", 0
szTexCoord  CHRA  "TEXCOORD", 0
InputLayout D3D11_INPUT_ELEMENT_DESC \
              {offset szPosition, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, VERTEX.Pos, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset szNormal, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, VERTEX.Nrm, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset szTangent, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, VERTEX.Tan, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset szBinormal, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, VERTEX.Bit, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset szTexCoord, 0, DXGI_FORMAT_R32G32_FLOAT, 0, VERTEX.Tex, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}

vOrigin     DXVECTOR3   {0.0, 0.0, 0.0}
vUpDir      DXVECTOR3   {0.0, 1.0, 0.0}

r4MajorR    REAL4   1.0                                 ;Ring radius
r4MinorR    REAL4   0.4                                 ;Tube radius
r4StepA     REAL4   0.09817477                          ;2 Pi / TORUS_SEGMENTS
r4StepB     REAL4   0.19634954                          ;2 Pi / TORUS_SIDES
r4StepU     REAL4   0.125                               ;8 texture repeats around the ring
r4StepV     REAL4   0.09375                             ;3 texture repeats around the tube

.data
Setup       D3D11_SETUP   {}                            ;Current settings

.data?
TorusVertices   VERTEX    TORUS_VERTICES dup(<>)
TorusIndices    WORD      TORUS_INDICES dup(?)


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Brick torus with per-pixel lighting and a mouse controlled orbit camera.

Object Application,, D3D11App
  RedefineMethod    CreateScene
  RedefineMethod    Move,           REAL4
  RedefineMethod    ReleaseScene
  RedefineMethod    Render
  RedefineMethod    ResizeScene
  VirtualMethod     BakeTextures
  VirtualMethod     DrawTorus,      PDXMATRIX, DWORD
  VirtualMethod     RenderText
  VirtualMethod     Toggle,         DWORD, POINTER

  RedefineMethod    OnCommand,      WPARAM, LPARAM
  RedefineMethod    OnKeyDown,      WPARAM, LPARAM
  VirtualEvent      OnLButtonDown,  WM_LBUTTONDOWN
  RedefineMethod    OnLButtonUp,    WPARAM, LPARAM      ;Window uses them too
  RedefineMethod    OnMouseMove,    WPARAM, LPARAM
  VirtualEvent      OnMouseWheel,   WM_MOUSEWHEEL

  DefineVariable    pFont,          $ObjPtr(D3D11Font),     NULL
  DefineVariable    pCamera,        $ObjPtr(D3D11Camera),   NULL
  DefineVariable    pVS,            POINTER,    NULL    ;ID3D11VertexShader
  DefineVariable    pPS,            POINTER,    NULL    ;ID3D11PixelShader
  DefineVariable    pLayout,        POINTER,    NULL    ;ID3D11InputLayout
  DefineVariable    pVB,            POINTER,    NULL    ;ID3D11Buffer (vertices)
  DefineVariable    pIB,            POINTER,    NULL    ;ID3D11Buffer (indices)
  DefineVariable    pCB,            POINTER,    NULL    ;ID3D11Buffer (SCENE_CONSTANTS)
  DefineVariable    pDiffuseSRV,    POINTER,    NULL    ;ID3D11ShaderResourceView
  DefineVariable    pNormalSRV,     POINTER,    NULL    ;ID3D11ShaderResourceView
  DefineVariable    pSampler,       POINTER,    NULL    ;ID3D11SamplerState
  DefineVariable    pRSSolid,       POINTER,    NULL    ;ID3D11RasterizerState
  DefineVariable    pRSWire,        POINTER,    NULL    ;ID3D11RasterizerState
  DefineVariable    Constants,      SCENE_CONSTANTS, {}
  DefineVariable    vLight,         DXVECTOR3,  {}      ;Light position
  DefineVariable    dLineHeight,    DWORD,      20
  DefineVariable    bWireframe,     DWORD,      FALSE
  DefineVariable    bNormalMap,     DWORD,      TRUE
  DefineVariable    bSpecular,      DWORD,      TRUE
  DefineVariable    bDragging,      DWORD,      FALSE
  DefineVariable    sdLastX,        SDWORD,     0
  DefineVariable    sdLastY,        SDWORD,     0
  DefineVariable    r4Yaw,          REAL4,      0.0     ;Orbit angles in radians
  DefineVariable    r4Pitch,        REAL4,      0.45
  DefineVariable    r4Distance,     REAL4,      4.5     ;Orbit radius
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  BuildTorus
; Purpose:    Fill TorusVertices and TorusIndices. Angle a goes around the ring (y axis), angle b
;             around the tube:
;               Position  = ((R + r cos b) cos a, r sin b, (R + r cos b) sin a)
;               Normal    = (cos b cos a, sin b, cos b sin a)
;               Tangent   = (-sin a, 0, cos a)                    dP/da
;               Bitangent = (-sin b cos a, cos b, -sin b sin a)   dP/db
;             The seams have their own vertices so that u and v run up to the end.
; Arguments:  None.
; Return:     Nothing.

BuildTorus proc uses xbx xdi
  local dSeg:DWORD, dSide:DWORD, r4SinA:REAL4, r4CosA:REAL4, r4SinB:REAL4, r4CosB:REAL4

  lea xdi, TorusVertices
  mov dSeg, 0
  .while dSeg <= TORUS_SEGMENTS
    fild dSeg
    fmul r4StepA
    fsincos
    fstp r4CosA
    fstp r4SinA
    mov dSide, 0
    .while dSide <= TORUS_SIDES
      fild dSide
      fmul r4StepB
      fsincos
      fstp r4CosB
      fstp r4SinB

      fld r4CosB                                        ;Distance from the y axis
      fmul r4MinorR
      fadd r4MajorR
      fld st(0)
      fmul r4CosA
      fstp [xdi].VERTEX.Pos.x
      fmul r4SinA
      fstp [xdi].VERTEX.Pos.z
      fld r4SinB
      fmul r4MinorR
      fstp [xdi].VERTEX.Pos.y

      fld r4CosB
      fmul r4CosA
      fstp [xdi].VERTEX.Nrm.x
      m2m [xdi].VERTEX.Nrm.y, r4SinB, eax
      fld r4CosB
      fmul r4SinA
      fstp [xdi].VERTEX.Nrm.z

      mov eax, r4SinA
      xor eax, 80000000h
      mov [xdi].VERTEX.Tan.x, eax
      mov [xdi].VERTEX.Tan.y, 0
      m2m [xdi].VERTEX.Tan.z, r4CosA, eax

      fld r4SinB
      fmul r4CosA
      fchs
      fstp [xdi].VERTEX.Bit.x
      m2m [xdi].VERTEX.Bit.y, r4CosB, eax
      fld r4SinB
      fmul r4SinA
      fchs
      fstp [xdi].VERTEX.Bit.z

      fild dSeg
      fmul r4StepU
      fstp [xdi].VERTEX.Tex.x
      fild dSide
      fmul r4StepV
      fstp [xdi].VERTEX.Tex.y

      add xdi, sizeof VERTEX
      inc dSide
    .endw
    inc dSeg
  .endw

  ;Two clockwise triangles per quad, seen from outside: (v0, v2, v1) and (v1, v2, v3)
  ;v0 = (a, b), v1 = (a + 1, b), v2 = (a, b + 1), v3 = (a + 1, b + 1)
  lea xdi, TorusIndices
  xor ebx, ebx                                          ;Segment
  .while ebx < TORUS_SEGMENTS
    imul eax, ebx, TORUS_SIDES + 1                      ;v0 of the first quad
    xor ecx, ecx
    .while ecx < TORUS_SIDES
      lea edx, [eax + TORUS_SIDES + 1]                  ;v1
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
BuildTorus endp


; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.BakeTextures
; Purpose:    Draw the brick color and normal map textures with vs_bake / ps_bake, then make
;             their mipmaps.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.BakeTextures, uses xbx xdi xsi
  local pDevice:POINTER, pContext:POINTER, pSource:POINTER, xSize:XWORD
  local pBlob:POINTER, pCode:POINTER, xCodeSize:XWORD
  local pBakeVS:POINTER, pBakePS:POINTER, dResult:DWORD
  local TD:D3D11_TEXTURE2D_DESC, VP:D3D11_VIEWPORT
  local pTex0:POINTER, pTex1:POINTER, pRTV[2]:POINTER

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  mov dResult, FALSE
  mov pBakeVS, NULL
  mov pBakePS, NULL
  mov pTex0, NULL
  mov pTex1, NULL
  mov pRTV[0], NULL
  mov pRTV[sizeof POINTER], NULL

  invoke DX_GetResource, $OfsCStr("SHADER"), addr xSize
  .if xax == NULL
    jmp @@Exit
  .endif
  mov pSource, xax

  OCall xbx::Direct3D11.CompileShader, pSource, xSize, $OfsCStrA("vs_bake"), \
                                       $OfsCStrA("vs_4_0"), addr pBlob
  .if FAILED(eax)
    jmp @@Exit
  .endif
  mov pCode, $ICall(pBlob::ID3D10Blob.GetBufferPointer)
  mov xCodeSize, $ICall(pBlob::ID3D10Blob.GetBufferSize)
  ICall pDevice::ID3D11Device.CreateVertexShader, pCode, xCodeSize, NULL, addr pBakeVS
  mov edi, eax
  ICall pBlob::ID3D10Blob.Release
  .if FAILED(edi)
    jmp @@Exit
  .endif

  OCall xbx::Direct3D11.CompileShader, pSource, xSize, $OfsCStrA("ps_bake"), \
                                       $OfsCStrA("ps_4_0"), addr pBlob
  .if FAILED(eax)
    jmp @@Exit
  .endif
  mov pCode, $ICall(pBlob::ID3D10Blob.GetBufferPointer)
  mov xCodeSize, $ICall(pBlob::ID3D10Blob.GetBufferSize)
  ICall pDevice::ID3D11Device.CreatePixelShader, pCode, xCodeSize, NULL, addr pBakePS
  mov edi, eax
  ICall pBlob::ID3D10Blob.Release
  .if FAILED(edi)
    jmp @@Exit
  .endif

  ;Two render targets with a full mip chain
  mov TD.Width_, TEX_SIZE
  mov TD.Height, TEX_SIZE
  mov TD.MipLevels, 0
  mov TD.ArraySize, 1
  mov TD.Format, DXGI_FORMAT_R8G8B8A8_UNORM
  mov TD.SampleDesc.Count, 1
  mov TD.SampleDesc.Quality, 0
  mov TD.Usage, D3D11_USAGE_DEFAULT
  mov TD.BindFlags, D3D11_BIND_RENDER_TARGET or D3D11_BIND_SHADER_RESOURCE
  mov TD.CPUAccessFlags, 0
  mov TD.MiscFlags, D3D11_RESOURCE_MISC_GENERATE_MIPS
  ICall pDevice::ID3D11Device.CreateTexture2D, addr TD, NULL, addr pTex0
  .if FAILED(eax)
    jmp @@Exit
  .endif
  ICall pDevice::ID3D11Device.CreateTexture2D, addr TD, NULL, addr pTex1
  .if FAILED(eax)
    jmp @@Exit
  .endif
  ICall pDevice::ID3D11Device.CreateRenderTargetView, pTex0, NULL, addr pRTV[0]
  .if FAILED(eax)
    jmp @@Exit
  .endif
  ICall pDevice::ID3D11Device.CreateRenderTargetView, pTex1, NULL, addr pRTV[sizeof POINTER]
  .if FAILED(eax)
    jmp @@Exit
  .endif
  ICall pDevice::ID3D11Device.CreateShaderResourceView, pTex0, NULL, addr [xsi].pDiffuseSRV
  .if FAILED(eax)
    jmp @@Exit
  .endif
  ICall pDevice::ID3D11Device.CreateShaderResourceView, pTex1, NULL, \
                                                        addr [xsi].pNormalSRV
  .if FAILED(eax)
    jmp @@Exit
  .endif

  ;Full screen triangle without vertex buffer. Clear binds the back buffer again.
  ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 2, addr pRTV, NULL
  mov VP.TopLeftX, 0
  mov VP.TopLeftY, 0
  m2m VP.Width_, $CReal4(512.0), eax
  m2m VP.Height, $CReal4(512.0), eax
  mov VP.MinDepth, 0
  m2m VP.MaxDepth, $CReal4(1.0), eax
  ICall pContext::ID3D11DeviceContext.RSSetViewports, 1, addr VP
  ICall pContext::ID3D11DeviceContext.RSSetState, NULL
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, NULL
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
  ICall pContext::ID3D11DeviceContext.VSSetShader, pBakeVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShader, pBakePS, NULL, 0
  ICall pContext::ID3D11DeviceContext.Draw, 3, 0
  ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 0, NULL, NULL
  ICall pContext::ID3D11DeviceContext.GenerateMips, [xsi].pDiffuseSRV
  ICall pContext::ID3D11DeviceContext.GenerateMips, [xsi].pNormalSRV
  mov dResult, TRUE

@@Exit:
  SAFE_RELEASE pRTV[0]
  SAFE_RELEASE pRTV[sizeof POINTER]
  SAFE_RELEASE pTex0                                    ;The views keep the textures
  SAFE_RELEASE pTex1
  SAFE_RELEASE pBakePS
  SAFE_RELEASE pBakeVS
  mov eax, dResult
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateScene
; Purpose:    Create the font, the camera, the torus, the shaders, the textures and the states.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xdi xsi
  local pDevice:POINTER, pSource:POINTER, xSize:XWORD, hDC:HDC
  local RD:D3D11_RASTERIZER_DESC, SD:D3D11_SAMPLER_DESC

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  mov eax, 3D4CCCCDh                                    ;0.05 dark background
  mov [xsi].r4ClearColor[0], eax
  mov [xsi].r4ClearColor[4], eax
  mov eax, 3D8F5C29h                                    ;0.07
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
  m2m [xdi].$Obj(D3D11Camera).r4ZNear, $CReal4(0.05), eax
  m2m [xdi].$Obj(D3D11Camera).r4ZFar, $CReal4(100.0), eax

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

  invoke BuildTorus
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, sizeof TorusVertices, \
                                      offset TorusVertices, D3D11_USAGE_IMMUTABLE, addr [xsi].pVB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_INDEX_BUFFER, sizeof TorusIndices, \
                                      offset TorusIndices, D3D11_USAGE_IMMUTABLE, addr [xsi].pIB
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

  OCall xsi.BakeTextures
  .if eax == FALSE
    ExitMethod
  .endif

  invoke MemZero, addr SD, sizeof SD
  mov SD.Filter, D3D11_FILTER_ANISOTROPIC
  mov SD.AddressU, D3D11_TEXTURE_ADDRESS_WRAP
  mov SD.AddressV, D3D11_TEXTURE_ADDRESS_WRAP
  mov SD.AddressW, D3D11_TEXTURE_ADDRESS_WRAP
  mov SD.MaxAnisotropy, 8
  mov SD.ComparisonFunc, D3D11_COMPARISON_NEVER
  m2m SD.MaxLOD, $CReal4(3.402823466e+38), eax
  ICall pDevice::ID3D11Device.CreateSamplerState, addr SD, addr [xsi].pSampler
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  invoke MemZero, addr RD, sizeof RD
  mov RD.FillMode, D3D11_FILL_SOLID
  mov RD.CullMode, D3D11_CULL_BACK
  mov RD.DepthClipEnable, TRUE
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRSSolid
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  mov RD.FillMode, D3D11_FILL_WIREFRAME
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRSWire
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DrawTorus
; Purpose:    Update the constant buffer and draw the torus.
; Arguments:  Arg1: -> World matrix.
;             Arg2: TRUE to draw it emissive (the light).
; Return:     Nothing.

Method Application.DrawTorus, uses xbx xsi, pWorld:PDXMATRIX, bEmissive:DWORD
  local pContext:POINTER

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  invoke MemClone, addr [xsi].Constants.mWorld, pWorld, sizeof DXMATRIX
  xor eax, eax
  .if bEmissive != FALSE
    mov eax, 3F800000h                                  ;1.0
  .endif
  mov [xsi].Constants.vParams.z, eax
  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCB, 0, NULL, \
                                                         addr [xsi].Constants, 0, 0
  ICall pContext::ID3D11DeviceContext.DrawIndexed, TORUS_INDICES, 0, 0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Move
; Purpose:    Move the light and place the orbit camera.
; Arguments:  Arg1: Time since the last frame in seconds.
; Return:     Nothing.

Method Application.Move, uses xbx xsi, r4Delta:REAL4
  local vEye:DXVECTOR3, r4SinY:REAL4, r4CosY:REAL4, r4SinP:REAL4, r4CosP:REAL4

  SetObject xsi
  ;Light: circle of radius 1.9 around the y axis, going up and down
  ;x = 1.9 cos(0.8 t), y = 0.9 sin(1.3 t), z = 1.9 sin(0.8 t)
  fld [xsi].r4Time
  fmul $CReal4(0.8)
  fsincos
  fmul $CReal4(1.9)
  fstp [xsi].vLight.x
  fmul $CReal4(1.9)
  fstp [xsi].vLight.z
  fld [xsi].r4Time
  fmul $CReal4(1.3)
  fsin
  fmul $CReal4(0.9)
  fstp [xsi].vLight.y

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
  .elseif ax == IDM_VIEW_WIREFRAME
    OCall xsi.Toggle, IDM_VIEW_WIREFRAME, addr [xsi].bWireframe
  .elseif ax == IDM_VIEW_NORMALMAP
    OCall xsi.Toggle, IDM_VIEW_NORMALMAP, addr [xsi].bNormalMap
  .elseif ax == IDM_VIEW_SPECULAR
    OCall xsi.Toggle, IDM_VIEW_SPECULAR, addr [xsi].bSpecular
  .elseif ax == IDM_VIEW_PAUSE
    OCall xsi.Toggle, IDM_VIEW_PAUSE, addr [xsi].bPaused
  .else
    ACall xsi.OnCommand, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnKeyDown
; Purpose:    Event procedure for WM_KEYDOWN: F2 to F5 are the View menu items.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method Application.OnKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  .if eax == VK_F2
    mov eax, IDM_VIEW_WIREFRAME
  .elseif eax == VK_F3
    mov eax, IDM_VIEW_NORMALMAP
  .elseif eax == VK_F4
    mov eax, IDM_VIEW_SPECULAR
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
    maxss xmm1, $CReal4(-1.5)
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
  maxss xmm0, $CReal4(1.6)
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
  SAFE_RELEASE_AND_NULLIFY [xsi].pRSWire
  SAFE_RELEASE_AND_NULLIFY [xsi].pRSSolid
  SAFE_RELEASE_AND_NULLIFY [xsi].pSampler
  SAFE_RELEASE_AND_NULLIFY [xsi].pNormalSRV
  SAFE_RELEASE_AND_NULLIFY [xsi].pDiffuseSRV
  SAFE_RELEASE_AND_NULLIFY [xsi].pCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pIB
  SAFE_RELEASE_AND_NULLIFY [xsi].pVB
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
; Purpose:    Draw the tilted, slowly turning torus, the light and the text.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xdi xsi
  local pContext:POINTER, mWorld:DXMATRIX, mPart:DXMATRIX, r4Angle:REAL4
  local dStride:DWORD, dOffset:DWORD

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  mov xdi, [xsi].pCamera

  ;Constants shared by both draw calls
  invoke MemClone, addr [xsi].Constants.mViewProj, addr [xdi].$Obj(D3D11Camera).mViewProj, \
                   sizeof DXMATRIX
  m2m [xsi].Constants.vLightPos.x, [xsi].vLight.x, eax
  m2m [xsi].Constants.vLightPos.y, [xsi].vLight.y, eax
  m2m [xsi].Constants.vLightPos.z, [xsi].vLight.z, eax
  m2m [xsi].Constants.vEyePos.x, [xdi].$Obj(D3D11Camera).vPosition.x, eax
  m2m [xsi].Constants.vEyePos.y, [xdi].$Obj(D3D11Camera).vPosition.y, eax
  m2m [xsi].Constants.vEyePos.z, [xdi].$Obj(D3D11Camera).vPosition.z, eax
  xor eax, eax
  .if [xsi].bNormalMap != FALSE
    mov eax, 3F800000h
  .endif
  mov [xsi].Constants.vParams.x, eax
  xor eax, eax
  .if [xsi].bSpecular != FALSE
    mov eax, 3F800000h
  .endif
  mov [xsi].Constants.vParams.y, eax
  m2m [xsi].Constants.vParams.w, $CReal4(48.0), eax     ;Shininess

  mov dStride, sizeof VERTEX
  mov dOffset, 0
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLayout
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
  ICall pContext::ID3D11DeviceContext.IASetVertexBuffers, 0, 1, addr [xsi].pVB, addr dStride, \
                                                          addr dOffset
  ICall pContext::ID3D11DeviceContext.IASetIndexBuffer, [xsi].pIB, DXGI_FORMAT_R16_UINT, 0
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 2, addr [xsi].pDiffuseSRV
  ICall pContext::ID3D11DeviceContext.PSSetSamplers, 0, 1, addr [xsi].pSampler
  .if [xsi].bWireframe != FALSE
    ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRSWire
  .else
    ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRSSolid
  .endif

  ;Torus: tilted by 0.6 rad around x (to the camera), turning slowly around y
  fld [xsi].r4Time
  fmul $CReal4(0.25)
  fstp r4Angle
  invoke DXM_MatrixRotationY, addr mWorld, r4Angle
  invoke DXM_MatrixRotationX, addr mPart, $CReal4(-0.6)
  invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr mPart
  OCall xsi.DrawTorus, addr mWorld, FALSE

  ;Light: a small torus at the light position
  invoke DXM_MatrixScaling, addr mWorld, $CReal4(0.06), $CReal4(0.06), $CReal4(0.06)
  invoke DXM_MatrixRotationX, addr mPart, $CReal4(1.5707963)
  invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr mPart
  invoke DXM_MatrixTranslation, addr mPart, [xsi].vLight.x, [xsi].vLight.y, [xsi].vLight.z
  invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr mPart
  OCall xsi.DrawTorus, addr mWorld, TRUE

  OCall xsi.RenderText
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.RenderText
; Purpose:    Draw the frame rate, the switches and the help.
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
  .if [xsi].bNormalMap != FALSE
    mov xdi, $OfsCStr("F3: Normal map ON")
  .else
    mov xdi, $OfsCStr("F3: Normal map OFF")
  .endif
  OCall xbx::D3D11Font.DrawAt, 4, sdY, xdi, TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  .if [xsi].bSpecular != FALSE
    mov xdi, $OfsCStr("F4: Specular ON")
  .else
    mov xdi, $OfsCStr("F4: Specular OFF")
  .endif
  OCall xbx::D3D11Font.DrawAt, 4, sdY, xdi, TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("F2: Wireframe   F5: Pause"), TEXT_COLOR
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
