; ==================================================================================================
; Title:      StrUpperW_SCL.asm
; Author:     G. Friedrich
; Version:    C.2.1
; Notes:      Version C.1.0, October 2017
;               - Initial release.
;             Version C.2.0, November 2023
;               - Speedup using a lookup table.
;             Version C.2.1, December 2026
;               - Renamed from StrUpperW, SIMD variants added.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup64.inc
TARGET_STR_TYPE = STR_TYPE_WIDE
% include &ObjMemPath&ObjMemWin.cop

ProcName textequ <StrUpperW_SCL>

; --------------------------------------------------------------------------------------------------
; Procedure:  StrUpperW_SCL
; Purpose:    Convert all WIDE string characters into uppercase.
; Arguments:  Arg1: -> Source WIDE string.
; Return:     rax -> String.

% include &ObjMemPath&Common\StrUpper_TX.inc

end
