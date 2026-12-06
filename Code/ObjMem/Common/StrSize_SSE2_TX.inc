; ==================================================================================================
; Title:      StrSize_SSE2_TX.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;               - Character and bitness neutral code.
;               - All loads are 16 byte aligned, so they never cross a page boundary.
; ==================================================================================================


if TARGET_STR_TYPE eq STR_TYPE_WIDE
  $pcmpeq textequ <pcmpeqw>
else
  $pcmpeq textequ <pcmpeqb>
endif

; --------------------------------------------------------------------------------------------------
; Procedure:  StrSizeA_SSE2 / StrSizeW_SSE2
; Purpose:    Determine the size of a string including the ZTC.
; Arguments:  Arg1: -> String.
; Return:     eax = String size in BYTEs including the zero terminating character.

OPTION PROC:NONE

.code
align ALIGN_CODE
ProcName proc pString:POINTER
  ?mov ecx, [esp + 4]                                   ;xcx -> String
  ??mov r8, rcx                                         ;r8 -> String
  mov xax, xcx
if TARGET_STR_TYPE eq STR_TYPE_WIDE
  test cl, 1                                            ;Odd address => WCHARs are never aligned
  jnz @@Odd
endif
  and xax, -16                                          ;xax -> first aligned block
  and ecx, 15                                           ;ecx = BYTEs in front of the string
  pxor xmm0, xmm0
  movdqa xmm1, xmmword ptr [xax]
  $pcmpeq xmm1, xmm0
  pmovmskb edx, xmm1
  shr edx, cl                                           ;Discard the BYTEs in front of the string
  test edx, edx
  jz @@Scan
  bsf eax, edx                                          ;ZTC found in the first block
  add eax, sizeof(CHR)
if TARGET_BITNESS eq 32
  ret 4
else
  ret
endif

align ALIGN_CODE
@@Scan:
repeat 3
  add xax, 16
  movdqa xmm1, xmmword ptr [xax]
  $pcmpeq xmm1, xmm0
  pmovmskb edx, xmm1
  test edx, edx
  jnz @@Found
endm
  add xax, 16
  movdqa xmm1, xmmword ptr [xax]
  $pcmpeq xmm1, xmm0
  pmovmskb edx, xmm1
  test edx, edx
  jz @@Scan

@@Found:
  bsf edx, edx
  lea xax, [xax + xdx + sizeof(CHR)]                    ;One past the ZTC
@@Done:
if TARGET_BITNESS eq 32
  sub eax, [esp + 4]
  ret 4
else
  sub rax, r8
  ret
endif

if TARGET_STR_TYPE eq STR_TYPE_WIDE
align ALIGN_CODE
@@Odd:
  movzx edx, WORD ptr [xax]
  add xax, sizeof(CHR)
  test edx, edx
  jnz @@Odd
  jmp @@Done
endif
ProcName endp

OPTION PROC:DEFAULT
