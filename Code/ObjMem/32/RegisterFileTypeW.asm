; ==================================================================================================
; Title:      RegisterFileTypeW.asm
; Author:     G. Friedrich
; Version:    C.1.1
; Notes:      Version C.1.1, November 2026
;               - pDescription = NULL handled, per-user registration, error code returned.
;             Version C.1.0, June 2025
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc
SysSetup OOP, Lib32, WIDE_STRING, CPU(SSE2, FPU)
% include &IncPath&Windows\Shlobj.inc

ProcName textequ <RegisterFileTypeW>

; --------------------------------------------------------------------------------------------------
; Procedure:  RegisterFileTypeW
; Purpose:    Register a file extension on the OS with an application (current user).
; Arguments:  Arg1: -> File extension, inclusive '.'.
;             Arg2: -> Programmatic application ID string.
;             Arg3: -> Programmatic application ID description string. Can be NULL.
;             Arg4: -> Application full file name.
; Return:     eax = ERROR_SUCCESS or Win32 error code.

% include &ObjMemPath&Common\RegisterFileType_TX.inc

end
