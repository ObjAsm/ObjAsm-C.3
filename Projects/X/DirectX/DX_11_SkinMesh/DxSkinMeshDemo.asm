; ==================================================================================================
; Title:      DxSkinMeshDemo.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 11: skinned mesh animation with an animation blender.
; Notes:      Version 2.0.0, December 2026
;               - Direct3D 11 rewrite of the ObjAsm32 DX_11_SkinMesh demo (December 2007, D3D9).
;               - The settings come from ..\DxSetup.dxs (saved by DX_01_Setup). File/Setup changes
;                 them at runtime: the device and the scene are created again (D3D11App.Recreate).
;                 The new settings are not saved.
;               - D3D_SkinMesh with ID3DXAnimationController is replaced by D3D11SkinMesh, which
;                 reads the .x file itself and skins the mesh in the vertex shader.
;               - The original was a dialog with an embedded render window and its own render
;                 thread. Now the scene is drawn in the main window like the other demos, and the
;                 animation blender is a modeless tool window (View/Animation blender).
;               - The blender lists one track per animation set: priority, weight, speed,
;                 position (seconds) and enable flag. A click selects a track, "Update" applies the
;                 edited values, the toggle buttons switch priority and enable flag. A double click
;                 crossfades to the track in one second, like the original SetCurrentAnimation.
;                 The list is refreshed 4 times per second, so the crossfades can be followed.
;               - Tiny_4anim.x (4 animation sets) is loaded at start; File/Open loads another text
;                 .x file. The original started without a mesh.
;               - Camera: drag with the left mouse button to orbit around the model, the mouse
;                 wheel zooms. The original rotated the camera in place, which turned the model out
;                 of view. The distance follows the size of the loaded model.
;               - View/Z axis up stands z-up models like Tiny up (on by default).
;               - Keys:
;                   Esc             quit
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND)            ;Load OOP files and OS related objects

;DX_DEBUG_LAYER equ 1                                   ;D3D11 debug layer messages
% include &COMPath&COM.inc
% include &MacPath&fMath.inc
% include &IncPath&Windows\commdlg.inc
% include &IncPath&Windows\Richedit.inc                 ;TextView zoom messages (D3D11About)
% include &IncPath&Windows\CommCtrl.inc
% include &IncPath&Windows\Shlwapi.inc
% includelib &LibPath&Windows\comdlg32.lib
% includelib &LibPath&Windows\Comctl32.lib
% includelib &LibPath&Windows\shell32.lib
% includelib &LibPath&Windows\shlwapi.lib

include ..\Common\D3D11.inc
include ..\Common\D3D11Setup.inc
include ..\Common\DXMath.inc

;Load or build the following objects
MakeObjects Primer, Stream, WinPrimer, Window, Button, Hyperlink
MakeObjects Collection, DataCollection, SortedCollection, SortedDataCollection, XWCollection
MakeObjects Dialog, DialogModal, DialogModeless, TextView
MakeObjects WinApp, SdiApp

include DxSkinMeshDemo_Shared.inc                       ;Application information
%CStr szAppTitle, "&APP_TITLE"
CStr szSetupFile, "..\DxSetup.dxs"                     ;Saved by DX_01_Setup
CStr szSkinFile, "..\..\..\..\Resources\X\Tiny_4anim.x"           ;Relative to the executable

D3DAPP_WIDTH    equ   640
D3DAPP_HEIGHT   equ   480

include ..\Common\DialogDX11Setup.inc
include ..\Common\Direct3D11.inc
include ..\Common\D3D11Font.inc
include ..\Common\D3D11Camera.inc
include ..\Common\XFile.inc
include ..\Common\D3D11Mesh.inc
include ..\Common\D3D11SkinMesh.inc
include ..\Common\D3D11App.inc

.const
vOrigin     DXVECTOR3   {0.0, 0.0, 0.0}
vUpDir      DXVECTOR3   {0.0, 1.0, 0.0}

