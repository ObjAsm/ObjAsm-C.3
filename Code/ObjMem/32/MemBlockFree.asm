; ==================================================================================================
; Title:      MemBlockFree.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
% include &ObjMemPath&ObjMemWin.cop
% include &MacPath&MemBlock.inc

ProcName textequ <MemBlockFree>

; --------------------------------------------------------------------------------------------------
; Procedure:  MemBlockFree
; Purpose:    Deallocate a MemBlock.
; Arguments:  Arg1: -> MemBlock.bPayload or NULL (no operation).
; Return:     Nothing.

% include &ObjMemPath&Common\\MemBlockFree_X.inc

end
