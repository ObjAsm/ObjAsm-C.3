; ==================================================================================================
; Title:      NetReadUrlToFile.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, December 2026
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
TARGET_STR_TYPE = STR_TYPE_WIDE
% include &ObjMemPath&ObjMemWin.cop

ProcName textequ <NetReadUrlToFile>

; --------------------------------------------------------------------------------------------------
; Procedure:  NetReadUrlToFile
; Purpose:    Read all data of an open URL and write it to an open file.
; Arguments:  Arg1: URL HANDLE returned by InternetOpenUrl, FtpOpenFile or HttpOpenRequest.
;             Arg2: File HANDLE opened with GENERIC_WRITE access.
;             Arg3: Expected number of BYTEs (low DWORD). Use 0 if it is unknown.
; Return:     eax = TRUE if all data was transferred, otherwise FALSE.

% include &ObjMemPath&Common\NetReadUrlToFile_X.inc

end
