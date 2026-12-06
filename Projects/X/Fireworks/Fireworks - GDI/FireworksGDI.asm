; ==================================================================================================
; Title:      FireworksGDI.asm
; Author:     G. Friedrich
; Version:    1.2.0
; Purpose:    ObjAsm Fireworks demo, blur and flash with MMX and x87 (original 2006 code).
; Notes:      Version 1.2.0, December 2026
;             - GDI variant: the application and the features of Fireworks - SSE2, but the
;               original MMX blur and MMX / x87 flash of version 1.0.0.
;             Version 1.0.0, July 2006
;             - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND)  ;Load OOP files and OS related objects

% include &MacPath&fMath.inc                            ;Include coprocessor math macros
% include &MacPath&StringF.inc

% includelib &LibPath&Windows\Shell32.lib
% includelib &LibPath&Windows\Winmm.lib                 ;timeBeginPeriod / timeEndPeriod

;Load or build the following objects
MakeObjects Primer, Stream
MakeObjects WinPrimer, Window, Button, Hyperlink
MakeObjects Dialog, DialogModal, DialogAbout
MakeObjects WinApp, SdiApp, StopWatch
MakeObjects .\Fireworks

.code
include FireworksGDI_Globals.inc                         ;Include application globals
include FireworksGDI_Main.inc                            ;Include Application object

start proc                                              ;Program entry point
  SysInit                                               ;Runtime initialization of OOP model

  OCall $ObjTmpl(Application)::Application.Init         ;Initialize the object data
  OCall $ObjTmpl(Application)::Application.Run          ;Execute the application
  OCall $ObjTmpl(Application)::Application.Done         ;Finalize it

  SysDone                                               ;Runtime finalization of the OOP model
  invoke ExitProcess, 0                                 ;Exit program returning 0 to the OS
start endp

end