TEXT_COLOR      equ   0FFFFFFFFh
BLENDER_TIMER   equ   1                                 ;Refresh timer of the blender
BLENDER_PERIOD  equ   250                               ;ms

.data
Setup       D3D11_SETUP   {}                            ;Current settings


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Animated skinned mesh with a mouse controlled orbit camera.

Object Application,, D3D11App
  RedefineMethod    CreateScene
  RedefineMethod    Done
  RedefineMethod    Move,           REAL4
  RedefineMethod    ReleaseScene
  RedefineMethod    Render
  RedefineMethod    ResizeScene
  VirtualMethod     LoadSkin
  VirtualMethod     RenderText

  RedefineMethod    OnCommand,      WPARAM, LPARAM
  VirtualEvent      OnLButtonDown,  WM_LBUTTONDOWN
  RedefineMethod    OnLButtonUp,    WPARAM, LPARAM      ;Window uses them too
  RedefineMethod    OnMouseMove,    WPARAM, LPARAM
  VirtualEvent      OnMouseWheel,   WM_MOUSEWHEEL

  DefineVariable    pFont,          $ObjPtr(D3D11Font),     NULL
  DefineVariable    pCamera,        $ObjPtr(D3D11Camera),   NULL
  DefineVariable    pSkin,          $ObjPtr(D3D11SkinMesh), NULL
  DefineVariable    pBlender,       POINTER,    NULL    ;-> DialogBlender
  DefineVariable    cFileName,      CHR,        MAX_PATH dup(0)   ;Loaded .x file
  DefineVariable    dLineHeight,    DWORD,      20
  DefineVariable    bZUp,           DWORD,      TRUE    ;Stand z-up models up
  DefineVariable    bDragging,      DWORD,      FALSE
  DefineVariable    sdLastX,        SDWORD,     0
  DefineVariable    sdLastY,        SDWORD,     0
  DefineVariable    r4Yaw,          REAL4,      0.0     ;Orbit angles in radians
  DefineVariable    r4Pitch,        REAL4,      0.0
  DefineVariable    r4Distance,     REAL4,      1000.0  ;Orbit radius
ObjectEnd


; --------------------------------------------------------------------------------------------------
; Object:     DialogBlender
; Purpose:    Modeless animation blender: one list row per animation track.

Object DialogBlender,, DialogModeless
  RedefineMethod    OnCommand,      WPARAM, LPARAM
  RedefineMethod    OnInitDialog,   WPARAM, LPARAM
  VirtualMethod     Fill
  VirtualMethod     GetTrack
  VirtualMethod     Refresh
  VirtualMethod     SetCell,        DWORD, DWORD, POINTER
  VirtualMethod     UpdateEdits

  VirtualEvent      OnNotify,       WM_NOTIFY
  VirtualEvent      OnTimer,        WM_TIMER

  DefineVariable    hList,          HWND,       0
  DefineVariable    dSelected,      DWORD,      0       ;Selected track
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  FormatReal
; Purpose:    Write a number with 2 decimals.
; Arguments:  Arg1: -> Buffer (at least ST0TOSTR_MAX_CHARS characters).
;             Arg2: Value.
; Return:     Nothing.

FormatReal proc pBuffer:POINTER, r4Value:REAL4
  fld r4Value
  invoke St0ToStr, pBuffer, 0, 2, f_NOR
  fstp st(0)
  ret
FormatReal endp

; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateScene
; Purpose:    Create the font, the camera, the skinned mesh and the animation blender.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xdi xsi
  local hDC:HDC, Rect:RECT

  SetObject xsi
  mov xbx, [xsi].pD3D
  mov eax, 3E800000h                                    ;0.25 gray background
  mov [xsi].r4ClearColor[0], eax
  mov [xsi].r4ClearColor[4], eax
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

  OCall xsi.LoadSkin

  ;The blender lives as long as the application
  .if [xsi].pBlender == NULL
    mov xdi, $New(DialogBlender)
    mov [xsi].pBlender, xdi
    OCall xdi::DialogBlender.Init, xsi, [xsi].hWnd, $OfsCStr("DIALOG_BLENDER"), \
                                   addr [xsi].hActiveMlsDlg
    OCall xdi::DialogBlender.Show
    ;Right of the main window
    invoke GetWindowRect, [xsi].hWnd, addr Rect
    invoke SetWindowPos, [xdi].$Obj(DialogBlender).hWnd, 0, Rect.right, Rect.top, 0, 0, \
                         SWP_NOSIZE or SWP_NOZORDER or SWP_NOACTIVATE
    invoke ShowWindow, [xdi].$Obj(DialogBlender).hWnd, SW_SHOWNOACTIVATE
  .else
    OCall [xsi].pBlender::DialogBlender.Fill
  .endif
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Done
; Purpose:    Destroy the blender object after the windows are gone.
; Arguments:  None.
; Return:     Nothing.

Method Application.Done, uses xsi
  SetObject xsi
  ACall xsi.Done
  .if [xsi].pBlender != NULL
    Destroy [xsi].pBlender
    mov [xsi].pBlender, NULL
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.LoadSkin
; Purpose:    Load cFileName into a new skinned mesh and frame it with the camera.
; Arguments:  None.
; Return:     Nothing. pSkin is NULL if there is no mesh.

Method Application.LoadSkin, uses xbx xdi xsi
  local r4Value:REAL4

  SetObject xsi
  .if [xsi].pSkin != NULL
    Destroy [xsi].pSkin
    mov [xsi].pSkin, NULL
  .endif
  .if [xsi].cFileName == 0
    ExitMethod
  .endif

  mov xdi, $New(D3D11SkinMesh)
  OCall xdi::D3D11SkinMesh.Init, xsi, [xsi].pD3D
  .if FAILED(eax)
    Destroy xdi
    ExitMethod
  .endif
  OCall xdi::D3D11SkinMesh.Load, addr [xsi].cFileName
  .if eax == FALSE
    Destroy xdi
    invoke MessageBox, [xsi].hWnd, addr [xsi].cFileName, $OfsCStr("Mesh not loaded"), \
                       MB_OK or MB_ICONERROR
    mov [xsi].cFileName, 0
    ExitMethod
  .endif
  mov [xsi].pSkin, xdi

  ;Orbit radius and clipping planes from the size of the model
  mov xbx, [xsi].pCamera
  movss xmm0, [xdi].$Obj(D3D11SkinMesh).r4Radius
  xorps xmm1, xmm1
  comiss xmm0, xmm1
  .if ZERO? || CARRY?
    movss xmm0, DXM_ONE
  .endif
  movss r4Value, xmm0
  mulss xmm0, $CReal4(2.8)
  movss [xsi].r4Distance, xmm0
  movss xmm0, r4Value
  mulss xmm0, $CReal4(0.02)
  movss [xbx].$Obj(D3D11Camera).r4ZNear, xmm0
  movss xmm0, r4Value
  mulss xmm0, $CReal4(30.0)
  movss [xbx].$Obj(D3D11Camera).r4ZFar, xmm0
  mov [xsi].r4Yaw, 0
  m2m [xsi].r4Pitch, $CReal4(0.15), eax
  .if [xsi].dWidth != 0
    OCall xbx::D3D11Camera.SetProjection, [xsi].dWidth, [xsi].dHeight
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Move
; Purpose:    Advance the animation and place the orbit camera.
; Arguments:  Arg1: Time since the last frame in seconds.
; Return:     Nothing.

