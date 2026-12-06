; ==================================================================================================
; Title:      MStrCatStr_TX.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, November 2026
;               - Split from MStrProcs.inc C.1.4.
;               - Bitness neutral code.
;               - String type neutral code.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  MStrCatStr
; Purpose:    Concatenate a regular zero terminated string to an MStr.
; Arguments:  Arg1: -> Destination MStr.
;             Arg2: -> Source string (TARGET_STR_TYPE) or NULL (nothing is appended). It may point
;                   into the destination payload.
; Return:     xax -> Updated/New MemBlock.bPayload or NULL if failed.
; Note:       See MStrCat. On failure the destination MStr is unchanged and remains valid.

.code
align ALIGN_CODE
ProcName proc uses xbx xdi xsi pDstMStrPayload:PSTRING, pSrcStr:PSTRING
if TARGET_BITNESS eq 32
  mov edi, pDstMStrPayload
  mov esi, pSrcStr
else
  mov rdi, rcx
  mov rsi, rdx
endif
  mov xax, xdi
  test xsi, xsi
  jz @@Exit                                             ;Nothing to append
  invoke MStrNewFromStr, 0, xsi                         ;Temporary MStr (also covers overlapping)
  test xax, xax
  jz @@Exit
  mov xsi, xax
  invoke MStrCat, xdi, xsi
  mov xbx, xax
  invoke MemBlockFree, xsi
  mov xax, xbx
@@Exit:
  ret
ProcName endp
