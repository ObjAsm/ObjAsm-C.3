; ==================================================================================================
; Title:      SaveBitmapAsFileW.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, December 2026
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup64.inc
TARGET_STR_TYPE = STR_TYPE_WIDE
% include &ObjMemPath&ObjMemWin.cop

ProcName textequ <SaveBitmapAsFileW>

; --------------------------------------------------------------------------------------------------
; Procedure:  SaveBitmapAsFileW
; Purpose:    Save a bitmap as a .bmp file. An existing file is overwritten.
; Arguments:  Arg1: Device context HANDLE. It is only relevant for device dependent bitmaps with
;                   256 colors or less. If NULL, the DC of the screen is used.
;             Arg2: Bitmap HANDLE. The bitmap must not be selected into a DC.
;             Arg3: -> WIDE file name.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

% include &ObjMemPath&Common\SaveBitmapAsFile_TX.inc

end
