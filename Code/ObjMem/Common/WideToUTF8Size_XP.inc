; ==================================================================================================
; Title:      WideToUTF8_XP.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1., June 2025
;               - Initial release.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  WideToUTF8Size
; Purpose:    Calculate the amount of memory needed to store the converted UTF8 stream from a
;             WIDE string.
; Arguments:  Arg1: -> Source WIDE string. Must be zero terminated.
; Return:     eax = Number of BYTEs requred. Zero if failed.
; Notes:      The ZTC is always included in size calculations.
;             The returned value can only be zero if the procedure fails.
;             A surrogate pair is encoded with four bytes, any other WIDE char (including an
;             isolated surrogate, replaced by U+FFFD) with a maximum of three bytes.

.code
align ALIGN_CODE
WideToUTF8Size proc pSource:POINTER
  xor eax, eax
  ?mov ecx, pSource
  .if xcx == NULL
    ret
  .endif

@@NextChar:
  movzx edx, CHRW ptr [xcx]
  test edx, edx
  .if ZERO?
    inc eax                                             ;Include this last ZTC
    ret
  .endif

  .if edx <= 07Fh
    inc eax
  .elseif edx <= 07FFh
    add eax, 2
  .else
    and edx, SURROGATE_MASK
    .if edx == SURROGATE_HIGH
      movzx edx, CHRW ptr [xcx + sizeof(CHRW)]
      and edx, SURROGATE_MASK
      .if edx == SURROGATE_LOW
        add eax, 4                                      ;Surrogate pair => 4 BYTEs
        add xcx, 2*sizeof(CHRW)
        jmp @@NextChar
      .endif
    .endif
    add eax, 3
  .endif
  add xcx, sizeof(CHRW)
  jmp @@NextChar
WideToUTF8Size endp
