; ==================================================================================================
; Title:      StrLowerW_SCL.asm
; Author:     G. Friedrich
; Version:    C.2.1
; Notes:      Version C.1.0, October 2017
;               - Initial release.
;             Version C.2.0, November 2023
;               - Speedup using a lookup table.
;             Version C.2.1, December 2026
;               - Renamed from StrLowerW, SIMD variants added.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
TARGET_STR_TYPE = STR_TYPE_WIDE
% include &ObjMemPath&ObjMemWin.cop

ProcName textequ <StrLowerW_SCL>

; --------------------------------------------------------------------------------------------------
; Procedure:  StrLowerW_SCL
; Purpose:    Convert all WIDE string characters into lowercase.
; Arguments:  Arg1: -> Source WIDE string.
; Return:     eax -> String.

% include &ObjMemPath&Common\StrLower_TX.inc

end
