; ==================================================================================================
; Title:      IsPntInRect.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, October 2017
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup64.inc
% include &ObjMemPath&ObjMemWin.cop

; --------------------------------------------------------------------------------------------------
; Procedure:  IsPntInRect
; Purpose:    Check if a point is within a rect.
; Arguments:  Arg1: -> POINT.
;             Arg2: -> RECT
; Return:     rax = TRUE or FALSE.

OPTION PROC:NONE

.code
align ALIGN_CODE
IsPntInRect proc pPoint:POINTER, pRect:POINTER
  mov eax, [rcx].POINT.x
  sub eax, [rdx].RECT.left                              ;eax = x - left
  mov r8d, [rdx].RECT.right
  sub r8d, [rdx].RECT.left                              ;r8d = width
  cmp eax, r8d                                          ;CF = 1 if 0 <= x - left < width
  jnc @F                                                ;x isn't in the RECT => don't check y

  mov eax, [rcx].POINT.y
  sub eax, [rdx].RECT.top                               ;eax = y - top
  mov r8d, [rdx].RECT.bottom
  sub r8d, [rdx].RECT.top                               ;r8d = height
  cmp eax, r8d                                          ;CF = 1 if 0 <= y - top < height
@@:
  sbb rax, rax
  neg rax                                               ;rax = TRUE if CF was set
  ret
IsPntInRect endp

OPTION PROC:DEFAULT

end
