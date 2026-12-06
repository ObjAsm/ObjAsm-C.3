; ==================================================================================================
; Title:      MemBlockClone.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
% include &ObjMemPath&ObjMemWin.cop
% include &MacPath&MemBlock.inc

ProcName textequ <MemBlockClone>

; --------------------------------------------------------------------------------------------------
; Procedure:  MemBlockClone
; Purpose:    Clone a MemBlock.
; Arguments:  Arg1: -> MemBlock.bPayload
; Return:     eax -> Cloned MemBlock.bPayload or NULL if failed.
; Note:       MemBlockHeader.wFlags are set to MBF_DYNAMIC or MBF_WRITABLE.

% include &ObjMemPath&Common\\MemBlockClone_X.inc

end
