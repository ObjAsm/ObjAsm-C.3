; ==================================================================================================
; Title:      NetDownloadFileA.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, December 2026
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
TARGET_STR_TYPE = STR_TYPE_ANSI
% include &ObjMemPath&ObjMemWin.cop

ProcName textequ <NetDownloadFileA>

; --------------------------------------------------------------------------------------------------
; Procedure:  NetDownloadFileA
; Purpose:    Download the content of an URL into a local file. An existing file is overwritten.
; Arguments:  Arg1: -> ANSI URL (http, https or ftp).
;             Arg2: -> ANSI file name.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

% include &ObjMemPath&Common\NetDownloadFile_TX.inc

end
