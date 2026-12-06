; ==================================================================================================
; Title:      GridViewControl.asm
; Author:     G. Friedrich
; Version:    1.0.0
; Purpose:    ObjAsm GridView Control Application.
;             Two independent GridView instances with all editable cell types, color schemes,
;             sorting, 10000 rows and per monitor DPI awareness.
; Notes:      Version 1.0.0, December 2026
;               - Initial release.
;             Build it as WIN32 or WIN64 and as ANSI_STRING or WIDE_STRING to test all variants.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND)

% includelib &LibPath&Windows\shell32.lib
% includelib &LibPath&Windows\Comctl32.lib
% includelib &LibPath&Windows\Comdlg32.lib
% includelib &LibPath&Windows\UxTheme.lib

% include &IncPath&Windows\CommCtrl.inc
% include &IncPath&Windows\CommDlg.inc

;Load or build the following objects
MakeObjects Primer, Stream, WinPrimer
MakeObjects Window, Button, Hyperlink, Dialog, DialogModal, DialogAbout
MakeObjects WinApp, SdiApp
MakeObjects GridView

include GridViewControl_Globals.inc
include GridViewControl_Main.inc

.code
start proc
  SysInit
  DbgClearAll

  ;Per monitor DPI awareness V2 (Windows 10 1703+), loaded dynamically
  invoke GetModuleHandle, $OfsCStr("user32.dll")
  .if xax != 0
    invoke GetProcAddress, xax, offset szSetDpiAwarenessCtx
    .if xax != NULL
      mov pSetDpiAwarenessCtx, xax
      invoke pSetDpiAwarenessCtx, DPI_AWARENESS_CTX_PER_MONITOR_V2
    .endif
  .endif

  OCall $ObjTmpl(Application)::Application.Init
  OCall $ObjTmpl(Application)::Application.Run
  OCall $ObjTmpl(Application)::Application.Done

  SysDone
  invoke ExitProcess, 0
start endp

end
