; ==================================================================================================
; Title:      BStrMid.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, October 2017
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup64.inc
% include &ObjMemPath&ObjMemWin.cop

; --------------------------------------------------------------------------------------------------
; Procedure:  BStrMid
; Purpose:    Extract a substring from a BSTR string.
; Arguments:  Arg1: -> Destination BSTR buffer.
;             Arg2: -> Source BSTR.
;             Arg3: Start character index. Index ranges [0 .. length-1].
;             Arg4: Character count.
; Return:     eax = String length.

.code
align ALIGN_CODE
BStrMid proc pDstBStr:POINTER, pSrcBStr:POINTER, dStartChar:DWORD, dCharCount:DWORD
  ;rcx -> DstBStr, rdx -> SrcBStr, r8d = dStartChar, r9d = dCharCount
  mov rcx, pSrcBStr
  mov eax, DWORD ptr [rcx - sizeof(DWORD)]
  shr eax, 1                                            ;eax = source length in characters
  .if eax <= dStartChar
    mov rdx, pDstBStr                                   ;Source too small; rdx -> DstBStr
    xor eax, eax
  .else
    sub eax, dStartChar                                 ;eax = available characters
    .if eax > dCharCount
      mov eax, dCharCount                               ;Clip to the requested count
    .endif
    mov dCharCount, eax
    mov edx, dStartChar
    shl rdx, 1
    add rdx, pSrcBStr                                   ;rdx -> first source character
    lea r8d, [eax + eax]                                ;r8d = byte count
    invoke MemShift, pDstBStr, rdx, r8d
    mov eax, dCharCount                                 ;Return value = character count
    mov rdx, pDstBStr
    lea rdx, [rdx + sizeof(CHRW)*rax]
  .endif
  m2z CHRW ptr [rdx]                                    ;Set ZTC
  mov rdx, pDstBStr
  lea ecx, [eax + eax]
  mov DWORD ptr [rdx - sizeof(DWORD)], ecx              ;Set BSTR length in BYTEs
  ret
BStrMid endp

end
