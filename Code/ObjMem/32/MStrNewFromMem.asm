; ==================================================================================================
; Title:      MStrNewFromMem.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Split from MStrProcs.inc C.1.4.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
TARGET_STR_TYPE = STR_TYPE_ANSI
% include &ObjMemPath&ObjMemWin.cop
% include &ObjMemPath&Common\MStr_Def.inc

; --------------------------------------------------------------------------------------------------
; Procedure:  MStrNewFromMem
; Purpose:    Create a new dynamic MStr and copy the content pointed to by pMem to the payload.
; Arguments:  Arg1: Minimal payload size.
;             Arg2: -> Source memory or NULL (payload is not initialized, but dUsed = Arg3).
;             Arg3: Source memory size. In case of a regular string, include the ZTC in the count.
; Return:     xax -> New MemBlock.bPayload or NULL if failed.
; Note:       The free payload space is at least MEMBLOCK_PAYLOAD_GRANULARITY bytes beyond
;             the requested size (see MemBlockAlloc_X).

% include &ObjMemPath&Common\MStrNewFromMem_X.inc

end
