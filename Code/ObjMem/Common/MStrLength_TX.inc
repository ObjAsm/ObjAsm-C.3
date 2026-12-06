; ==================================================================================================
; Title:      MStrLength_TX.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Split from MStrProcs.inc C.1.4.
;               - Bitness neutral code.
;               - String type neutral code (ProcName is set by the including module).
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  MStrLength
; Purpose:    Get the payload String length of a MStr.
; Arguments:  Arg1: -> Source MStr.
; Return:     eax = Payload String character count (NOT including the ZTC).

.code
align ALIGN_CODE
ProcName proc pSrcMStrPayload:PSTRING
  ?mov ecx, pSrcMStrPayload
  mov eax, [xcx - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed
  .if eax >= sizeof(CHR)
    sub eax, sizeof(CHR)
  if TARGET_STR_TYPE eq STR_TYPE_WIDE
    shr eax, 1                                          ;Bytes => chars
  endif
  .else
    xor eax, eax                                        ;dUsed = 0, or 1 with WIDE strings
  .endif
  ret
ProcName endp
