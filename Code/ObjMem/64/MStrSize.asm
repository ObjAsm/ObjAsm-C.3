; ==================================================================================================
; Title:      MStrSize.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Split from MStrProcs.inc C.1.4.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup64.inc
TARGET_STR_TYPE = STR_TYPE_ANSI
% include &ObjMemPath&ObjMemWin.cop
% include &ObjMemPath&Common\MStr_Def.inc

; --------------------------------------------------------------------------------------------------
; Procedure:  MStrSize
; Purpose:    Get the used payload byte size (dUsed) of a MStr.
; Arguments:  Arg1: -> Source MStr.
; Return:     eax = Payload byte size (including the ZTC).

% include &ObjMemPath&Common\MStrSize_X.inc

end