Method Application.Move, uses xbx xsi, r4Delta:REAL4
  local vEye:DXVECTOR3, r4SinY:REAL4, r4CosY:REAL4, r4SinP:REAL4, r4CosP:REAL4

  SetObject xsi
  .if [xsi].bPaused == FALSE && [xsi].pSkin != NULL
    OCall [xsi].pSkin::D3D11SkinMesh.Update, r4Delta
  .endif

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
; Purpose:    Event procedure for WM_COMMAND: File and View menu, the rest goes to D3D11App.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnCommand, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local OFN:OPENFILENAME, cFile[MAX_PATH]:CHR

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

  .elseif ax == IDM_FILE_OPEN
    invoke MemZero, addr OFN, sizeof OFN
    mov OFN.lStructSize, sizeof OPENFILENAME
    m2m OFN.hwndOwner, [xsi].hWnd, xax
    lea xax, $OfsCStr("X files (*.x)", 0, "*.x", 0, "All files (*.*)", 0, "*.*", 0)
    mov OFN.lpstrFilter, xax
    lea xax, cFile
    mov OFN.lpstrFile, xax
    mov OFN.nMaxFile, MAX_PATH
    lea xax, $OfsCStr("Open a skinned mesh")
    mov OFN.lpstrTitle, xax
    lea xax, $OfsCStr("x")
    mov OFN.lpstrDefExt, xax
    mov OFN.Flags, OFN_EXPLORER or OFN_FILEMUSTEXIST or OFN_HIDEREADONLY
    mov cFile, 0
    invoke GetOpenFileName, addr OFN
    .if eax != FALSE
      invoke StrCCopy, addr [xsi].cFileName, addr cFile, MAX_PATH
      OCall xsi.LoadSkin
      .if [xsi].pBlender != NULL
        OCall [xsi].pBlender::DialogBlender.Fill
      .endif
    .endif
    invoke QueryPerformanceCounter, addr [xsi].qLast
    xor eax, eax

  .elseif ax == IDM_FILE_CLOSE
    mov [xsi].cFileName, 0
    OCall xsi.LoadSkin
    .if [xsi].pBlender != NULL
      OCall [xsi].pBlender::DialogBlender.Fill
    .endif
    xor eax, eax

  .elseif ax == IDM_VIEW_BLENDER
    .if [xsi].pBlender != NULL
      mov xax, [xsi].pBlender
      invoke ShowWindow, [xax].$Obj(DialogBlender).hWnd, SW_SHOW
    .endif
    xor eax, eax

  .elseif ax == IDM_VIEW_ZUP
    xor [xsi].bZUp, TRUE
    mov eax, MF_UNCHECKED
    .if [xsi].bZUp != FALSE
      mov eax, MF_CHECKED
    .endif
    mov ebx, eax
    invoke GetMenu, [xsi].hWnd
    invoke CheckMenuItem, xax, IDM_VIEW_ZUP, ebx
    xor eax, eax

  .else
    ACall xsi.OnCommand, wParam, lParam
  .endif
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
  movss [xsi].r4Distance, xmm0
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ReleaseScene
; Purpose:    Release the scene objects.
; Arguments:  None.
; Return:     Nothing.

Method Application.ReleaseScene, uses xsi
  SetObject xsi
  .if [xsi].pSkin != NULL
    Destroy [xsi].pSkin
    mov [xsi].pSkin, NULL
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
; Purpose:    Draw the skinned mesh and the text.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xdi xsi
  local mWorld:DXMATRIX, mPart:DXMATRIX, r4X:REAL4, r4Y:REAL4, r4Z:REAL4

  SetObject xsi
  mov xbx, [xsi].pSkin
  .if xbx != NULL
    ;Center the model; stand z-up models up and turn them to the camera
    mov eax, DWORD ptr [xbx].$Obj(D3D11SkinMesh).vCenter.x
    xor eax, 80000000h
    mov DWORD ptr r4X, eax
    mov eax, DWORD ptr [xbx].$Obj(D3D11SkinMesh).vCenter.y
    xor eax, 80000000h
    mov DWORD ptr r4Y, eax
    mov eax, DWORD ptr [xbx].$Obj(D3D11SkinMesh).vCenter.z
    xor eax, 80000000h
    mov DWORD ptr r4Z, eax
    invoke DXM_MatrixTranslation, addr mWorld, r4X, r4Y, r4Z
    .if [xsi].bZUp != FALSE
      invoke DXM_MatrixRotationX, addr mPart, $CReal4(-1.5707963)
      invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr mPart
      invoke DXM_MatrixRotationY, addr mPart, $CReal4(3.1415927)
      invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr mPart
    .endif
    mov xdi, [xsi].pCamera
    OCall xbx::D3D11SkinMesh.Render, addr mWorld, addr [xdi].$Obj(D3D11Camera).mViewProj
  .endif
  OCall xsi.RenderText
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.RenderText
; Purpose:    Draw the information and the help.
; Arguments:  None.
; Return:     Nothing.

