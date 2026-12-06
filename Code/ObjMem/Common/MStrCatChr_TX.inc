; ==================================================================================================
; Title:      MStrCatChr_TX.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Split from MStrProcs.inc C.1.4.
;               - Bitness neutral code.
;               - String type neutral code (ProcName is set by the including module).
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  MStrCatChr
; Purpose:    Concatenate a char to a MStr.
; Arguments:  Arg1: -> Destination MStr.
;             Arg2: Character.
; Return:     xax -> Updated/New MemBlock.bPayload or NULL if failed.
; Note:       See MStrCat.

.code
align ALIGN_CODE
ProcName proc pDstMStrPayload:PSTRING, Char:CHR
  local $MStr(MStrChar, 2)                              ;Local (temporary) MStr: Char + ZTC

  ?mov ecx, pDstMStrPayload
if TARGET_BITNESS eq 32
  movzx $SubReg(edx, 2*sizeof(CHR)), Char               ;Load the ZTC at the same time
else
  movzx $SubReg(edx, 2*sizeof(CHR)), $SubReg(edx, sizeof(CHR))
endif
  mov MStrChar.MemBlockHeader.wOffset, 0
  mov MStrChar.MemBlockHeader.wFlags, 0                 ;Read only, static
  mov MStrChar.MemBlockHeader.dSize, 2*sizeof(CHR)
  mov MStrChar.MemBlockHeader.dUsed, 2*sizeof(CHR)
  mov DCHR ptr MStrChar.MemBlock.bPayload[0], $SubReg(xdx, 2*sizeof(CHR))   ;Store the Payload
  invoke MStrCat, xcx, addr MStrChar.MemBlock.bPayload  ;Append the local MStr
  ret
ProcName endp
