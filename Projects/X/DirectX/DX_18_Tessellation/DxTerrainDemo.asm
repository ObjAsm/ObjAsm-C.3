; ==================================================================================================
; Title:      DxTerrainDemo.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 18: tessellated terrain with level of detail.
; Notes:      Version 2.0.0, December 2026
;               - New demo, not part of the ObjAsm32 DirectX samples. Needs feature level 11_0.
;               - At startup a pixel shader draws a 1024 x 1024 height map (fractal noise: hills,
;                 ridged mountains, an island in the sea). A copy is read back to the CPU, so the
;                 camera can keep its height above the ground.
;               - The terrain is a grid of only 32 x 32 patches with 4 control points each. The
;                 hull shader drops the patches outside the view frustum and sets the
;                 tessellation factor of each edge from its length and its distance to the eye
;                 (1 to 64, fractional even). The domain shader places the new vertices on the
;                 height map. A shared edge gets the same factor in both patches, so there are
;                 no cracks.
;               - A pipeline statistics query counts the triangles that reach the rasterizer.
;               - The camera flies around the island. F2 wireframe, F3 colors by level of detail,
;                 F4 distance LOD on/off (off: factor 64 everywhere), F5 pause, + and - change
;                 the detail. Mouse drag turns the view, the wheel changes the flight height.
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

include DxTerrainDemo_Shared.inc                        ;Application information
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
  Pos       DXVECTOR3   <>                              ;Patch corner, y = 0
VERTEX ends

;Constant buffer, see DxTerrainDemo.hlsl
SCENE_CONSTANTS struct
  mViewProj       DXMATRIX    <>
  vEyePos         DXVECTOR4   <>
  vLightDir       DXVECTOR4   <>                        ;Direction to the light
  Frustum         DXPLANE     6 dup(<>)                 ;Normals point inwards
  vParams         DXVECTOR4   <>                        ;Height scale, detail, LOD colors, LOD on
  vParams2        DXVECTOR4   <>                        ;Sea level, max. factor, size, time
SCENE_CONSTANTS ends

TERRAIN_SIZE    equ   256                               ;World units, centered at the origin
PATCHES         equ   32                                ;Per side
PATCH_SIZE      equ   TERRAIN_SIZE/PATCHES
GRID_VERTICES   equ   (PATCHES + 1)*(PATCHES + 1)
GRID_INDICES    equ   PATCHES*PATCHES*4
HEIGHT_TEXELS   equ   1024                              ;Height map
QUERIES         equ   3                                 ;Read 2 frames later, without waiting

TEXT_COLOR      equ   0FFFFFFFFh

.const
szPosition  CHRA  "POSITION", 0
InputLayout D3D11_INPUT_ELEMENT_DESC \
              {offset szPosition, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, VERTEX.Pos, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}

vLight      DXVECTOR4   {0.6597, 0.5937, 0.4617, 0.0}   ;Direction to the sun, normalized
vUpDir      DXVECTOR3   {0.0, 1.0, 0.0}

r4HeightScale   REAL4   30.0                            ;Height map value 1.0 in world units
r4SeaLevel      REAL4   4.5
r4MaxFactor     REAL4   64.0
r4FlightRadius  REAL4   62.0

.data
Setup       D3D11_SETUP   {}                            ;Current settings

.data?
GridVertices    VERTEX    GRID_VERTICES dup(<>)
GridIndices     WORD      GRID_INDICES dup(?)
HeightData      REAL4     HEIGHT_TEXELS*HEIGHT_TEXELS dup(?)  ;CPU copy of the height map


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Tessellated terrain demo with a flying camera.

