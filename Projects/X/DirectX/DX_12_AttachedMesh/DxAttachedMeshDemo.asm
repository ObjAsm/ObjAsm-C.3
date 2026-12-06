; ==================================================================================================
; Title:      DxAttachedMeshDemo.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 12: a mesh attached to a bone of an animated mesh.
; Notes:      Version 2.0.0, December 2026
;               - Direct3D 11 rewrite of the ObjAsm32 DX_12_AttachedMesh demo (Homer, September 2008,
;                 D3D9).
;               - The settings come from ..\DxSetup.dxs (saved by DX_01_Setup). File/Setup changes
;                 them at runtime: the device and the scene are created again (D3D11App.Recreate).
;                 The new settings are not saved.
;               - D3D_SkinMeshManager / D3D_SkinMeshInstance and D3D_MeshManager are replaced by
;                 a D3D11SkinMesh (Tiny_4anim.x) and a D3D11Mesh (Sword_Simple.x). The skinning
;                 runs in the vertex shader.
;               - The sword is scaled by 10, turned by Pi/2 around y and moved by (2, 0, 8) in the
;                 space of the frame "Bip01_R_Hand", whose matrix comes from the animated mesh
;                 every frame. In the original, the sword followed the hand the same way.
;               - The model is centered, stood up and turned to the camera; the original drew it
;                 as stored in the file (z-up), so the camera looked at the soles of its feet.
;               - New: F3 crossfades to the next animation set (Loiter, Walk, Jog, Wave) in one
;                 second. The original played the first animation track only.
;               - Keys:
;                   Up / Down       accelerate the camera forward / backward
;                   Left / Right    turn the camera (yaw; the original rolled it)
;                   Numpad 1 / 3    pitch, 4 / 6 yaw, 7 / 9 roll, 8 / 2 move forward / backward
;                   F1              culling: none, clockwise faces, counterclockwise faces
;                   F2              solid / wireframe
;                   F3              next animation
;                   F5              stop / start the animation
;                   Esc             quit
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

include DxAttachedMeshDemo_Shared.inc                            ;Application information
%CStr szAppTitle, "&APP_TITLE"
CStr szSetupFile, "..\DxSetup.dxs"                     ;Saved by DX_01_Setup
CStr szSkinFile, "..\..\..\..\Resources\X\Tiny_4anim.x"          ;Relative to the executable
CStr szSwordFile, "..\..\..\..\Resources\X\Sword_Simple.x"
CStrA szHand, "Bip01_R_Hand"

D3DAPP_WIDTH    equ   600
D3DAPP_HEIGHT   equ   450

include ..\Common\DialogDX11Setup.inc
include ..\Common\Direct3D11.inc
include ..\Common\D3D11Font.inc
include ..\Common\D3D11Camera.inc
include ..\Common\XFile.inc
include ..\Common\D3D11Mesh.inc
include ..\Common\D3D11SkinMesh.inc
include ..\Common\D3D11App.inc

.const
vEye        DXVECTOR3   {0.0, 0.0, -500.0}
vLookAt     DXVECTOR3   {0.0, 0.0, 0.0}
vSwordScale DXVECTOR3   {10.0, 10.0, 10.0}
vUpDir      DXVECTOR3   {0.0, 1.0, 0.0}

TEXT_COLOR  equ   0FFFFFFFFh

.data
Setup       D3D11_SETUP   {}                            ;Current settings


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Animated mesh with a sword in its hand.

Object Application,, D3D11App
  RedefineMethod    CreateScene
  RedefineMethod    Move,           REAL4
  RedefineMethod    ReleaseScene
  RedefineMethod    Render
  RedefineMethod    ResizeScene
  VirtualMethod     CreateRasterizer
  VirtualMethod     RenderText

  RedefineMethod    OnCommand,      WPARAM, LPARAM
  RedefineMethod    OnKeyDown,      WPARAM, LPARAM

  DefineVariable    pFont,          $ObjPtr(D3D11Font),   NULL
  DefineVariable    pCamera,        $ObjPtr(D3D11Camera), NULL
  DefineVariable    pSkin,          $ObjPtr(D3D11SkinMesh), NULL
  DefineVariable    pSword,         $ObjPtr(D3D11Mesh),   NULL
  DefineVariable    pRS,            POINTER,    NULL    ;ID3D11RasterizerState
  DefineVariable    dCullMode,      DWORD,      D3D11_CULL_BACK
  DefineVariable    dFillMode,      DWORD,      D3D11_FILL_SOLID
  DefineVariable    dLineHeight,    DWORD,      20
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateRasterizer
; Purpose:    Create the rasterizer state from dCullMode and dFillMode.
; Arguments:  None.
; Return:     eax = HRESULT.