Method Application.RenderText, uses xbx xdi xsi
  local cBuffer[MAX_PATH + 64]:CHR, dTenths:DWORD, dSeconds:DWORD, sdY:SDWORD, pName:POINTER

  SetObject xsi
  mov xbx, [xsi].pFont
  OCall xbx::D3D11Font.BeginText
  mov sdY, 4
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("Use the mouse to move the camera"), TEXT_COLOR

  ;Time and frame rate
  mov eax, [xsi].dLineHeight
  add sdY, eax
  fld [xsi].r4Time
  fmul $CReal4(10.0)
  fistp dTenths
  mov eax, dTenths
  xor edx, edx
  mov ecx, 10
  div ecx
  mov dSeconds, eax
  mov dTenths, edx
  invoke wsprintf, addr cBuffer, $OfsCStr("Time: %u.%u s   FPS: %u"), dSeconds, dTenths, \
                   [xsi].dFps
  OCall xbx::D3D11Font.DrawAt, 4, sdY, addr cBuffer, TEXT_COLOR

  ;File name and animation sets
  mov eax, [xsi].dLineHeight
  add sdY, eax
  mov xdi, [xsi].pSkin
  .if xdi == NULL
    OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("No mesh (File/Open)"), TEXT_COLOR
  .else
    invoke PathFindFileName, addr [xsi].cFileName
    mov pName, xax
    invoke wsprintf, addr cBuffer, $OfsCStr("%s: %u animation sets"), pName, \
                     [xdi].$Obj(D3D11SkinMesh).dSetCount
    OCall xbx::D3D11Font.DrawAt, 4, sdY, addr cBuffer, TEXT_COLOR
  .endif

  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("Drag: Orbit   Wheel: Zoom"), TEXT_COLOR
  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("Esc: Quit"), TEXT_COLOR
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

; ==================================================================================================
;    DialogBlender implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     DialogBlender.Fill
; Purpose:    Rebuild the track list from the current skinned mesh.
; Arguments:  None.
; Return:     Nothing.

Method DialogBlender.Fill, uses xbx xdi xsi
  local LVI:LVITEM, cBuffer[64]:CHR, pName:POINTER, dIndex:DWORD

  SetObject xsi
  invoke SendMessage, [xsi].hList, LVM_DELETEALLITEMS, 0, 0
  mov [xsi].dSelected, 0
  mov xax, [xsi].pOwner
  mov xbx, [xax].$Obj(Application).pSkin
  .if xbx != NULL
    mov xdi, [xbx].$Obj(D3D11SkinMesh).pSets
    mov dIndex, 0
    .while TRUE
      mov eax, dIndex
      .break .if eax >= [xbx].$Obj(D3D11SkinMesh).dSetCount
      mov xax, [xdi].D3D11S_ANIMSET.pName
      .if xax != NULL
        mov pName, xax
        invoke wsprintf, addr cBuffer, $OfsCStr("%hs"), pName
      .else
        invoke wsprintf, addr cBuffer, $OfsCStr("#%u"), dIndex
      .endif
      invoke MemZero, addr LVI, sizeof LVI
      mov LVI.mask_, LVIF_TEXT
      m2m LVI.iItem, dIndex, eax
      lea xax, cBuffer
      mov LVI.pszText, xax
      invoke SendMessage, [xsi].hList, LVM_INSERTITEM, 0, addr LVI
      add xdi, sizeof D3D11S_ANIMSET
      inc dIndex
    .endw
  .endif
  OCall xsi.Refresh
  OCall xsi.UpdateEdits
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogBlender.GetTrack
; Purpose:    Return the selected track.
; Arguments:  None.
; Return:     xax -> D3D11S_TRACK or NULL.

