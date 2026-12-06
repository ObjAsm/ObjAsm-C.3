; ==================================================================================================
; Title:      BStrLeft.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, October 2017
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup64.inc
% include &ObjMemPath&ObjMemWin.cop

; --------------------------------------------------------------------------------------------------
; Procedure:  BStrLeft
; Purpose:    Extract the left n characters of the source BSTR.
; Arguments:  Arg1: -> Destination BSTR.
;             Arg2: -> Source BSTR.
;             Arg3: Number of characters to extract.
; Return:     rax = Number of copied characters, not including the ZTC.

.code
align ALIGN_CODE
BStrLeft proc uses rbx pDstBStr:POINTER, pSrcBStr:POINTER, dCharCount:DWORD  
  ;rcx -> DstBStr, rdx -> SrcBStr, r8d = dCharCount
  mov ebx, DWORD ptr [rdx - 4]
  shr ebx, 1                                            ;ebx = source length in characters
  cmp ebx, r8d                                          ;dCharCount
  cmova ebx, r8d
  shl ebx, 1                                            ;ebx = BYTE count
  .if rcx != rdx && rbx != 0
    invoke MemShift, rcx, rdx, ebx
  .endif
  mov rcx, pDstBStr
  mov DWORD ptr [rcx - 4], ebx                          ;Set BYTE count
  mov WORD ptr [rcx + rbx], 0                           ;Set ZTC
  shr ebx, 1
  mov eax, ebx                                          ;Return character count
  ret
BStrLeft endp

end