Object Application,, D3D11App
  RedefineMethod    CreateScene
  RedefineMethod    Move,           REAL4
  RedefineMethod    ReleaseScene
  RedefineMethod    Render
  RedefineMethod    ResizeScene
  VirtualMethod     CreateHeightMap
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
  DefineVariable    pHS,            POINTER,    NULL    ;ID3D11HullShader
  DefineVariable    pDS,            POINTER,    NULL    ;ID3D11DomainShader
  DefineVariable    pVB,            POINTER,    NULL    ;ID3D11Buffer
  DefineVariable    pIB,            POINTER,    NULL
  DefineVariable    pCB,            POINTER,    NULL    ;SCENE_CONSTANTS
  DefineVariable    pSampler,       POINTER,    NULL    ;ID3D11SamplerState
  DefineVariable    pRSWire,        POINTER,    NULL    ;ID3D11RasterizerState
  DefineVariable    pQueries,       POINTER,    QUERIES dup(NULL)   ;ID3D11Query
  DefineVariable    HeightMap,      RENDER_TARGET, {}   ;R32_FLOAT
  DefineVariable    Scene,          SCENE_CONSTANTS, {}
  DefineVariable    dLineHeight,    DWORD,      20
  DefineVariable    dFrame,         DWORD,      0       ;Frame counter
  DefineVariable    dPending,       DWORD,      0       ;Bit i: query i waits for GetData
  DefineVariable    dTriangles,     DWORD,      0
  DefineVariable    bWireframe,     DWORD,      FALSE
  DefineVariable    bLodColors,     DWORD,      FALSE
  DefineVariable    bLod,           DWORD,      TRUE
  DefineVariable    bDragging,      DWORD,      FALSE
  DefineVariable    sdLastX,        SDWORD,     0
  DefineVariable    sdLastY,        SDWORD,     0
  DefineVariable    r4Detail,       REAL4,      80.0    ;Tessellation factor * distance / length
  DefineVariable    r4LookYaw,      REAL4,      0.0     ;View turned from the flight direction
  DefineVariable    r4LookPitch,    REAL4,      -0.25
  DefineVariable    r4Clearance,    REAL4,      14.0    ;Flight height above the ground
  DefineVariable    r4Altitude,     REAL4,      0.0     ;Smoothed, 0 = not set
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  BuildGrid
; Purpose:    Fill GridVertices with the patch corners and GridIndices with 4 corners per patch:
;             0 = (i, j), 1 = (i + 1, j), 2 = (i, j + 1), 3 = (i + 1, j + 1). i goes along x,
;             j along z. All coordinates are whole numbers.
; Arguments:  None.
; Return:     Nothing.

BuildGrid proc uses xbx xdi
  lea xdi, GridVertices
  xor ebx, ebx                                          ;j
  .while ebx <= PATCHES
    xor ecx, ecx                                        ;i
    .while ecx <= PATCHES
      imul eax, ecx, PATCH_SIZE
      sub eax, TERRAIN_SIZE/2
      cvtsi2ss xmm0, eax
      movss [xdi].VERTEX.Pos.x, xmm0
      mov [xdi].VERTEX.Pos.y, 0
      imul eax, ebx, PATCH_SIZE
      sub eax, TERRAIN_SIZE/2
      cvtsi2ss xmm0, eax
      movss [xdi].VERTEX.Pos.z, xmm0
      add xdi, sizeof VERTEX
      inc ecx
    .endw
    inc ebx
  .endw

  lea xdi, GridIndices
  xor ebx, ebx
  .while ebx < PATCHES
    imul eax, ebx, PATCHES + 1                          ;Corner 0 of the first patch in the row
    xor ecx, ecx
    .while ecx < PATCHES
      mov [xdi], ax
      inc eax
      mov [xdi + 2], ax
      lea edx, [eax + PATCHES]
      mov [xdi + 4], dx
      inc edx
      mov [xdi + 6], dx
      add xdi, 8
      inc ecx
    .endw
    inc ebx
  .endw
  ret
BuildGrid endp

; --------------------------------------------------------------------------------------------------
; Procedure:  HeightAt
; Purpose:    Read the terrain height (or the sea level) from the CPU copy of the height map.
; Arguments:  Arg1: x in world units.
;             Arg2: z in world units.
; Return:     xmm0 = Height in world units.