Method Application.CreateRasterizer, uses xsi
  local RD:D3D11_RASTERIZER_DESC, pDevice:POINTER

  SetObject xsi
  SAFE_RELEASE_AND_NULLIFY [xsi].pRS
  mov xax, [xsi].pD3D
  m2m pDevice, [xax].$Obj(Direct3D11).pDevice, xcx
  invoke MemZero, addr RD, sizeof RD
  m2m RD.FillMode, [xsi].dFillMode, eax
  m2m RD.CullMode, [xsi].dCullMode, eax
  mov RD.DepthClipEnable, TRUE
  mov xax, [xsi].pD3D
  .if [xax].$Obj(Direct3D11).Setup.dSampleCount > 1
    mov RD.MultisampleEnable, TRUE
  .endif
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRS
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateScene
; Purpose:    Create the font, the camera, the meshes and the rasterizer state.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xdi xsi
  local cPath[MAX_PATH]:CHR, hDC:HDC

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
  OCall xdi::D3D11Camera.LookAtPoint, offset vEye, offset vLookAt, offset vUpDir
  m2m [xdi].$Obj(D3D11Camera).r4FOV, $CReal4(1.2), eax
  m2m [xdi].$Obj(D3D11Camera).r4ZNear, $CReal4(1.0), eax
  m2m [xdi].$Obj(D3D11Camera).r4ZFar, $CReal4(1000.0), eax

  mov xdi, $New(D3D11SkinMesh)
  mov [xsi].pSkin, xdi
  OCall xdi::D3D11SkinMesh.Init, xsi, xbx
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_ModulePath, addr cPath, offset szSkinFile
  OCall xdi::D3D11SkinMesh.Load, addr cPath
  .if eax == FALSE
    invoke MessageBox, [xsi].hWnd, addr cPath, $OfsCStr("Mesh not loaded"), MB_OK or MB_ICONERROR
    xor eax, eax
    ExitMethod
  .endif

  mov xdi, $New(D3D11Mesh)
  mov [xsi].pSword, xdi
  OCall xdi::D3D11Mesh.Init, xsi, xbx
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  invoke DX_ModulePath, addr cPath, offset szSwordFile
  OCall xdi::D3D11Mesh.Load, addr cPath
  .if eax == FALSE
    invoke MessageBox, [xsi].hWnd, addr cPath, $OfsCStr("Mesh not loaded"), MB_OK or MB_ICONERROR
    xor eax, eax
    ExitMethod
  .endif

  OCall xsi.CreateRasterizer
  .if FAILED(eax)
    xor eax, eax
  .else
    mov eax, TRUE
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Move
; Purpose:    Read the camera keys, move the camera and advance the animation.
; Arguments:  Arg1: Time since the last frame in seconds.
; Return:     Nothing.

