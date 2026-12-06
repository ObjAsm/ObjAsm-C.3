; ==================================================================================================
; Title:      DxTextDemo.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 02: text output.
; Notes:      Version 2.0.0, December 2026
;               - Direct3D 11 rewrite of the ObjAsm32 DX_02_Text demo (November 2004, D3D9).
;               - The settings come from ..\DxSetup.dxs (saved by DX_01_Setup). Without that file,
;                 the defaults of D3D11Setup_Default are used.
;               - ID3DXFont is replaced by D3D11Font: a texture atlas of a GDI font.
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

include DxTextDemo_Shared.inc                           ;Application information
%CStr szAppTitle, "&APP_TITLE"
CStr szSetupFile, "..\DxSetup.dxs"                     ;Saved by DX_01_Setup

D3DAPP_WIDTH    equ   500
D3DAPP_HEIGHT   equ   350

include ..\Common\Direct3D11.inc
include ..\Common\D3D11Font.inc
include ..\Common\D3D11App.inc


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Text output demo.

Object Application,, D3D11App
  RedefineMethod    CreateScene
  RedefineMethod    ReleaseScene
  RedefineMethod    Render

  DefineVariable    pFont,          $ObjPtr(D3D11Font),   NULL
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateScene
; Purpose:    Create the font: Arial bold, 60 pixels.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xsi
  SetObject xsi
  mov xbx, $New(D3D11Font)
  mov [xsi].pFont, xbx
  OCall xbx::D3D11Font.Init, xsi, [xsi].pD3D, $OfsCStr("Arial"), 60, FW_BOLD
  .if FAILED(eax)
    xor eax, eax
  .else
    mov eax, TRUE
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ReleaseScene
; Purpose:    Release the font.
; Arguments:  None.
; Return:     Nothing.

Method Application.ReleaseScene, uses xsi
  SetObject xsi
  .if [xsi].pFont != NULL
    Destroy [xsi].pFont
    mov [xsi].pFont, NULL
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Render
; Purpose:    Draw the texts.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xsi
  local DrwRct:RECT

  SetObject xsi
  mov xbx, [xsi].pFont
  OCall xbx::D3D11Font.BeginText
  OCall xbx::D3D11Font.DrawAt, 200, 150, $OfsCStr("Hello..."), 0FFFF0000h
  OCall xbx::D3D11Font.DrawAt, 110, 220, $OfsCStr("Say goodbye"), 0FF0000FFh
  ;Opaque
  invoke SetRect, addr DrwRct, 10, 10, 350, 200
  OCall xbx::D3D11Font.Draw, $OfsCStr("Hello again..."), addr DrwRct, 0, 0FF00FF00h
  ;Transparent, slightly shifted
  invoke SetRect, addr DrwRct, 15, 15, 350, 200
  OCall xbx::D3D11Font.Draw, $OfsCStr("Hello again..."), addr DrwRct, 0, 4000FF00h
  OCall xbx::D3D11Font.EndText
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