HeightAt proc r4X:REAL4, r4Z:REAL4
  movss xmm0, r4X
  mulss xmm0, $CReal4(4.0)                              ;HEIGHT_TEXELS / TERRAIN_SIZE
  addss xmm0, $CReal4(512.0)
  cvttss2si eax, xmm0
  movss xmm0, r4Z
  mulss xmm0, $CReal4(4.0)
  addss xmm0, $CReal4(512.0)
  cvttss2si ecx, xmm0
  .if SDWORD ptr eax < 0
    xor eax, eax
  .elseif eax >= HEIGHT_TEXELS
    mov eax, HEIGHT_TEXELS - 1
  .endif
  .if SDWORD ptr ecx < 0
    xor ecx, ecx
  .elseif ecx >= HEIGHT_TEXELS
    mov ecx, HEIGHT_TEXELS - 1
  .endif
  shl ecx, 10                                           ;* HEIGHT_TEXELS
  add eax, ecx
  lea xdx, HeightData
  movss xmm0, REAL4 ptr [xdx + xax*4]
  mulss xmm0, r4HeightScale
  maxss xmm0, r4SeaLevel
  ret
HeightAt endp


; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateHeightMap
; Purpose:    Draw the height map with ps_height and copy it to HeightData.
; Arguments:  None.
; Return:     eax = HRESULT.

Method Application.CreateHeightMap, uses xbx xdi xsi
  local pDevice:POINTER, pContext:POINTER, pSource:POINTER, xSize:XWORD
  local pVSQuad:POINTER, pPSHeight:POINTER, pStaging:POINTER, hResult:DWORD, dRow:DWORD
  local TD:D3D11_TEXTURE2D_DESC, MS:D3D11_MAPPED_SUBRESOURCE

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  mov pVSQuad, NULL
  mov pPSHeight, NULL
  mov pStaging, NULL

  invoke RT_Create, pDevice, addr [xsi].HeightMap, HEIGHT_TEXELS, HEIGHT_TEXELS, \
                    DXGI_FORMAT_R32_FLOAT
  mov hResult, eax
  .if FAILED(eax)
    jmp @@Exit
  .endif
  invoke DX_GetResource, $OfsCStr("SHADER"), addr xSize
  mov pSource, xax
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("vs_quad"), $OfsCStrA("vs_4_0"), \
                          addr pVSQuad
  mov hResult, eax
  .if FAILED(eax)
    jmp @@Exit
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ps_height"), $OfsCStrA("ps_4_0"), \
                          addr pPSHeight
  mov hResult, eax
  .if FAILED(eax)
    jmp @@Exit
  .endif

  ;Full screen triangle into the height map
  ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 1, addr [xsi].HeightMap.pRTV, NULL
  ICall pContext::ID3D11DeviceContext.RSSetViewports, 1, addr [xsi].HeightMap.Viewport
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, NULL
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
  ICall pContext::ID3D11DeviceContext.VSSetShader, pVSQuad, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShader, pPSHeight, NULL, 0
  ICall pContext::ID3D11DeviceContext.Draw, 3, 0
  ICall pContext::ID3D11DeviceContext.OMSetRenderTargets, 0, NULL, NULL

  ;CPU copy through a staging texture
  invoke MemZero, addr TD, sizeof TD
  mov TD.Width_, HEIGHT_TEXELS
  mov TD.Height, HEIGHT_TEXELS
  mov TD.MipLevels, 1
  mov TD.ArraySize, 1
  mov TD.Format, DXGI_FORMAT_R32_FLOAT
  mov TD.SampleDesc.Count, 1
  mov TD.Usage, D3D11_USAGE_STAGING
  mov TD.CPUAccessFlags, D3D11_CPU_ACCESS_READ
  ICall pDevice::ID3D11Device.CreateTexture2D, addr TD, NULL, addr pStaging
  mov hResult, eax
  .if FAILED(eax)
    jmp @@Exit
  .endif
  ICall pContext::ID3D11DeviceContext.CopyResource, pStaging, [xsi].HeightMap.pTexture
  ICall pContext::ID3D11DeviceContext.Map, pStaging, 0, D3D11_MAP_READ, 0, addr MS
  mov hResult, eax
  .if SUCCEEDED(eax)
    mov xsi, MS.pData
    lea xdi, HeightData
    mov dRow, 0
    .while dRow < HEIGHT_TEXELS
      invoke MemClone, xdi, xsi, HEIGHT_TEXELS*sizeof REAL4
      add xdi, HEIGHT_TEXELS*sizeof REAL4
      mov eax, MS.RowPitch
      add xsi, xax
      inc dRow
    .endw
    ICall pContext::ID3D11DeviceContext.Unmap, pStaging, 0
  .endif

