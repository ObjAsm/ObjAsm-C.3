; ==================================================================================================
; Title:      StrUpperA_SCL.asm
; Author:     G. Friedrich
; Version:    C.2.1
; Notes:      Version C.1.0, October 2017
;               - Initial release.
;             Version C.2.0, November 2023
;               - Speedup using a lookup table.
;             Version C.2.1, December 2026
;               - Renamed from StrUpperA, SIMD variants added.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
TARGET_STR_TYPE = STR_TYPE_ANSI
% include &ObjMemPath&ObjMemWin.cop

ProcName textequ <StrUpperA_SCL>

; --------------------------------------------------------------------------------------------------
; Procedure:  StrUpperA_SCL
; Purpose:    Convert all ANSI string characters into uppercase.
; Arguments:  Arg1: -> Source ANSI string.
; Return:     eax -> String.

% include &ObjMemPath&Common\StrUpper_TX.inc

end