Method Application.Move, uses xbx xdi xsi, r4Delta:REAL4
  local r4Value:REAL4, r4Turn:REAL4, vStep:DXVECTOR3

  SetObject xsi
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

    ;Numpad: direct rotations (1.5 radians / s) and steps (4 units / s)
    fld r4Delta
    fmul $CReal4(1.5)
    fstp r4Turn
    invoke GetAsyncKeyState, VK_NUMPAD1
    .if ax & 8000h
      OCall xbx::D3D11Camera.Pitch, r4Turn
    .endif
    invoke GetAsyncKeyState, VK_NUMPAD3
    .if ax & 8000h
      mov eax, r4Turn
      xor eax, 80000000h
      mov r4Value, eax
      OCall xbx::D3D11Camera.Pitch, r4Value
    .endif
    invoke GetAsyncKeyState, VK_NUMPAD4
    .if ax & 8000h
      OCall xbx::D3D11Camera.Yaw, r4Turn
    .endif
    invoke GetAsyncKeyState, VK_NUMPAD6
    .if ax & 8000h
      mov eax, r4Turn
      xor eax, 80000000h
      mov r4Value, eax
      OCall xbx::D3D11Camera.Yaw, r4Value
    .endif
    invoke GetAsyncKeyState, VK_NUMPAD7
    .if ax & 8000h
      OCall xbx::D3D11Camera.Roll, r4Turn
    .endif
    invoke GetAsyncKeyState, VK_NUMPAD9
    .if ax & 8000h
      mov eax, r4Turn
      xor eax, 80000000h
      mov r4Value, eax
      OCall xbx::D3D11Camera.Roll, r4Value
    .endif
    xor eax, eax
    mov vStep.x, eax
    mov vStep.y, eax
    fld r4Delta
    fmul $CReal4(4.0)
    fstp vStep.z
    invoke GetAsyncKeyState, VK_NUMPAD8
    .if ax & 8000h
      OCall xbx::D3D11Camera.MoveLocal, addr vStep
    .endif
    invoke GetAsyncKeyState, VK_NUMPAD2
    .if ax & 8000h
      xor DWORD ptr vStep.z, 80000000h
      OCall xbx::D3D11Camera.MoveLocal, addr vStep
    .endif
  .endif
  OCall xbx::D3D11Camera.Update, r4Delta
  .if [xsi].bPaused == FALSE
    OCall [xsi].pSkin::D3D11SkinMesh.Update, r4Delta
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnCommand
; Purpose:    Event procedure for WM_COMMAND: File/Setup, the rest goes to D3D11App.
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
  .else
    ACall xsi.OnCommand, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnKeyDown
; Purpose:    Event procedure for WM_KEYDOWN: F1, F2, F3, F5; the rest goes to D3D11App.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method Application.OnKeyDown, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local dNext:DWORD

  SetObject xsi
  mov xax, wParam
  .if eax == VK_F1
    .if [xsi].dCullMode == D3D11_CULL_NONE
      mov [xsi].dCullMode, D3D11_CULL_FRONT             ;Clockwise faces
    .elseif [xsi].dCullMode == D3D11_CULL_FRONT
      mov [xsi].dCullMode, D3D11_CULL_BACK              ;Counterclockwise faces
    .else
      mov [xsi].dCullMode, D3D11_CULL_NONE
    .endif
    OCall xsi.CreateRasterizer
  .elseif eax == VK_F2
    .if [xsi].dFillMode == D3D11_FILL_WIREFRAME
      mov [xsi].dFillMode, D3D11_FILL_SOLID
    .else
      mov [xsi].dFillMode, D3D11_FILL_WIREFRAME
    .endif
    OCall xsi.CreateRasterizer
  .elseif eax == VK_F3
    mov xbx, [xsi].pSkin
    .if [xbx].$Obj(D3D11SkinMesh).dSetCount != 0
      mov eax, [xbx].$Obj(D3D11SkinMesh).dCurrent
      inc eax
      .if eax >= [xbx].$Obj(D3D11SkinMesh).dSetCount
        xor eax, eax
      .endif
      mov dNext, eax
      OCall xbx::D3D11SkinMesh.SetAnimation, dNext, $CReal4(1.0)
    .endif
  .elseif eax == VK_F5
    xor [xsi].bPaused, TRUE
  .else
    ACall xsi.OnKeyDown, wParam, lParam
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ReleaseScene
; Purpose:    Release the scene objects.
; Arguments:  None.
; Return:     Nothing.

