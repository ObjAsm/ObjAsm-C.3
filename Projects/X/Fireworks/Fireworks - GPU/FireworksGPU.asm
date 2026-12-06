; ==================================================================================================
; Title:      FireworksGPU.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm Fireworks demo, rendered on the GPU with Direct3D 9 pixel shaders.
; Notes:      Version C.1.0, December 2026
;               - Initial release. The simulation is the one of
;                 ..\Fireworks - SSE2\Fireworks.inc; blur, flash and display run on
;                 the GPU (FireworksGPU.hlsl, resource SHADER).
;               - The D3D9 declarations are shared with the shader demos:
;                 ..\..\Shaders\Common\D3D9Shader.inc.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND)   ;Load OOP files and OS related objects

% include &MacPath&fMath.inc                            ;Include coprocessor math macros
include ..\..\Shaders\Common\D3D9Shader.inc

;Load or build the following objects
MakeObjects Primer, Stream, WinPrimer, Window
MakeObjects WinApp, SdiApp

include FireworksGPU_Shared.inc                         ;Application information
%CStr szAppTitle, "&APP_TITLE"

include FireworksGPU_Main.inc                           ;Application object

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
