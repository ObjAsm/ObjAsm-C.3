; ==================================================================================================
; Title:      DxSkyBoxDemo.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 07: sky box.
; Notes:      Version 2.0.0, December 2026
;               - Direct3D 11 rewrite of the ObjAsm32 DX_07_SkyBox demo (2007, D3D9).
;               - The settings come from ..\DxSetup.dxs (saved by DX_01_Setup). File/Setup changes
;                 them at runtime. The new settings are not saved.
;               - D3D_SkyBox is replaced by D3D11SkyBox. The Alpine textures come from ObjAsm\Resources\BMP.
;               - Keys:
;                   Up / Down       pitch the camera
;                   Left / Right    yaw
;                   PgUp / PgDn     roll
;                   F1              culling: none, clockwise faces, counterclockwise faces
;                   F2              solid / wireframe
;                   F5              stop / start the animation
;                   F6              create the device and the scene again (was: D3D9 device reset)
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

include DxSkyBoxDemo_Shared.inc                            ;Application information
%CStr szAppTitle, "&APP_TITLE"
CStr szSetupFile, "..\DxSetup.dxs"                     ;Saved by DX_01_Setup
CStr szSkyFront, "..\..\..\..\Resources\BMP\Alpine_256x256_Front.bmp"  ;Relative to the executable
CStr szSkyBack,  "..\..\..\..\Resources\BMP\Alpine_256x256_Back.bmp"
CStr szSkyRight, "..\..\..\..\Resources\BMP\Alpine_256x256_Right.bmp"
CStr szSkyLeft,  "..\..\..\..\Resources\BMP\Alpine_256x256_Left.bmp"
CStr szSkyUp,    "..\..\..\..\Resources\BMP\Alpine_256x256_Up.bmp"
CStr szSkyDown,  "..\..\..\..\Resources\BMP\Alpine_256x256_Down.bmp"

D3DAPP_WIDTH    equ   600
D3DAPP_HEIGHT   equ   450

include ..\Common\DialogDX11Setup.inc
include ..\Common\Direct3D11.inc
include ..\Common\D3D11Font.inc
include ..\Common\D3D11Camera.inc
include ..\Common\D3D11SkyBox.inc
include ..\Common\D3D11App.inc

.const
vEye        DXVECTOR3   {0.0, 0.0, 0.0}
vLookAt     DXVECTOR3   {0.0, 0.0, 8.0}
vUpDir      DXVECTOR3   {0.0, 1.0, 0.0}

TEXT_COLOR  equ   0FFFFFFFFh

.data
Setup       D3D11_SETUP   {}                            ;Current settings


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Camera inside a sky box.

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
  DefineVariable    pSkyBox,        $ObjPtr(D3D11SkyBox), NULL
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
; Purpose:    Create the font, the camera, the mesh and the rasterizer state.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xdi xsi
  local cPaths[6*MAX_PATH]:CHR, pPaths[6]:POINTER, hDC:HDC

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
  m2m [xdi].$Obj(D3D11Camera).r4FOV, $CReal4(0.5), eax

  ;Sky box textures
  lea xax, cPaths
  mov pPaths[0*sizeof(POINTER)], xax
  invoke DX_ModulePath, pPaths[0*sizeof(POINTER)], offset szSkyFront
  lea xax, cPaths[1*MAX_PATH*sizeof(CHR)]
  mov pPaths[1*sizeof(POINTER)], xax
  invoke DX_ModulePath, pPaths[1*sizeof(POINTER)], offset szSkyBack
  lea xax, cPaths[2*MAX_PATH*sizeof(CHR)]
  mov pPaths[2*sizeof(POINTER)], xax
  invoke DX_ModulePath, pPaths[2*sizeof(POINTER)], offset szSkyRight
  lea xax, cPaths[3*MAX_PATH*sizeof(CHR)]
  mov pPaths[3*sizeof(POINTER)], xax
  invoke DX_ModulePath, pPaths[3*sizeof(POINTER)], offset szSkyLeft
  lea xax, cPaths[4*MAX_PATH*sizeof(CHR)]
  mov pPaths[4*sizeof(POINTER)], xax
  invoke DX_ModulePath, pPaths[4*sizeof(POINTER)], offset szSkyUp
  lea xax, cPaths[5*MAX_PATH*sizeof(CHR)]
  mov pPaths[5*sizeof(POINTER)], xax
  invoke DX_ModulePath, pPaths[5*sizeof(POINTER)], offset szSkyDown
  mov xdi, $New(D3D11SkyBox)
  mov [xsi].pSkyBox, xdi
  OCall xdi::D3D11SkyBox.Init, xsi, xbx, addr pPaths
  .if eax == FALSE
    invoke MessageBox, [xsi].hWnd, $OfsCStr("The sky box textures could not be loaded."), \
                       offset szAppTitle, MB_OK or MB_ICONERROR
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
; Purpose:    Read the camera keys and move the camera.
; Arguments:  Arg1: Time since the last frame in seconds.
; Return:     Nothing.

