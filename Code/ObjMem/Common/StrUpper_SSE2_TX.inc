; ==================================================================================================
; Title:      StrUpper_SSE2_TX.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;               - Character and bitness neutral code.
;               - All loads that can reach beyond the ZTC are 16 byte aligned, so they never cross
;                 a page boundary. Only string characters are written.
; ==================================================================================================


.const
align 16
if TARGET_STR_TYPE eq STR_TYPE_WIDE
  UPPER_BIAS  dw 8 dup(7FFFh - "z")                     ;Maps "a".."z" to the 26 highest SWORDs
  UPPER_LIMIT dw 8 dup(7FFFh - 26)
  UPPER_DELTA dw 8 dup(0020h)
  $pcmpeq     textequ <pcmpeqw>
  $pcmpgt     textequ <pcmpgtw>
  $padd       textequ <paddw>
else
  UPPER_BIAS  db 16 dup(7Fh - "z")                      ;Maps "a".."z" to the 26 highest SBYTEs
  UPPER_LIMIT db 16 dup(7Fh - 26)
  UPPER_DELTA db 16 dup(20h)
  $pcmpeq     textequ <pcmpeqb>
  $pcmpgt     textequ <pcmpgtb>
  $padd       textequ <paddb>
endif

; --------------------------------------------------------------------------------------------------
; Macro:      $$Upper_SSE2
; Purpose:    Convert the characters of xmm4 into upper case.
; Arguments:  None. Expects xmm1 = UPPER_BIAS, xmm2 = UPPER_LIMIT, xmm3 = UPPER_DELTA.
; Return:     xmm4 = converted characters. xmm5 is destroyed.

$$Upper_SSE2 macro
  movdqa xmm5, xmm4
  $padd xmm5, xmm1
  $pcmpgt xmm5, xmm2                                    ;;All bits set where "a" <= char <= "z"
  pand xmm5, xmm3
  pxor xmm4, xmm5                                       ;;Toggle BIT05 => upper case
endm

; --------------------------------------------------------------------------------------------------
; Macro:      $$UpperEnds_SSE2
; Purpose:    Convert the first and the last BYTEs of the string into upper case.
; Arguments:  Arg1: Move instruction: movdqu, movq or movd.
;             Arg2: Memory operand type.
;             Arg3: Number of BYTEs moved. The string must have at least this size.
;             Expects xcx -> String, xax -> ZTC.

$$UpperEnds_SSE2 macro MovInst:req, MemType:req, Size:req
  MovInst xmm4, MemType ptr [xcx]                       ;;Head
  $$Upper_SSE2
  MovInst MemType ptr [xcx], xmm4
  MovInst xmm4, MemType ptr [xax - Size]                ;;Tail
  $$Upper_SSE2
  MovInst MemType ptr [xax - Size], xmm4
endm

; --------------------------------------------------------------------------------------------------
; Procedure:  StrUpperA_SSE2 / StrUpperW_SSE2
; Purpose:    Convert all characters "a".."z" of a string into upper case.
; Arguments:  Arg1: -> Source string.
; Return:     xax -> String.

OPTION PROC:NONE

.code
align ALIGN_CODE
ProcName proc pString:POINTER
  ?mov ecx, [esp + 4]                                   ;xcx -> String
  ??mov r8, rcx                                         ;r8 -> String
if TARGET_STR_TYPE eq STR_TYPE_WIDE
  test cl, 1                                            ;Odd address => WCHARs are never aligned
  jnz @@Scalar
endif

  mov xax, xcx
  and xax, -16                                          ;xax -> first aligned block
  and ecx, 15                                           ;ecx = BYTEs in front of the string
  pxor xmm0, xmm0
  movdqa xmm1, xmmword ptr UPPER_BIAS
  movdqa xmm2, xmmword ptr UPPER_LIMIT
  movdqa xmm3, xmmword ptr UPPER_DELTA
  movdqa xmm4, xmmword ptr [xax]
  $pcmpeq xmm4, xmm0
  pmovmskb edx, xmm4
  shr edx, cl                                           ;Discard the BYTEs in front of the string
  test edx, edx
  jz @@Next
  add xax, xcx                                          ;xax -> String, edx is relative to it
  jmp @@Found                                           ;ZTC found => less than 16 BYTEs

align ALIGN_CODE
@@Scan:
  $$Upper_SSE2
  movdqa xmmword ptr [xax], xmm4
@@Next:
  add xax, 16
  movdqa xmm4, xmmword ptr [xax]
  movdqa xmm5, xmm4
  $pcmpeq xmm5, xmm0
  pmovmskb edx, xmm5
  test edx, edx
  jz @@Scan

  ;The first block (head) and the block containing the ZTC (tail) are still missing. Use unaligned
  ;blocks that overlap the converted ones. This is harmless since the conversion is idempotent.
@@Found:
  bsf edx, edx
  add xax, xdx                                          ;xax -> ZTC
  ?mov ecx, [esp + 4]                                   ;xcx -> String
  ??mov rcx, r8
  mov xdx, xax
  sub xdx, xcx                                          ;xdx = String size without ZTC
  cmp xdx, 16
  jb @@Below16
  $$UpperEnds_SSE2 movdqu, xmmword, 16
  jmp @@Exit
@@Below16:
  cmp edx, 8
  jb @@Below8
  $$UpperEnds_SSE2 movq, qword, 8
  jmp @@Exit
@@Below8:
  cmp edx, 4
  jb @@Scalar
  $$UpperEnds_SSE2 movd, dword, 4
  jmp @@Exit

align ALIGN_CODE
@@Scalar:
  movzx edx, CHR ptr [xcx]
  test edx, edx
  jz @@Exit
  lea eax, [edx - "a"]
  cmp eax, 26
  sbb eax, eax                                          ;eax = -1 if "a" <= char <= "z", otherwise 0
  and eax, 20h
  sub edx, eax
  mov CHR ptr [xcx], $SubReg(edx, sizeof(CHR))          ;Store the result
  add xcx, sizeof(CHR)
  jmp @@Scalar

@@Exit:
if TARGET_BITNESS eq 32
  mov eax, [esp + 4]                                    ;eax -> String
  ret 4
else
  mov rax, r8                                           ;rax -> String
  ret
endif
ProcName endp

OPTION PROC:DEFAULT
