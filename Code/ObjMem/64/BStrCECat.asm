; ==================================================================================================
; Title:      BStrCECat.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, October 2017
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup64.inc
% include &ObjMemPath&ObjMemWin.cop

; --------------------------------------------------------------------------------------------------
; Procedure:  BStrCECat
; Purpose:    Concatenate 2 BSTRs with length limitation and return the the address of the ZTC.
;             The destination string buffer should have at least enough room for the maximum number
;             of characters + 1.
; Arguments:  Arg1: -> Destination BSTR.
;             Arg2: -> Source BSTR.
;             Arg3: Maximal number of charachters the destination string can hold excluding the ZTC.
; Return:     rax -> ZTC.

.code
align ALIGN_CODE
BStrCECat proc pDstBStr:POINTER, pSrcBStr:POINTER, dMaxChars:DWORD
  invoke BStrCCat, rcx, rdx, r8d
  mov rcx, pDstBStr
  mov eax, [rcx - 4]
  add rax, rcx
  ret
BStrCECat endp

end
