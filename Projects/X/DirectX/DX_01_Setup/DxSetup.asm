; ==================================================================================================
; Title:      DxSetup.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 01: setup dialog and a rotating triangle.
; Notes:      Version 2.0.0, December 2026
;               - Direct3D 11 rewrite of the ObjAsm32 DX_01_Setup demo (November 2004, D3D9).
;               - The setup dialog (DialogDX11Setup) comes first. The settings of ..\DxSetup.dxs
;                 are preselected if the file exists. With OK, they are saved there for the other
;                 demos and the triangle is shown with them.
;               - The fixed function pipeline of D3D9 is replaced by a small vertex and pixel
;                 shader (DxSetup.hlsl, resource SHADER, compiled at runtime) and D3DX by DXMath.
;               - The application frame (window, menu, timing, resizing) is ..\Common\D3D11App.inc.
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

include DxSetup_Shared.inc                              ;Application information
%CStr szAppTitle, "&APP_TITLE"
CStr szSetupFile, "..\DxSetup.dxs"                     ;Shared by all demos

D3DAPP_WIDTH    equ   500
D3DAPP_HEIGHT   equ   350

include ..\Common\DialogDX11Setup.inc
include ..\Common\Direct3D11.inc
include ..\Common\D3D11App.inc


VERTEX struct
  Pos       DXVECTOR3   <>
  dColor    DWORD       ?                               ;R8G8B8A8_UNORM: 0AABBGGRRh
VERTEX ends

.const
VertexList  VERTEX  {{ 0.0,  1.5,   0.0}, 0FF0000FFh}   ;Red
            VERTEX  {{ 1.0, -0.732, 0.0}, 0FF00FF00h}   ;Green
            VERTEX  {{-1.0, -0.732, 0.0}, 0FFFF0000h}   ;Blue
VERTEX_LIST_SIZE  equ  $ - VertexList

