; ==================================================================================================
; Title:      Benchmark.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm CUDA demo: CPU (SSE) versus GPU speed of SAXPY, a sum and a matrix product.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND)            ;Load OOP files and OS related objects

% include &MacPath&fMath.inc

include ..\Common\CudaDriver.inc
include ..\Common\CudaText.inc

;Load or build the following objects
MakeObjects Primer, Stream, WinPrimer, Window, Dialog
MakeObjects WinApp, DlgApp
MakeObjects ..\Common\CudaContext

include Benchmark_Globals.inc                          ;Application globals
include Benchmark_Main.inc                             ;Application object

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