Method DialogBlender.GetTrack, uses xsi
  SetObject xsi
  mov xax, [xsi].pOwner
  mov xcx, [xax].$Obj(Application).pSkin
  xor eax, eax
  .if xcx != NULL
    mov edx, [xsi].dSelected
    .if edx < [xcx].$Obj(D3D11SkinMesh).dSetCount
      imul eax, edx, sizeof D3D11S_TRACK
      add xax, [xcx].$Obj(D3D11SkinMesh).pTracks
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogBlender.OnCommand
; Purpose:    Event procedure for WM_COMMAND.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method DialogBlender.OnCommand, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local cBuffer[64]:CHR

  SetObject xsi
  mov xax, wParam
  .if ax == IDCANCEL                                    ;Close and [X] only hide the window
    invoke ShowWindow, [xsi].hWnd, SW_HIDE
    xor eax, eax

  .elseif ax == IDC_BTN_ENABLE
    OCall xsi.GetTrack
    .if xax != NULL
      xor [xax].D3D11S_TRACK.bEnable, TRUE
      mov [xax].D3D11S_TRACK.bRamp, FALSE
      OCall xsi.Refresh
    .endif
    xor eax, eax

  .elseif ax == IDC_BTN_PRIORITY
    OCall xsi.GetTrack
    .if xax != NULL
      xor [xax].D3D11S_TRACK.dPriority, 1
      OCall xsi.Refresh
    .endif
    xor eax, eax

  .elseif ax == IDC_BTN_UPDATE
    OCall xsi.GetTrack
    .if xax != NULL
      mov xbx, xax
      mov [xbx].D3D11S_TRACK.bRamp, FALSE
      invoke GetDlgItemText, [xsi].hWnd, IDC_EDT_WEIGHT, addr cBuffer, lengthof cBuffer
      invoke StrToSt0, addr cBuffer
      .if eax == f_OK
        fstp [xbx].D3D11S_TRACK.r4Weight                  ;Nothing is loaded on error
      .endif
      invoke GetDlgItemText, [xsi].hWnd, IDC_EDT_SPEED, addr cBuffer, lengthof cBuffer
      invoke StrToSt0, addr cBuffer
      .if eax == f_OK
        fstp [xbx].D3D11S_TRACK.r4Speed                  ;Nothing is loaded on error
      .endif
      invoke GetDlgItemText, [xsi].hWnd, IDC_EDT_POSITION, addr cBuffer, lengthof cBuffer
      invoke StrToSt0, addr cBuffer
      .if eax == f_OK
        fstp [xbx].D3D11S_TRACK.r8Position                  ;Nothing is loaded on error
      .endif
      OCall xsi.Refresh
      OCall xsi.UpdateEdits
    .endif
    xor eax, eax

  .else
    xor eax, eax
    inc eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogBlender.OnInitDialog
; Purpose:    Event procedure for WM_INITDIALOG: list columns, refresh timer.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = FALSE (the focus is not set).