szPosition  CHRA  "POSITION", 0
szColor     CHRA  "COLOR", 0
InputLayout D3D11_INPUT_ELEMENT_DESC \
              {offset szPosition, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, VERTEX.Pos, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset szColor, 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, VERTEX.dColor, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Rotating triangle.

Object Application,, D3D11App
  RedefineMethod    CreateScene
  RedefineMethod    Move,           REAL4
  RedefineMethod    ReleaseScene
  RedefineMethod    Render
  RedefineMethod    ResizeScene

  DefineVariable    pVS,            POINTER,    NULL    ;ID3D11VertexShader
  DefineVariable    pPS,            POINTER,    NULL    ;ID3D11PixelShader
  DefineVariable    pLayout,        POINTER,    NULL    ;ID3D11InputLayout
  DefineVariable    pVB,            POINTER,    NULL    ;ID3D11Buffer (vertices)
  DefineVariable    pCB,            POINTER,    NULL    ;ID3D11Buffer (constants)
  DefineVariable    pRS,            POINTER,    NULL    ;ID3D11RasterizerState
  DefineVariable    r4Angle,        REAL4,      0.0
  DefineVariable    mProj,          DXMATRIX,   {}
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateScene
; Purpose:    Compile the shaders and create the buffers and the rasterizer state.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xdi xsi
  local pDevice:POINTER, pSource:POINTER, xSize:XWORD, pBlob:POINTER
  local pCode:POINTER, xCodeSize:XWORD, RD:D3D11_RASTERIZER_DESC

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  invoke DX_GetResource, $OfsCStr("SHADER"), addr xSize
  .if xax == NULL
    xor eax, eax
    ExitMethod
  .endif
  mov pSource, xax

  ;Vertex shader and the input layout that matches its input
  OCall xbx::Direct3D11.CompileShader, pSource, xSize, $OfsCStrA("vs_main"), \
                                       $OfsCStrA("vs_4_0"), addr pBlob
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  mov pCode, $ICall(pBlob::ID3D10Blob.GetBufferPointer)
  mov xCodeSize, $ICall(pBlob::ID3D10Blob.GetBufferSize)
  ICall pDevice::ID3D11Device.CreateVertexShader, pCode, xCodeSize, NULL, addr [xsi].pVS
  mov edi, eax
  .if SUCCEEDED(eax)
    ICall pDevice::ID3D11Device.CreateInputLayout, offset InputLayout, lengthof InputLayout, \
                                                   pCode, xCodeSize, addr [xsi].pLayout
    mov edi, eax
  .endif
  ICall pBlob::ID3D10Blob.Release
  .if FAILED(edi)
    xor eax, eax
    ExitMethod
  .endif

  ;Pixel shader
  OCall xbx::Direct3D11.CompileShader, pSource, xSize, $OfsCStrA("ps_main"), \
                                       $OfsCStrA("ps_4_0"), addr pBlob
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  mov pCode, $ICall(pBlob::ID3D10Blob.GetBufferPointer)
  mov xCodeSize, $ICall(pBlob::ID3D10Blob.GetBufferSize)
  ICall pDevice::ID3D11Device.CreatePixelShader, pCode, xCodeSize, NULL, addr [xsi].pPS
  mov edi, eax
  ICall pBlob::ID3D10Blob.Release
  .if FAILED(edi)
    xor eax, eax
    ExitMethod
  .endif

  ;Vertex buffer and constant buffer
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, VERTEX_LIST_SIZE, \
                                      offset VertexList, D3D11_USAGE_IMMUTABLE, addr [xsi].pVB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_CONSTANT_BUFFER, sizeof DXMATRIX, \
                                      NULL, D3D11_USAGE_DEFAULT, addr [xsi].pCB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  ;Both sides of the triangle are visible
  invoke MemZero, addr RD, sizeof RD
  mov RD.FillMode, D3D11_FILL_SOLID
  mov RD.CullMode, D3D11_CULL_NONE
  mov RD.DepthClipEnable, TRUE
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRS
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Move
; Purpose:    Half a turn per second.
; Arguments:  Arg1: Time since the last frame in seconds (r4Time is already updated).
; Return:     Nothing.

Method Application.Move,, r4Delta:REAL4
  SetObject xcx
  fld [xcx].r4Time
  fldpi
  fmulp st(1), st(0)
  fstp [xcx].r4Angle
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ReleaseScene
; Purpose:    Release the scene resources.
; Arguments:  None.
; Return:     Nothing.

Method Application.ReleaseScene, uses xsi
  SetObject xsi
  SAFE_RELEASE_AND_NULLIFY [xsi].pRS
  SAFE_RELEASE_AND_NULLIFY [xsi].pCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pLayout
  SAFE_RELEASE_AND_NULLIFY [xsi].pPS
  SAFE_RELEASE_AND_NULLIFY [xsi].pVS
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Render
; Purpose:    Draw the triangle: first rotate it around y, then move it 2 units away.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xsi
  local pContext:POINTER, mWorld:DXMATRIX, mTrans:DXMATRIX, dStride:DWORD, dOffset:DWORD

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax

  invoke DXM_MatrixRotationY, addr mWorld, [xsi].r4Angle
  invoke DXM_MatrixTranslation, addr mTrans, $CReal4(0.0), $CReal4(0.0), $CReal4(2.0)
  invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr mTrans
  invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr [xsi].mProj   ;View = identity
  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCB, 0, NULL, addr mWorld, 0, 0

  mov dStride, sizeof VERTEX
  mov dOffset, 0
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLayout
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
  ICall pContext::ID3D11DeviceContext.IASetVertexBuffers, 0, 1, addr [xsi].pVB, addr dStride, \
                                                          addr dOffset
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
  ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRS
  ICall pContext::ID3D11DeviceContext.Draw, 3, 0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ResizeScene
; Purpose:    Perspective projection for the new aspect ratio: 90 degree field of view, z from 0.1 to 100.
; Arguments:  None.
; Return:     Nothing.

Method Application.ResizeScene, uses xsi
  SetObject xsi
  invoke DXM_MatrixPerspectiveFovLH, addr [xsi].mProj, $CReal4(1.5707963), [xsi].r4Aspect, \
                                     $CReal4(0.1), $CReal4(100.0)
MethodEnd


.data
Setup   D3D11_SETUP   {}

.code
start proc uses xbx                                     ;Program entry point
  SysInit                                               ;Runtime initialization of OOP model

  invoke D3D11Setup_Default, offset Setup
  invoke D3D11Setup_Load, offset szSetupFile, offset Setup  ;Preselect the saved settings

  mov xbx, $New(DialogDX11Setup)
  OCall xbx::DialogDX11Setup.Init, NULL, 0, offset Setup, NULL
  OCall xbx::DialogDX11Setup.Show
  .if eax == IDOK
    invoke D3D11Setup_Save, offset szSetupFile, offset Setup
    OCall $ObjTmpl(Application)::Application.Init, offset Setup
    OCall $ObjTmpl(Application)::Application.Run
    OCall $ObjTmpl(Application)::Application.Done
  .endif
  Destroy xbx

  SysDone                                               ;Runtime finalization of the OOP model
  invoke ExitProcess, 0                                 ;Exit program returning 0 to the OS
start endp

end
