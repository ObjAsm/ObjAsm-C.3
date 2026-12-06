; ==================================================================================================
; Title:      MStrLengthW.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Split from MStrProcs.inc C.1.4.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
TARGET_STR_TYPE = STR_TYPE_WIDE
% include &ObjMemPath&ObjMemWin.cop
% include &ObjMemPath&Common\MStr_Def.inc

ProcName textequ <MStrLengthW>

; --------------------------------------------------------------------------------------------------
; Procedure:  MStrLengthW
; Purpose:    Get the payload String length of a MStr.
; Arguments:  Arg1: -> Source MStr.
; Return:     eax = Payload String character count (NOT including the ZTC).

% include &ObjMemPath&Common\MStrLength_TX.inc

end
