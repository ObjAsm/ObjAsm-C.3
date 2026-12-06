; ==================================================================================================
; Title:      StrUpper_AVX2_TX.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;               - Character and bitness neutral code.
;               - All loads that can reach beyond the ZTC are 32 byte aligned, so they never cross
;                 a page boundary. Only string characters are written.
;               - Only the volatile registers ymm0..ymm5 are used.
; ==================================================================================================


.const
align 4
if TARGET_STR_TYPE eq STR_TYPE_WIDE
  UPPER_BIAS  dw 2 dup(7FFFh - "z")                     ;Maps "a".."z" to the 26 highest SWORDs
  UPPER_LIMIT dw 2 dup(7FFFh - 26)
  UPPER_DELTA dw 2 dup(0020h)
  $vpcmpeq    textequ <vpcmpeqw>
  $vpcmpgt    textequ <vpcmpgtw>
  $vpadd      textequ <vpaddw>
else
  UPPER_BIAS  db 4 dup(7Fh - "z")                       ;Maps "a".."z" to the 26 highest SBYTEs
  UPPER_LIMIT db 4 dup(7Fh - 26)
  UPPER_DELTA db 4 dup(20h)
  $vpcmpeq    textequ <vpcmpeqb>
  $vpcmpgt    textequ <vpcmpgtb>
  $vpadd      textequ <vpaddb>
endif

; --------------------------------------------------------------------------------------------------
; Macro:      $$Upper_AVX2
; Purpose:    Convert the characters of register 4 into upper case.
; Arguments:  Arg1: Register type: ymm or xmm.
;             Expects register 1 = UPPER_BIAS, 2 = UPPER_LIMIT, 3 = UPPER_DELTA.
; Return:     Register 4 = converted characters. Register 5 is destroyed.

$$Upper_AVX2 macro Reg:req
  $vpadd Reg&5, Reg&4, Reg&1
  $vpcmpgt Reg&5, Reg&5, Reg&2                          ;;All bits set where "a" <= char <= "z"
  vpand Reg&5, Reg&5, Reg&3
  vpxor Reg&4, Reg&4, Reg&5                             ;;Toggle BIT05 => upper case
endm

; --------------------------------------------------------------------------------------------------
; Macro:      $$UpperEnds_AVX2
; Purpose:    Convert the first and the last BYTEs of the string into upper case.
; Arguments:  Arg1: Register type: ymm or xmm.
;             Arg2: Move instruction: vmovdqu, vmovq or vmovd.
;             Arg3: Memory operand type.
;             Arg4: Number of BYTEs moved. The string must have at least this size.
;             Expects xcx -> String, xax -> ZTC.

$$UpperEnds_AVX2 macro Reg:req, MovInst:req, MemType:req, Size:req
  MovInst Reg&4, MemType ptr [xcx]                      ;;Head
  $$Upper_AVX2 Reg
  MovInst MemType ptr [xcx], Reg&4
  MovInst Reg&4, MemType ptr [xax - Size]               ;;Tail
  $$Upper_AVX2 Reg
  MovInst MemType ptr [xax - Size], Reg&4
  vzeroupper
endm

; --------------------------------------------------------------------------------------------------
; Procedure:  StrUpperA_AVX2 / StrUpperW_AVX2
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
  and xax, -32                                          ;xax -> first aligned block
  and ecx, 31                                           ;ecx = BYTEs in front of the string
  vpxor xmm0, xmm0, xmm0                                ;Clears ymm0
  vpbroadcastd ymm1, DWORD ptr UPPER_BIAS
  vpbroadcastd ymm2, DWORD ptr UPPER_LIMIT
  vpbroadcastd ymm3, DWORD ptr UPPER_DELTA
  $vpcmpeq ymm4, ymm0, ymmword ptr [xax]
  vpmovmskb edx, ymm4
  shr edx, cl                                           ;Discard the BYTEs in front of the string
  test edx, edx
  jz @@Next
  add xax, xcx                                          ;xax -> String, edx is relative to it
  jmp @@Found                                           ;ZTC found => less than 32 BYTEs

align ALIGN_CODE
@@Scan:
  $$Upper_AVX2 ymm
  vmovdqa ymmword ptr [xax], ymm4
@@Next:
  add xax, 32
  vmovdqa ymm4, ymmword ptr [xax]
  $vpcmpeq ymm5, ymm4, ymm0
  vpmovmskb edx, ymm5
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
  cmp xdx, 32
  jb @@Below32
  $$UpperEnds_AVX2 ymm, vmovdqu, ymmword, 32
  jmp @@Exit
@@Below32:
  cmp edx, 16
  jb @@Below16
  $$UpperEnds_AVX2 xmm, vmovdqu, xmmword, 16
  jmp @@Exit
@@Below16:
  cmp edx, 8
  jb @@Below8
  $$UpperEnds_AVX2 xmm, vmovq, qword, 8
  jmp @@Exit
@@Below8:
  cmp edx, 4
  jb @@Below4
  $$UpperEnds_AVX2 xmm, vmovd, dword, 4
  jmp @@Exit
@@Below4:
  vzeroupper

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
