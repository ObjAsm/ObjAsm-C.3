; ==================================================================================================
; Title:      DxMeshDemo.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 04: mesh.
; Notes:      Version 2.0.0, December 2026
;               - Direct3D 11 rewrite of the ObjAsm32 DX_04_Mesh demo (November 2004, D3D9).
;               - The settings come from ..\DxSetup.dxs (saved by DX_01_Setup).
;               - D3DXLoadMeshFromX is replaced by D3D11Mesh, which reads the text .x file itself.
;                 The tiger comes from ObjAsm\Resources\X instead of %OA32_PATH%\Resources\X.
;               - Like the original, the tiger shows only its texture, without lighting.
;               - Up / Down accelerate the camera forward / backward, Left / Right turn it.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND)            ;Load OOP files and OS related objects

;DX_DEBUG_LAYER equ 1                                   ;D3D11 debug layer messages
% include &COMPath&COM.inc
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

include DxMeshDemo_Shared.inc                           ;Application information
%CStr szAppTitle, "&APP_TITLE"
CStr szSetupFile, "..\DxSetup.dxs"                     ;Saved by DX_01_Setup
CStr szMeshFile, "..\..\..\..\Resources\X\tiger.x"    ;Relative to the executable

include ..\Common\Direct3D11.inc
include ..\Common\D3D11Font.inc
include ..\Common\D3D11Camera.inc
include ..\Common\XFile.inc
include ..\Common\D3D11Mesh.inc
include ..\Common\D3D11App.inc

.const
vEye        DXVECTOR3   {0.0, 0.0,  0.0}
vLookAt     DXVECTOR3   {0.0, 0.0, 10.0}
vUpDir      DXVECTOR3   {0.0, 1.0,  0.0}


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Tumbling tiger seen by a camera that the arrow keys move.

Object Application,, D3D11App
  RedefineMethod    CreateScene
  RedefineMethod    Move,           REAL4
  RedefineMethod    ReleaseScene
  RedefineMethod    Render
  RedefineMethod    ResizeScene

  DefineVariable    pFont,          $ObjPtr(D3D11Font),   NULL
  DefineVariable    pCamera,        $ObjPtr(D3D11Camera), NULL
  DefineVariable    pMesh,          $ObjPtr(D3D11Mesh),   NULL
  DefineVariable    mBase,          DXMATRIX,   {}      ;Mesh rotation
  DefineVariable    mPlace,         DXMATRIX,   {}      ;Mesh translation
  DefineVariable    r4Angle,        REAL4,      0.0
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateScene
; Purpose:    Create the font, the camera and the mesh.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xdi xsi
  local cPath[MAX_PATH]:CHR

  SetObject xsi
  mov xbx, [xsi].pD3D

  mov xdi, $New(D3D11Font)
  mov [xsi].pFont, xdi
  OCall xdi::D3D11Font.Init, xsi, xbx, $OfsCStr("Arial"), 20, FW_BOLD
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  mov xdi, $New(D3D11Camera)
  mov [xsi].pCamera, xdi
  OCall xdi::D3D11Camera.Init, xsi
  OCall xdi::D3D11Camera.LookAtPoint, offset vEye, offset vLookAt, offset vUpDir
  m2m [xdi].$Obj(D3D11Camera).r4FOV, $CReal4(0.5), eax

  mov xdi, $New(D3D11Mesh)
  mov [xsi].pMesh, xdi
  OCall xdi::D3D11Mesh.Init, xsi, xbx
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_ModulePath, addr cPath, offset szMeshFile
  OCall xdi::D3D11Mesh.Load, addr cPath
  .if eax == FALSE
    invoke MessageBox, [xsi].hWnd, addr cPath, $OfsCStr("Mesh not loaded"), MB_OK or MB_ICONERROR
    xor eax, eax
    ExitMethod
  .endif

  ;Side view of the tiger, 10 units in front of the camera
  invoke DXM_MatrixRotationY, addr [xsi].mBase, $CReal4(-1.5707963)
  invoke DXM_MatrixTranslation, addr [xsi].mPlace, $CReal4(0.0), $CReal4(0.0), $CReal4(10.0)
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Move
; Purpose:    Read the arrow keys, move the camera and tumble the tiger (half a turn per second).
; Arguments:  Arg1: Time since the last frame in seconds.
; Return:     Nothing.

Method Application.Move, uses xbx xdi xsi, r4Delta:REAL4
  local r4Value:REAL4

  SetObject xsi
  fld [xsi].r4Time
  fldpi
  fmulp st(1), st(0)
  fstp [xsi].r4Angle

  mov xbx, [xsi].pCamera
  invoke GetForegroundWindow
  .if xax == [xsi].hWnd
    ;Up and down together cancel each other
    xor edi, edi
    invoke GetAsyncKeyState, VK_UP
    .if ax & 8000h
      inc edi
    .endif
    invoke GetAsyncKeyState, VK_DOWN
    .if ax & 8000h
      dec edi
    .endif
    .if edi != 0
      m2m r4Value, $CReal4(5.0), eax                    ;Units / s^2
      .if SDWORD ptr edi < 0
        xor DWORD ptr r4Value, 80000000h                ;Negate
      .endif
      m2m [xbx].$Obj(D3D11Camera).vLinAcc.z, r4Value, eax
      or [xbx].$Obj(D3D11Camera).dFlags, CAM_LIN_ACTING
    .endif

    xor edi, edi
    invoke GetAsyncKeyState, VK_RIGHT
    .if ax & 8000h
      inc edi
    .endif
    invoke GetAsyncKeyState, VK_LEFT
    .if ax & 8000h
      dec edi
    .endif
    .if edi != 0
      m2m r4Value, $CReal4(2.0), eax                    ;Radians / s^2
      .if SDWORD ptr edi < 0
        xor DWORD ptr r4Value, 80000000h
      .endif
      m2m [xbx].$Obj(D3D11Camera).vRotAcc.y, r4Value, eax
      or [xbx].$Obj(D3D11Camera).dFlags, CAM_ROT_ACTING
    .endif
  .endif
  OCall xbx::D3D11Camera.Update, r4Delta
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ReleaseScene
; Purpose:    Release the scene objects.
; Arguments:  None.
; Return:     Nothing.

Method Application.ReleaseScene, uses xsi
  SetObject xsi
  .if [xsi].pMesh != NULL
    Destroy [xsi].pMesh
    mov [xsi].pMesh, NULL
  .endif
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
; Purpose:    Draw the tiger and the help text.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xdi xsi
  local mWorld:DXMATRIX, mTumble:DXMATRIX

  SetObject xsi
  mov xdi, [xsi].pCamera
  invoke DXM_MatrixRotationX, addr mTumble, [xsi].r4Angle
  invoke DXM_MatrixMultiply, addr mWorld, addr [xsi].mBase, addr mTumble
  invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr [xsi].mPlace
  OCall [xsi].pMesh::D3D11Mesh.Render, addr mWorld, addr [xdi].$Obj(D3D11Camera).mViewProj

  mov xdi, [xsi].pFont
  OCall xdi::D3D11Font.BeginText
  OCall xdi::D3D11Font.DrawAt, 10, 10, $OfsCStr("Use the arrow keys to move the camera"), \
                              0FF8080FFh
  OCall xdi::D3D11Font.EndText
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


.data
Setup   D3D11_SETUP   {}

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
