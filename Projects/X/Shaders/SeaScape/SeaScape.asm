; ==================================================================================================
; Title:      SeaScape.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm shader demo: ray marched sea.
;             Shader: Alexander Alekseev aka TDM, 2014 (CC BY-NC-SA 3.0), HLSL reconstruction.
; Notes:      Version C.1.0, December 2026
;               - Initial release. ObjAsm translation of the 2018 Direct3D 9 pixel shader demo.
;               - The host is ..\Common\ShaderApp.inc; the shader is SeaScape.hlsl (resource SHADER).
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND)            ;Load OOP files and OS related objects

include ..\Common\D3D9Shader.inc

;Load or build the following objects
MakeObjects Primer, Stream, WinPrimer, Window
MakeObjects WinApp, SdiApp

include SeaScape_Shared.inc                                 ;Application information
%CStr szAppTitle, "&APP_TITLE"

include ..\Common\ShaderApp.inc                         ;Application object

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
