; ==================================================================================================
; Title:      StrSizeW_SSE2.asm
; Author:     G. Friedrich
; Version:    C.3.0
; Notes:      Version C.1.0, October 2017
;               - Initial release.
;             Version C.2.0, May 2026
;               - ~30% faster than C.1.0 on typical workloads.
;             Version C.3.0, December 2026
;               - Real SSE2 code (16 byte aligned blocks).
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup64.inc
TARGET_STR_TYPE = STR_TYPE_WIDE
% include &ObjMemPath&ObjMemWin.cop
TARGET_CPU_SIMD_FEATURES = CPU_FEATURE_SIMD_SSE2

ProcName textequ <StrSizeW_SSE2>

; --------------------------------------------------------------------------------------------------
; Procedure:  StrSizeW_SSE2
; Purpose:    Determine the size of a WIDE string including the ZTC.
; Arguments:  Arg1: -> WIDE string.
; Return:     eax = String size in BYTEs including the zero terminating character.

% include &ObjMemPath&Common\StrSize_SSE2_TX.inc

end