@@Exit:
  SAFE_RELEASE pStaging
  SAFE_RELEASE pPSHeight
  SAFE_RELEASE pVSQuad
  mov eax, hResult
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateScene
; Purpose:    Create the font, the camera, the height map, the grid, the shaders and the states.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xdi xsi
  local pDevice:POINTER, pSource:POINTER, xSize:XWORD, hDC:HDC, dQuery:DWORD
  local SD:D3D11_SAMPLER_DESC, RD:D3D11_RASTERIZER_DESC, QD:D3D11_QUERY_DESC

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  .if [xbx].$Obj(Direct3D11).Setup.dFeatureLevel < D3D_FEATURE_LEVEL_11_0
    invoke MessageBox, [xsi].hWnd, $OfsCStr("Tessellation needs a Direct3D feature level 11_0 device."), \
                       offset szAppTitle, MB_OK or MB_ICONERROR
    xor eax, eax
    ExitMethod
  .endif
  mov eax, 3F430A3Dh                                    ;Sky = fog color after the gamma
  mov [xsi].r4ClearColor[0], eax                        ;0.762, 0.850, 0.953
  mov eax, 3F59999Ah
  mov [xsi].r4ClearColor[4], eax
  mov eax, 3F73F7CFh
  mov [xsi].r4ClearColor[8], eax
  mov [xsi].dFrame, 0
  mov [xsi].dPending, 0
  mov [xsi].dTriangles, 0
  mov [xsi].r4Altitude, 0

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
  m2m [xdi].$Obj(D3D11Camera).r4FOV, $CReal4(0.9), eax
  m2m [xdi].$Obj(D3D11Camera).r4ZNear, $CReal4(0.5), eax
  m2m [xdi].$Obj(D3D11Camera).r4ZFar, $CReal4(500.0), eax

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
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("hs_main"), $OfsCStrA("hs_5_0"), \
                          addr [xsi].pHS
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_CreateShader, xbx, pSource, xSize, $OfsCStrA("ds_main"), $OfsCStrA("ds_5_0"), \
                          addr [xsi].pDS
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  OCall xsi.CreateHeightMap
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  ;Grid of patches
  invoke BuildGrid
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, sizeof GridVertices, \
                                      offset GridVertices, D3D11_USAGE_IMMUTABLE, addr [xsi].pVB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_INDEX_BUFFER, sizeof GridIndices, \
                                      offset GridIndices, D3D11_USAGE_IMMUTABLE, addr [xsi].pIB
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

  invoke MemZero, addr RD, sizeof RD
  mov RD.FillMode, D3D11_FILL_WIREFRAME
  mov RD.CullMode, D3D11_CULL_BACK
  mov RD.DepthClipEnable, TRUE
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRSWire
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  ;Triangle counter
  mov QD.Query, D3D11_QUERY_PIPELINE_STATISTICS
  mov QD.MiscFlags, 0
  lea xdi, [xsi].pQueries
  mov dQuery, 0
  .while dQuery < QUERIES
    ICall pDevice::ID3D11Device.CreateQuery, addr QD, xdi
    .if FAILED(eax)
      xor eax, eax
      ExitMethod
    .endif
    add xdi, sizeof POINTER
    inc dQuery
  .endw

  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Move
; Purpose:    Fly the camera around the island, above the ground.
; Arguments:  Arg1: Time since the last frame in seconds.
; Return:     Nothing.

