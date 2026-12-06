; ==================================================================================================
; Title:      MStrCatChrA.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Split from MStrProcs.inc C.1.4.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
TARGET_STR_TYPE = STR_TYPE_ANSI
% include &ObjMemPath&ObjMemWin.cop
% include &ObjMemPath&Common\MStr_Def.inc

ProcName textequ <MStrCatChrA>

; --------------------------------------------------------------------------------------------------
; Procedure:  MStrCatChrA
; Purpose:    Concatenate a char to a MStr.
; Arguments:  Arg1: -> Destination MStr.
;             Arg2: Character.
; Return:     xax -> Updated/New MemBlock.bPayload or NULL if failed.
; Note:       See MStrCat.

% include &ObjMemPath&Common\MStrCatChr_TX.inc

end
