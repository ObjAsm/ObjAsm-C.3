; ==================================================================================================
; Title:      PathSegmentsToEnvVarsW.asm
; Author:     G. Friedrich
; Version:    C.1.1
; Notes:      Version C.1.1, November 2026
;               - Single pass, segment boundary check, overflow guards.
;             Version C.1.0, June 2025
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc
SysSetup OOP, Lib32, WIDE_STRING, CPU(SSE2, FPU)

ProcName textequ <PathSegmentsToEnvVarsW>

; --------------------------------------------------------------------------------------------------
; Procedure:  PathSegmentsToEnvVarsW
; Purpose:    Replace path segments matching environment variable values in the source string with
;             their environment variable names (%NAME%).
; Arguments:  Arg1: -> Source string.
; Return:     xax -> New replaced string. Should be disposed using StrDispose when no longer needed.

% include &ObjMemPath&Common\PathSegmentsToEnvVars_TX.inc

end
