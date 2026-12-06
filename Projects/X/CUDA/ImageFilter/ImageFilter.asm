; ==================================================================================================
; Title:      ImageFilter.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm CUDA demo: image filters computed on the GPU.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND)            ;Load OOP files and OS related objects

GDIPVER equ 0100h                                       ;GDI+ 1.0 is enough

% include &MacPath&fMath.inc
% include &COMPath&COM.inc
% include &IncPath&Windows\commdlg.inc
% include &IncPath&Windows\shellapi.inc
% include &IncPath&Windows\GdiplusPixelFormats.inc
% include &IncPath&Windows\GdiplusInit.inc
% include &IncPath&Windows\GdiplusEnums.inc
% include &IncPath&Windows\GdiplusGpStubs.inc
% include &IncPath&Windows\GdiplusImaging.inc
% include &IncPath&Windows\GdiPlusFlat.inc

% includelib &LibPath&Windows\ComDlg32.lib
% includelib &LibPath&Windows\Shell32.lib
% includelib &LibPath&Windows\GdiPlus.lib

include ..\Common\CudaDriver.inc
include ..\Common\CudaText.inc
include ..\Common\CudaDib.inc

;Load or build the following objects
MakeObjects Primer, Stream, WinPrimer, Window
MakeObjects WinApp, SdiApp
MakeObjects ..\Common\CudaContext

include ImageFilter_Globals.inc                         ;Application globals
include ImageFilter_Main.inc                            ;Application object

.code
start proc                                              ;Program entry point
  SysInit                                               ;Runtime initialization of OOP model

  OCall $ObjTmpl(Application)::Application.Init         ;Initialize application
  OCall $ObjTmpl(Application)::Application.Run          ;Execute application
  OCall $ObjTmpl(Application)::Application.Done         ;Finalize application

  SysDone                                               ;Runtime finalization of the OOP model
  invoke ExitProcess, 0                                 ;Exit program returning 0 to the OS
start endp

end
