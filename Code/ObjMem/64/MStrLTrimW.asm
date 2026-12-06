; ==================================================================================================
; Title:      MStrLTrimW.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Split from MStrProcs.inc C.1.4.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup64.inc
TARGET_STR_TYPE = STR_TYPE_WIDE
% include &ObjMemPath&ObjMemWin.cop
% include &ObjMemPath&Common\MStr_Def.inc

ProcName textequ <MStrLTrimW>

; --------------------------------------------------------------------------------------------------
; Procedure:  MStrLTrimW
; Purpose:    Get the left trimmed MStr of a given MStr.
; Arguments:  Arg1: -> Source MStr.
; Return:     xax -> New left trimmed MStr or NULL if failed.
; Note:       Only spaces and TABs are trimmed. The source MStr is not modified.

% include &ObjMemPath&Common\MStrLTrim_TX.inc

end