Method Application.Move, uses xbx xsi, r4Delta:REAL4
  local vEye:DXVECTOR3, vAt:DXVECTOR3, r4Angle:REAL4, r4SinA:REAL4, r4CosA:REAL4
  local r4AheadX:REAL4, r4AheadZ:REAL4, r4Ground:REAL4, r4SinP:REAL4, r4CosP:REAL4

  SetObject xsi
  ;Position on a circle: (R cos a, R sin a), flight direction (-sin a, cos a)
  fld [xsi].r4Time
  fmul $CReal4(0.045)
  fstp r4Angle
  invoke DXM_SinCos, r4Angle, addr r4SinA, addr r4CosA
  movss xmm0, r4CosA
  mulss xmm0, r4FlightRadius
  movss vEye.x, xmm0
  movss xmm1, r4SinA
  mulss xmm1, $CReal4(-25.0)                            ;25 units ahead
  addss xmm1, xmm0
  movss r4AheadX, xmm1
  movss xmm0, r4SinA
  mulss xmm0, r4FlightRadius
  movss vEye.z, xmm0
  movss xmm1, r4CosA
  mulss xmm1, $CReal4(25.0)
  addss xmm1, xmm0
  movss r4AheadZ, xmm1

  ;Height: above the ground here and ahead, smoothed
  invoke HeightAt, vEye.x, vEye.z
  movss r4Ground, xmm0
  invoke HeightAt, r4AheadX, r4AheadZ
  maxss xmm0, r4Ground
  addss xmm0, [xsi].r4Clearance
  .if [xsi].r4Altitude == 0
    movss [xsi].r4Altitude, xmm0
  .else
    subss xmm0, [xsi].r4Altitude
    movss xmm1, r4Delta
    mulss xmm1, $CReal4(1.5)
    minss xmm1, $CReal4(1.0)
    mulss xmm0, xmm1
    addss xmm0, [xsi].r4Altitude
    movss [xsi].r4Altitude, xmm0
  .endif
  m2m vEye.y, [xsi].r4Altitude, eax

  ;View direction: heading a + Pi/2 + yaw, pitch
  movss xmm0, r4Angle
  addss xmm0, $CReal4(1.5707963)
  addss xmm0, [xsi].r4LookYaw
  movss r4Angle, xmm0
  invoke DXM_SinCos, r4Angle, addr r4SinA, addr r4CosA
  invoke DXM_SinCos, [xsi].r4LookPitch, addr r4SinP, addr r4CosP
  movss xmm0, r4CosA
  mulss xmm0, r4CosP
  addss xmm0, vEye.x
  movss vAt.x, xmm0
  movss xmm0, r4SinP
  addss xmm0, vEye.y
  movss vAt.y, xmm0
  movss xmm0, r4SinA
  mulss xmm0, r4CosP
  addss xmm0, vEye.z
  movss vAt.z, xmm0
  mov xbx, [xsi].pCamera
  OCall xbx::D3D11Camera.LookAtPoint, addr vEye, addr vAt, offset vUpDir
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
  .elseif ax == IDM_VIEW_LODCOLORS
    OCall xsi.Toggle, IDM_VIEW_LODCOLORS, addr [xsi].bLodColors
  .elseif ax == IDM_VIEW_LOD
    OCall xsi.Toggle, IDM_VIEW_LOD, addr [xsi].bLod
  .elseif ax == IDM_VIEW_PAUSE
    OCall xsi.Toggle, IDM_VIEW_PAUSE, addr [xsi].bPaused
  .elseif ax == IDM_VIEW_MORE
    movss xmm0, [xsi].r4Detail
    mulss xmm0, $CReal4(1.25)
    minss xmm0, $CReal4(640.0)
    movss [xsi].r4Detail, xmm0
    xor eax, eax
  .elseif ax == IDM_VIEW_LESS
    movss xmm0, [xsi].r4Detail
    mulss xmm0, $CReal4(0.8)
    maxss xmm0, $CReal4(5.0)
    movss [xsi].r4Detail, xmm0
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
    mov eax, IDM_VIEW_WIREFRAME
  .elseif eax == VK_F3
    mov eax, IDM_VIEW_LODCOLORS
  .elseif eax == VK_F4
    mov eax, IDM_VIEW_LOD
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
; Purpose:    Drag to turn the view, wheel to change the flight height.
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
    mulss xmm0, $CReal4(0.005)                          ;Radians per pixel
    movss xmm1, [xsi].r4LookYaw
    subss xmm1, xmm0
    movss [xsi].r4LookYaw, xmm1
    mov eax, edx
    sub eax, [xsi].sdLastY
    mov [xsi].sdLastY, edx
    cvtsi2ss xmm0, eax
    mulss xmm0, $CReal4(0.005)
    movss xmm1, [xsi].r4LookPitch
    subss xmm1, xmm0
    maxss xmm1, $CReal4(-1.4)
    minss xmm1, $CReal4(0.6)
    movss [xsi].r4LookPitch, xmm1
  .endif
  ACall xsi.OnMouseMove, wParam, lParam
