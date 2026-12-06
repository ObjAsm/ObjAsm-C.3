; ==================================================================================================
; Title:      MStrLTrim_TX.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Split from MStrProcs.inc C.1.4.
;               - Bitness neutral code.
;               - String type neutral code (ProcName is set by the including module).
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  MStrLTrim
; Purpose:    Get the left trimmed MStr of a given MStr.
; Arguments:  Arg1: -> Source MStr.
; Return:     xax -> New left trimmed MStr or NULL if failed.
; Note:       Only spaces and TABs are trimmed. The source MStr is not modified.

.code
align ALIGN_CODE
ProcName proc pSrcMStrPayload:PSTRING
  $$ChrReg textequ $SubReg(eax, sizeof(CHR))

if TARGET_BITNESS eq 32
  mov edx, pSrcMStrPayload
else
  mov rdx, rcx
endif
  mov ecx, [xdx - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed
  sub ecx, sizeof(CHR)                                  ;Exclude the ZTC
  .if CARRY?
    xor ecx, ecx
  .endif
  add xcx, xdx                                          ;xcx -> ZTC (end)
@@:
  cmp xdx, xcx
  jae @F                                                ;End reached
  mov $$ChrReg, [xdx]
  .if $$ChrReg == ' ' || $$ChrReg == TAB
    add xdx, sizeof(CHR)                                ;Move to next char
    jmp @B
  .endif
@@:
  sub xcx, xdx                                          ;ecx = trimmed byte count without ZTC
  mov eax, ecx
  add ecx, sizeof(CHR)                                  ;Minimal size with room for the ZTC
  invoke MStrNewFromMem, ecx, xdx, eax
  MStrAddZTC
  ret
ProcName endp
