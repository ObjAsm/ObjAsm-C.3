; ==================================================================================================
; Title:      MStrTrimW.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Split from MStrProcs.inc C.1.4.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
TARGET_STR_TYPE = STR_TYPE_WIDE
% include &ObjMemPath&ObjMemWin.cop
% include &ObjMemPath&Common\MStr_Def.inc

ProcName textequ <MStrTrimW>

; --------------------------------------------------------------------------------------------------
; Procedure:  MStrTrimW
; Purpose:    Get the left & right trimmed MStr of a given MStr.
; Arguments:  Arg1: -> Source MStr.
; Return:     xax -> New left & right trimmed MStr or NULL if failed.
; Note:       Only spaces and TABs are trimmed. The source MStr is not modified.

% include &ObjMemPath&Common\MStrTrim_TX.inc

end
