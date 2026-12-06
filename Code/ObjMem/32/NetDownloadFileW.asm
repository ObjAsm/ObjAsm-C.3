; ==================================================================================================
; Title:      NetDownloadFileW.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, December 2026
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
TARGET_STR_TYPE = STR_TYPE_WIDE
% include &ObjMemPath&ObjMemWin.cop

ProcName textequ <NetDownloadFileW>

; --------------------------------------------------------------------------------------------------
; Procedure:  NetDownloadFileW
; Purpose:    Download the content of an URL into a local file. An existing file is overwritten.
; Arguments:  Arg1: -> WIDE URL (http, https or ftp).
;             Arg2: -> WIDE file name.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

% include &ObjMemPath&Common\NetDownloadFile_TX.inc

end
