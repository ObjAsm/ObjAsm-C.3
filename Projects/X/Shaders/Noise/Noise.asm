; ==================================================================================================
; Title:      Noise.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm shader demo: scrolling value noise.
;             Shader: abreojosensamblador.net, 2018.
; Notes:      Version C.1.0, December 2026
;               - Initial release. ObjAsm translation of the 2018 Direct3D 9 pixel shader demo.
;               - The host is ..\Common\ShaderApp.inc; the shader is Noise.hlsl (resource SHADER).
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND)            ;Load OOP files and OS related objects

include ..\Common\D3D9Shader.inc

;Load or build the following objects
MakeObjects Primer, Stream, WinPrimer, Window
MakeObjects WinApp, SdiApp

include Noise_Shared.inc                                 ;Application information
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
