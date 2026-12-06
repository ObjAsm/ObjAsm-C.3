; ==================================================================================================
; Title:      MStrSize_X.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Split from MStrProcs.inc C.1.4.
;               - Bitness neutral code.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  MStrSize
; Purpose:    Get the used payload byte size (dUsed) of a MStr.
; Arguments:  Arg1: -> Source MStr.
; Return:     eax = Payload byte size (including the ZTC).

.code
align ALIGN_CODE
MStrSize proc pSrcMStrPayload:PSTRING
  ?mov ecx, pSrcMStrPayload
  mov eax, [xcx - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed
  ret
MStrSize endp
