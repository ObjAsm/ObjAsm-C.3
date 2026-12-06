; ==================================================================================================
; Title:      MemBlockAlloc.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
% include &ObjMemPath&ObjMemWin.cop
% include &MacPath&MemBlock.inc

ProcName textequ <MemBlockAlloc>

; --------------------------------------------------------------------------------------------------
; Procedure:  MemBlockAlloc
; Purpose:    Allocate a MemBlock with a given payload size.
; Arguments:  Arg1: Minimum payload size in bytes (<= MEMBLOCK_MAX_PAYLOAD_SIZE).
; Return:     eax -> MemBlock.bPayload or NULL if allocation failed.
; Note:       The allocated memory size is a multiple of HEAP_ALLOC_GRANULARITY, the payload is
;             aligned to MEMBLOCK_PAYLOAD_ALIGNMENT and the free space in the payload is at least
;             MEMBLOCK_PAYLOAD_GRANULARITY bytes beyond the requested size.
;             wFlags = MBF_DYNAMIC or MBF_WRITABLE, dUsed = 0.

% include &ObjMemPath&Common\\MemBlockAlloc_X.inc

end
