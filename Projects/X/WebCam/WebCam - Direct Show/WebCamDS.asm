; ==================================================================================================
; Title:      WebCamDS.asm
; Author:     G. Friedrich
; Version:    1.0.0
; Purpose:    ObjAsm WebCam Application using DirectShow.
; Notes:      Version 1.0.0, December 2026
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND)            ; Load OOP files and OS related objects

% include &COMPath&COM.inc                              ;COM basic support
% include &IncPath&Windows\oaidl.inc
% include &IncPath&Windows\ocidl.inc
% include &IncPath&Windows\OleCtl.inc

% includelib &LibPath&Windows\shell32.lib
% includelib &LibPath&Windows\shlwapi.lib
% includelib &LibPath&Windows\Ole32.lib
% includelib &LibPath&Windows\OleAut32.lib
% includelib &LibPath&Windows\quartz.lib

; Load or build the following objects
MakeObjects Primer, Stream, WinPrimer, Window, Button, Hyperlink
MakeObjects Dialog, DialogModal, DialogAbout
MakeObjects WinApp, SdiApp

include WebCamDS_Globals.inc                            ;Application globals
include WebCamDS_DShow.inc                              ;DirectShow definitions
include WebCamDS_Camera.inc                             ;Camera object
include WebCamDS_Main.inc                               ;Application object

.code
start proc                                              ;Program entry point
  SysInit                                               ;Runtime initialization of OOP model

  invoke CoInitializeEx, NULL, COINIT_APARTMENTTHREADED
  .if SUCCEEDED(eax)
    OCall $ObjTmpl(Application)::Application.Init       ;Initialize application
    OCall $ObjTmpl(Application)::Application.Run        ;Execute application
    OCall $ObjTmpl(Application)::Application.Done       ;Finalize application
    invoke CoUninitialize
  .endif

  SysDone                                               ;Runtime finalization of the OOP model
  invoke ExitProcess, 0                                 ;Exit program returning 0 to the OS
start endp

end