Method DialogBlender.OnInitDialog, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local LVC:LVCOLUMN

  SetObject xsi
  mov [xsi].hList, $invoke(GetDlgItem, [xsi].hWnd, IDC_LV)
  mov eax, LVS_EX_FULLROWSELECT or LVS_EX_GRIDLINES
  invoke SendMessage, [xsi].hList, LVM_SETEXTENDEDLISTVIEWSTYLE, eax, eax

  invoke MemZero, addr LVC, sizeof LVC
  mov LVC.mask_, LVCF_TEXT or LVCF_WIDTH or LVCF_FMT
  mov LVC.fmt, LVCFMT_LEFT
  mov LVC.cx_, 70
  lea xax, $OfsCStr("Track")
  mov LVC.pszText, xax
  invoke SendMessage, [xsi].hList, LVM_INSERTCOLUMN, 0, addr LVC
  mov LVC.fmt, LVCFMT_RIGHT
  mov LVC.cx_, 56
  lea xax, $OfsCStr("Priority")
  mov LVC.pszText, xax
  invoke SendMessage, [xsi].hList, LVM_INSERTCOLUMN, 1, addr LVC
  lea xax, $OfsCStr("Weight")
  mov LVC.pszText, xax
  invoke SendMessage, [xsi].hList, LVM_INSERTCOLUMN, 2, addr LVC
  lea xax, $OfsCStr("Speed")
  mov LVC.pszText, xax
  invoke SendMessage, [xsi].hList, LVM_INSERTCOLUMN, 3, addr LVC
  lea xax, $OfsCStr("Position")
  mov LVC.pszText, xax
  invoke SendMessage, [xsi].hList, LVM_INSERTCOLUMN, 4, addr LVC
  mov LVC.cx_, 50
  lea xax, $OfsCStr("Enable")
  mov LVC.pszText, xax
  invoke SendMessage, [xsi].hList, LVM_INSERTCOLUMN, 5, addr LVC

  OCall xsi.Fill
  invoke SetTimer, [xsi].hWnd, BLENDER_TIMER, BLENDER_PERIOD, NULL
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogBlender.OnNotify
; Purpose:    Event procedure for WM_NOTIFY: list selection and double click.
; Arguments:  Arg1: First message parameter.
;             Arg2: -> NMHDR.
; Return:     eax = Zero.

Method DialogBlender.OnNotify, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local dTrack:DWORD

  SetObject xsi
  mov xbx, lParam
  mov xax, [xsi].hList
  .if [xbx].NMHDR.hwndFrom == xax
    .if [xbx].NMHDR.code == LVN_ITEMCHANGED
      .if [xbx].NMLISTVIEW.uNewState & LVIS_SELECTED
        m2m [xsi].dSelected, [xbx].NMLISTVIEW.iItem, eax
        OCall xsi.UpdateEdits
      .endif
    .elseif [xbx].NMHDR.code == NM_DBLCLK
      mov eax, [xbx].NMITEMACTIVATE.iItem
      .if SDWORD ptr eax >= 0
        mov dTrack, eax
        mov xax, [xsi].pOwner
        mov xcx, [xax].$Obj(Application).pSkin
        .if xcx != NULL
          OCall xcx::D3D11SkinMesh.SetAnimation, dTrack, $CReal4(1.0)
        .endif
        OCall xsi.Refresh
      .endif
    .endif
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogBlender.OnTimer
; Purpose:    Event procedure for WM_TIMER: refresh the list.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method DialogBlender.OnTimer, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  invoke IsWindowVisible, [xsi].hWnd
  .if eax != FALSE
    OCall xsi.Refresh
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogBlender.Refresh
; Purpose:    Write the track values into the list.
; Arguments:  None.
; Return:     Nothing.