MethodEnd

Method Application.OnMouseWheel, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  shr eax, 16
  movss xmm0, [xsi].r4Clearance
  .if SWORD ptr ax > 0
    mulss xmm0, $CReal4(0.85)
  .else
    mulss xmm0, $CReal4(1.1764706)
  .endif
  maxss xmm0, $CReal4(3.0)
  minss xmm0, $CReal4(120.0)
  movss [xsi].r4Clearance, xmm0
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ReleaseScene
; Purpose:    Release the scene resources.
; Arguments:  None.
; Return:     Nothing.

Method Application.ReleaseScene, uses xbx xdi xsi
  SetObject xsi
  lea xdi, [xsi].pQueries
  xor ebx, ebx
  .while ebx < QUERIES
    SAFE_RELEASE_AND_NULLIFY POINTER ptr [xdi]
    add xdi, sizeof POINTER
    inc ebx
  .endw
  invoke RT_Release, addr [xsi].HeightMap
  SAFE_RELEASE_AND_NULLIFY [xsi].pRSWire
  SAFE_RELEASE_AND_NULLIFY [xsi].pSampler
  SAFE_RELEASE_AND_NULLIFY [xsi].pCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pIB
  SAFE_RELEASE_AND_NULLIFY [xsi].pVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pDS
  SAFE_RELEASE_AND_NULLIFY [xsi].pHS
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
; Purpose:    Draw the terrain, count its triangles and draw the text.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xdi xsi
  local pContext:POINTER, dStride:DWORD, dOffset:DWORD, pQuery:POINTER
  local Stats:D3D11_QUERY_DATA_PIPELINE_STATISTICS

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  mov xdi, [xsi].pCamera

  ;Constants
  invoke MemClone, addr [xsi].Scene.mViewProj, addr [xdi].$Obj(D3D11Camera).mViewProj, \
                   sizeof DXMATRIX
  invoke MemClone, addr [xsi].Scene.Frustum, addr [xdi].$Obj(D3D11Camera).Planes, \
                   6*sizeof DXPLANE
  m2m [xsi].Scene.vEyePos.x, [xdi].$Obj(D3D11Camera).vPosition.x, eax
  m2m [xsi].Scene.vEyePos.y, [xdi].$Obj(D3D11Camera).vPosition.y, eax
  m2m [xsi].Scene.vEyePos.z, [xdi].$Obj(D3D11Camera).vPosition.z, eax
  invoke MemClone, addr [xsi].Scene.vLightDir, offset vLight, sizeof DXVECTOR4
  m2m [xsi].Scene.vParams.x, r4HeightScale, eax
  m2m [xsi].Scene.vParams.y, [xsi].r4Detail, eax
  cvtsi2ss xmm0, [xsi].bLodColors
  movss [xsi].Scene.vParams.z, xmm0
  cvtsi2ss xmm0, [xsi].bLod
  movss [xsi].Scene.vParams.w, xmm0
  m2m [xsi].Scene.vParams2.x, r4SeaLevel, eax
  m2m [xsi].Scene.vParams2.y, r4MaxFactor, eax
  m2m [xsi].Scene.vParams2.z, $CReal4(256.0), eax       ;TERRAIN_SIZE
  m2m [xsi].Scene.vParams2.w, [xsi].r4Time, eax
  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCB, 0, NULL, \
                                                         addr [xsi].Scene, 0, 0

  ;All four stages read the constants, three the height map
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.HSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.DSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.PSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.VSSetShaderResources, 0, 1, addr [xsi].HeightMap.pSRV
  ICall pContext::ID3D11DeviceContext.DSSetShaderResources, 0, 1, addr [xsi].HeightMap.pSRV
  ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 1, addr [xsi].HeightMap.pSRV
  ICall pContext::ID3D11DeviceContext.VSSetSamplers, 0, 1, addr [xsi].pSampler
  ICall pContext::ID3D11DeviceContext.DSSetSamplers, 0, 1, addr [xsi].pSampler
  ICall pContext::ID3D11DeviceContext.PSSetSamplers, 0, 1, addr [xsi].pSampler

  ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLayout
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, \
                                      D3D11_PRIMITIVE_TOPOLOGY_4_CONTROL_POINT_PATCHLIST
  mov dStride, sizeof VERTEX
  mov dOffset, 0
  ICall pContext::ID3D11DeviceContext.IASetVertexBuffers, 0, 1, addr [xsi].pVB, addr dStride, \
                                                          addr dOffset
  ICall pContext::ID3D11DeviceContext.IASetIndexBuffer, [xsi].pIB, DXGI_FORMAT_R16_UINT, 0
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.HSSetShader, [xsi].pHS, NULL, 0
  ICall pContext::ID3D11DeviceContext.DSSetShader, [xsi].pDS, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
  .if [xsi].bWireframe != FALSE
    ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRSWire
  .endif

  ;Read the finished statistics queries of the last frames without waiting
  lea xdi, [xsi].pQueries
  xor ebx, ebx
  .while ebx < QUERIES
    bt [xsi].dPending, ebx
    .if CARRY?
      ICall pContext::ID3D11DeviceContext.GetData, POINTER ptr [xdi], addr Stats, sizeof Stats, \
                                                   D3D11_ASYNC_GETDATA_DONOTFLUSH
      .if eax == S_OK
        m2m [xsi].dTriangles, DWORD ptr Stats.CInvocations, eax
        btr [xsi].dPending, ebx
      .endif
    .endif
    add xdi, sizeof POINTER
    inc ebx
  .endw

  ;Draw inside the next query of the ring, or without one if all are still busy
  mov eax, [xsi].dFrame
  inc [xsi].dFrame
  xor edx, edx
  mov ecx, QUERIES
  div ecx
  mov ebx, edx
  bt [xsi].dPending, ebx
  .if CARRY?
    ICall pContext::ID3D11DeviceContext.DrawIndexed, GRID_INDICES, 0, 0
  .else
    mov xax, [xsi].pQueries[xbx*sizeof POINTER]
    mov pQuery, xax
    ICall pContext::ID3D11DeviceContext.Begin, pQuery
    ICall pContext::ID3D11DeviceContext.DrawIndexed, GRID_INDICES, 0, 0
    ICall pContext::ID3D11DeviceContext.End, pQuery
    bts [xsi].dPending, ebx
  .endif

  ;The font uses neither tessellation nor a rasterizer state
  ICall pContext::ID3D11DeviceContext.HSSetShader, NULL, NULL, 0
  ICall pContext::ID3D11DeviceContext.DSSetShader, NULL, NULL, 0
  ICall pContext::ID3D11DeviceContext.RSSetState, NULL
  OCall xsi.RenderText
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.RenderText
; Purpose:    Draw the frame rate, the triangle count, the settings and the help.
; Arguments:  None.
; Return:     Nothing.