Method Application.ReleaseScene, uses xsi
  SetObject xsi
  SAFE_RELEASE_AND_NULLIFY [xsi].pRS
  .if [xsi].pSword != NULL
    Destroy [xsi].pSword
    mov [xsi].pSword, NULL
  .endif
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
; Purpose:    Draw the animated mesh, the sword in its hand and the text.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xdi xsi
  local mWorld:DXMATRIX, mSword:DXMATRIX, mPart:DXMATRIX, pContext:POINTER, pHand:POINTER
  local r4X:REAL4, r4Y:REAL4, r4Z:REAL4

  SetObject xsi
  mov xax, [xsi].pD3D
  m2m pContext, [xax].$Obj(Direct3D11).pContext, xcx
  ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRS
  mov xdi, [xsi].pCamera
  mov xbx, [xsi].pSkin

  ;Center the model, stand it up (the .x file is z-up) and turn it to the camera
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
  invoke DXM_MatrixRotationX, addr mPart, $CReal4(-1.5707963)
  invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr mPart
  invoke DXM_MatrixRotationY, addr mPart, $CReal4(3.1415927)     ;Face the camera
  invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr mPart
  OCall xbx::D3D11SkinMesh.Render, addr mWorld, addr [xdi].$Obj(D3D11Camera).mViewProj

  ;Sword: scaling * rotation * offset in the hand frame * hand frame
  OCall xbx::D3D11SkinMesh.GetFrameMatrix, offset szHand
  .if xax != NULL
    mov pHand, xax
    invoke DXM_MatrixScaling, addr mSword, vSwordScale.x, vSwordScale.y, vSwordScale.z
    invoke DXM_MatrixRotationY, addr mPart, $CReal4(1.5707963)
    invoke DXM_MatrixMultiply, addr mSword, addr mSword, addr mPart
    invoke DXM_MatrixTranslation, addr mPart, $CReal4(2.0), $CReal4(0.0), $CReal4(8.0)
    invoke DXM_MatrixMultiply, addr mSword, addr mSword, addr mPart
    invoke DXM_MatrixMultiply, addr mSword, addr mSword, pHand
    invoke DXM_MatrixMultiply, addr mSword, addr mSword, addr mWorld
    OCall [xsi].pSword::D3D11Mesh.Render, addr mSword, addr [xdi].$Obj(D3D11Camera).mViewProj
  .endif

  OCall xsi.RenderText
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.RenderText
; Purpose:    Draw the information and the key help.
; Arguments:  None.
; Return:     Nothing.

Method Application.RenderText, uses xbx xdi xsi
  local cBuffer[128]:CHR, dTenths:DWORD, dSeconds:DWORD, sdY:SDWORD, pName:POINTER

  SetObject xsi
  mov xbx, [xsi].pFont
  OCall xbx::D3D11Font.BeginText
  mov sdY, 4
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("Use the arrow keys to move the camera"), TEXT_COLOR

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

  mov eax, [xsi].dLineHeight
  add sdY, eax
  mov xdi, [xsi].pSkin
  .if [xdi].$Obj(D3D11SkinMesh).dSetCount != 0
    imul eax, [xdi].$Obj(D3D11SkinMesh).dCurrent, sizeof D3D11S_ANIMSET
    add xax, [xdi].$Obj(D3D11SkinMesh).pSets
    mov xax, [xax].D3D11S_ANIMSET.pName
    .if xax == NULL
      mov xax, $OfsCStrA("(no name)")
    .endif
    mov pName, xax
    invoke wsprintf, addr cBuffer, $OfsCStr("F3: Animation: %hs"), pName
    OCall xbx::D3D11Font.DrawAt, 4, sdY, addr cBuffer, TEXT_COLOR
  .endif

  mov eax, [xsi].dLineHeight
  add sdY, eax
  .if [xsi].dCullMode == D3D11_CULL_NONE
    mov xdi, $OfsCStr("F1: Culling: none")
  .elseif [xsi].dCullMode == D3D11_CULL_FRONT
    mov xdi, $OfsCStr("F1: Culling: clockwise faces")
  .else
    mov xdi, $OfsCStr("F1: Culling: counterclockwise faces")
  .endif
  OCall xbx::D3D11Font.DrawAt, 4, sdY, xdi, TEXT_COLOR

  mov eax, [xsi].dLineHeight
  add sdY, eax
  .if [xsi].dFillMode == D3D11_FILL_SOLID
    mov xdi, $OfsCStr("F2: Fill mode: solid")
  .else
    mov xdi, $OfsCStr("F2: Fill mode: wireframe")
  .endif
  OCall xbx::D3D11Font.DrawAt, 4, sdY, xdi, TEXT_COLOR

  mov eax, [xsi].dLineHeight
  add sdY, eax
  .if [xsi].bPaused != FALSE
    mov xdi, $OfsCStr("F5: Start the animation")
  .else
    mov xdi, $OfsCStr("F5: Stop the animation")
  .endif
  OCall xbx::D3D11Font.DrawAt, 4, sdY, xdi, TEXT_COLOR

  mov eax, [xsi].dLineHeight
  add sdY, eax
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("Numpad: Rotate and move the camera"), TEXT_COLOR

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