Method Application.Move, uses xbx xdi xsi, r4Delta:REAL4
  local r4Value:REAL4

  SetObject xsi
  mov xbx, [xsi].pCamera
  invoke GetForegroundWindow
  .if xax == [xsi].hWnd
    ;Pitch: Down = look down
    xor edi, edi
    invoke GetAsyncKeyState, VK_DOWN
    .if ax & 8000h
      inc edi
    .endif
    invoke GetAsyncKeyState, VK_UP
    .if ax & 8000h
      dec edi
    .endif
    .if edi != 0
      m2m r4Value, $CReal4(3.0), eax                    ;Radians / s^2
      .if SDWORD ptr edi < 0
        xor DWORD ptr r4Value, 80000000h                ;Negate
      .endif
      m2m [xbx].$Obj(D3D11Camera).vRotAcc.x, r4Value, eax
      or [xbx].$Obj(D3D11Camera).dFlags, CAM_ROT_ACTING
    .endif
    ;Yaw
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
      m2m r4Value, $CReal4(3.0), eax
      .if SDWORD ptr edi < 0
        xor DWORD ptr r4Value, 80000000h
      .endif
      m2m [xbx].$Obj(D3D11Camera).vRotAcc.y, r4Value, eax
      or [xbx].$Obj(D3D11Camera).dFlags, CAM_ROT_ACTING
    .endif
    ;Roll
    xor edi, edi
    invoke GetAsyncKeyState, VK_PRIOR
    .if ax & 8000h
      inc edi
    .endif
    invoke GetAsyncKeyState, VK_NEXT
    .if ax & 8000h
      dec edi
    .endif
    .if edi != 0
      m2m r4Value, $CReal4(3.0), eax
      .if SDWORD ptr edi < 0
        xor DWORD ptr r4Value, 80000000h
      .endif
      m2m [xbx].$Obj(D3D11Camera).vRotAcc.z, r4Value, eax
      or [xbx].$Obj(D3D11Camera).dFlags, CAM_ROT_ACTING
    .endif
  .endif
  OCall xbx::D3D11Camera.Update, r4Delta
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
; Purpose:    Event procedure for WM_KEYDOWN: F1, F2, F5; the rest goes to D3D11App.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method Application.OnKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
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
  .elseif eax == VK_F5
    xor [xsi].bPaused, TRUE
  .elseif eax == VK_F6
    OCall xsi.Recreate, offset Setup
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
  .if [xsi].pSkyBox != NULL
    Destroy [xsi].pSkyBox
    mov [xsi].pSkyBox, NULL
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
; Purpose:    Draw the tiger if it is inside the view frustum, then the text.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xsi
  local pContext:POINTER

  SetObject xsi
  mov xax, [xsi].pD3D
  m2m pContext, [xax].$Obj(Direct3D11).pContext, xcx
  ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRS
  OCall [xsi].pSkyBox::D3D11SkyBox.Render, [xsi].pCamera
  ICall pContext::ID3D11DeviceContext.RSSetState, NULL
  OCall xsi.RenderText
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.RenderText
; Purpose:    Draw the information and the key help.
; Arguments:  None.
; Return:     Nothing.

Method Application.RenderText, uses xbx xdi xsi
  local cBuffer[128]:CHR, dTenths:DWORD, dSeconds:DWORD, sdY:SDWORD

  SetObject xsi
  mov xbx, [xsi].pFont
  OCall xbx::D3D11Font.BeginText
  mov sdY, 4
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("Use the arrow keys and PgUp / PgDn to rotate the camera"), \
                                 TEXT_COLOR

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
  OCall xbx::D3D11Font.DrawAt, 4, sdY, $OfsCStr("F6: Create the device again"), TEXT_COLOR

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
