; ==================================================================================================
; Title:      sqqqMul.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, March 2024.
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup64.inc
% include &ObjMemPath&ObjMemWin.cop

; --------------------------------------------------------------------------------------------------
; Procedure:  sqqqMul
; Purpose:    Multiply 2 signed QWORDs.
;             (64-bit) Multiplicand multiplied by (64-bit) Multiplier = (64-bit) Product.
; Arguments:  Arg1: Multiplicand low signed word.
;             Arg2: Multiplicand high signed word.
;             Arg3: Multiplier low signed word.
;             Arg4: Multiplier high signed word.
; Return:     rdx:rax = Signed product.

OPTION PROC:NONE

.code
align ALIGN_CODE
sqqqMul proc sdMultiplicandLo:SDWORD, sdMultiplicandHi:SDWORD, \
             sdMultiplierLo:SDWORD, sdMultiplierHi:SDWORD
  ;ecx = sdMultiplicandLo, edx = sdMultiplicandHi, r8d = sdMultiplierLo, r9d = sdMultiplierHi
  mov eax, ecx                                          ;Zero-extend the low DWORD
  shl rdx, 32
  or rax, rdx                                           ;rax = multiplicand
  mov ecx, r8d
  shl r9, 32
  or rcx, r9                                            ;rcx = multiplier
  imul rcx                                              ;rdx:rax = product
  ret
sqqqMul endp

OPTION PROC:DEFAULT

end

