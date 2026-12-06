; ==================================================================================================
; Title:      StrLowerW_SSE2.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, December 2026
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup64.inc
TARGET_STR_TYPE = STR_TYPE_WIDE
% include &ObjMemPath&ObjMemWin.cop
TARGET_CPU_SIMD_FEATURES = CPU_FEATURE_SIMD_SSE2

ProcName textequ <StrLowerW_SSE2>

; --------------------------------------------------------------------------------------------------
; Procedure:  StrLowerW_SSE2
; Purpose:    Convert all WIDE string characters into lowercase.
; Arguments:  Arg1: -> Source WIDE string.
; Return:     rax -> String.

% include &ObjMemPath&Common\StrLower_SSE2_TX.inc

end