Method DialogBlender.Refresh, uses xbx xdi xsi
  local cBuffer[64]:CHR, dIndex:DWORD, r4Value:REAL4

  SetObject xsi
  mov xax, [xsi].pOwner
  mov xbx, [xax].$Obj(Application).pSkin
  .if xbx == NULL
    ExitMethod
  .endif
  mov xdi, [xbx].$Obj(D3D11SkinMesh).pTracks
  mov dIndex, 0
  .while TRUE
    mov eax, dIndex
    .break .if eax >= [xbx].$Obj(D3D11SkinMesh).dSetCount
    .if [xdi].D3D11S_TRACK.dPriority == D3D11S_PRIORITY_LOW
      OCall xsi.SetCell, dIndex, 1, $OfsCStr("Low")
    .else
      OCall xsi.SetCell, dIndex, 1, $OfsCStr("High")
    .endif
    invoke FormatReal, addr cBuffer, [xdi].D3D11S_TRACK.r4Weight
    OCall xsi.SetCell, dIndex, 2, addr cBuffer
    invoke FormatReal, addr cBuffer, [xdi].D3D11S_TRACK.r4Speed
    OCall xsi.SetCell, dIndex, 3, addr cBuffer
    fld [xdi].D3D11S_TRACK.r8Position
    fstp r4Value
    invoke FormatReal, addr cBuffer, r4Value
    OCall xsi.SetCell, dIndex, 4, addr cBuffer
    .if [xdi].D3D11S_TRACK.bEnable != FALSE
      OCall xsi.SetCell, dIndex, 5, $OfsCStr("Yes")
    .else
      OCall xsi.SetCell, dIndex, 5, $OfsCStr("No")
    .endif
    add xdi, sizeof D3D11S_TRACK
    inc dIndex
  .endw
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogBlender.SetCell
; Purpose:    Set the text of a list cell if it changed (no flicker).
; Arguments:  Arg1: Row.
;             Arg2: Column.
;             Arg3: -> Text.
; Return:     Nothing.

Method DialogBlender.SetCell, uses xsi, dRow:DWORD, dColumn:DWORD, pText:POINTER
  local LVI:LVITEM, cOld[64]:CHR

  SetObject xsi
  invoke MemZero, addr LVI, sizeof LVI
  m2m LVI.iSubItem, dColumn, eax
  lea xax, cOld
  mov LVI.pszText, xax
  mov LVI.cchTextMax, lengthof cOld
  mov cOld, 0
  invoke SendMessage, [xsi].hList, LVM_GETITEMTEXT, dRow, addr LVI
  invoke StrComp, addr cOld, pText
  .if eax != 0
    m2m LVI.pszText, pText, xax
    invoke SendMessage, [xsi].hList, LVM_SETITEMTEXT, dRow, addr LVI
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogBlender.UpdateEdits
; Purpose:    Show weight, speed and position of the selected track in the edit controls.
; Arguments:  None.
; Return:     Nothing.

Method DialogBlender.UpdateEdits, uses xbx xsi
  local cBuffer[64]:CHR, r4Value:REAL4

  SetObject xsi
  OCall xsi.GetTrack
  .if xax == NULL
    invoke SetDlgItemText, [xsi].hWnd, IDC_EDT_WEIGHT, $OfsCStr("")
    invoke SetDlgItemText, [xsi].hWnd, IDC_EDT_SPEED, $OfsCStr("")
    invoke SetDlgItemText, [xsi].hWnd, IDC_EDT_POSITION, $OfsCStr("")
    ExitMethod
  .endif
  mov xbx, xax
  invoke FormatReal, addr cBuffer, [xbx].D3D11S_TRACK.r4Weight
  invoke SetDlgItemText, [xsi].hWnd, IDC_EDT_WEIGHT, addr cBuffer
  invoke FormatReal, addr cBuffer, [xbx].D3D11S_TRACK.r4Speed
  invoke SetDlgItemText, [xsi].hWnd, IDC_EDT_SPEED, addr cBuffer
  fld [xbx].D3D11S_TRACK.r8Position
  fstp r4Value
  invoke FormatReal, addr cBuffer, r4Value
  invoke SetDlgItemText, [xsi].hWnd, IDC_EDT_POSITION, addr cBuffer
MethodEnd


.code
start proc                                              ;Program entry point
  SysInit                                               ;Runtime initialization of OOP model

  invoke InitCommonControls
  invoke D3D11Setup_Default, offset Setup
  invoke D3D11Setup_Load, offset szSetupFile, offset Setup
  invoke DX_ModulePath, addr $ObjTmpl(Application).cFileName, offset szSkinFile

  OCall $ObjTmpl(Application)::Application.Init, offset Setup
  OCall $ObjTmpl(Application)::Application.Run
  OCall $ObjTmpl(Application)::Application.Done

  SysDone                                               ;Runtime finalization of the OOP model
  invoke ExitProcess, 0                                 ;Exit program returning 0 to the OS
start endp

end
