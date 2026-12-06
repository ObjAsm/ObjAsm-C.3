; ==================================================================================================
; Title:      WriteBitmapToFile.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, December 2026
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup64.inc
TARGET_STR_TYPE = STR_TYPE_WIDE
% include &ObjMemPath&ObjMemWin.cop

ProcName textequ <WriteBitmapToFile>

; --------------------------------------------------------------------------------------------------
; Procedure:  WriteBitmapToFile
; Purpose:    Write a bitmap in the .bmp file format to an open file.
; Arguments:  Arg1: Device context HANDLE. It is only relevant for device dependent bitmaps with
;                   256 colors or less. If NULL, the DC of the screen is used.
;             Arg2: Bitmap HANDLE. The bitmap must not be selected into a DC.
;             Arg3: File HANDLE opened with GENERIC_WRITE access.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

% include &ObjMemPath&Common\WriteBitmapToFile_X.inc

end
