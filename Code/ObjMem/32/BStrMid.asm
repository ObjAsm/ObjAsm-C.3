; ==================================================================================================
; Title:      BStrMid.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, October 2017
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
% include &ObjMemPath&ObjMemWin.cop

; --------------------------------------------------------------------------------------------------
; Procedure:  BStrMid
; Purpose:    Extract a substring from a BSTR string.
; Arguments:  Arg1: -> Destination BSTR buffer.
;             Arg2: -> Source BSTR.
;             Arg3: Start character index. Index ranges [0 .. length-1].
;             Arg4: Character count.
; Return:     eax = Number of copied characters.

OPTION PROC:NONE

.code
align ALIGN_CODE
BStrMid proc pDstBStr:POINTER, pSrcBStr:POINTER, dStart:DWORD, dCount:DWORD
  mov ecx, [esp + 8]                                    ;ecx -> SrcBStr
  mov eax, DWORD ptr [ecx - 4]
  shr eax, 1                                            ;eax = source length in characters
  mov edx, [esp + 12]                                   ;edx = dStart
  cmp edx, eax
  jb @@1
  mov edx, [esp + 4]                                    ;Source too small; edx -> DstBStr
  xor eax, eax
  jmp @@Exit
@@1:
  sub eax, edx                                          ;eax = available characters
  cmp eax, [esp + 16]                                   ;Compare with dCount
  jna @@2
  mov eax, [esp + 16]                                   ;Clip to the requested count
@@2:
  lea edx, [ecx + 2*edx]                                ;edx -> first source character
  push eax                                              ;Save character count
  shl eax, 1
  invoke MemShift, [esp + 16], edx, eax                 ;pDstBStr
  pop eax                                               ;Returns character count
  mov edx, [esp + 4]                                    ;edx -> DstBStr
  lea edx, [edx + 2*eax]
@@Exit:
  m2z CHRW ptr [edx]                                    ;Set ZTC
  mov edx, [esp + 4]                                    ;edx -> DstBStr
  lea ecx, [eax + eax]
  mov DWORD ptr [edx - 4], ecx                          ;Set BSTR length in BYTEs
  ret 16
BStrMid endp

OPTION PROC:DEFAULT

end