Method Application.RenderText, uses xbx xdi xsi
  local cBuffer[128]:CHR, sdY:SDWORD, dDetail:DWORD

  SetObject xsi
  mov xbx, [xsi].pFont
  OCall xbx::D3D11Font.BeginText
  mov sdY, 4
  invoke wsprintf, addr cBuffer, $OfsCStr("FPS: %u"), [xsi].dFps
  OCall xbx::D3D11Font.DrawAt, 4, sdY, addr cBuffer, TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  cvtss2si eax, [xsi].r4Detail
  mov dDetail, eax
  invoke wsprintf, addr cBuffer, $OfsCStr("Triangles: %u   Detail: %u (+/-)"), \
                   [xsi].dTriangles, dDetail
  OCall xbx::D3D11Font.DrawAt, 4, sdY, addr cBuffer, TEXT_COLOR

  mov eax, [xsi].dLineHeight
  add sdY, eax
  .if [xsi].bLod != FALSE
    mov xdi, $OfsCStr("F4: Distance LOD ON")
  .else
    mov xdi, $OfsCStr("F4: Distance LOD OFF (factor 64)")
  .endif
  OCall xbx::D3D11Font.DrawAt, 4, sdY, xdi, TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("F2: Wireframe   F3: LOD colors   F5: Pause"), \
                              TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("Drag: Look   Wheel: Height   Esc: Quit"), \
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
