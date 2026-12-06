; ==================================================================================================
; Title:      IsPntInRect.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, October 2017
;               - Initial release. Based on code of The Svin.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
% include &ObjMemPath&ObjMemWin.cop

; --------------------------------------------------------------------------------------------------
; Procedure:  IsPntInRect
; Purpose:    Check if a point is within a rect.
;             If rect.left = rect.right = 0, the point.x is considdered inside. Idem for y coord.
; Arguments:  Arg1: -> POINT.
;             ARg2: -> RECT
; Return:     eax = TRUE or FALSE.

OPTION PROC:NONE

.code
align ALIGN_CODE
IsPntInRect proc pPoint:POINTER, pRect:POINTER
  push esi
  mov esi, [esp + 8]                                    ;esi -> Point
  mov eax, [esi].POINT.x
  mov ecx, [esp + 12]                                   ;ecx -> Rect
  sub eax, [ecx].RECT.left                              ;eax = x - left
  mov edx, [ecx].RECT.right
  sub edx, [ecx].RECT.left                              ;edx = width
  cmp eax, edx                                          ;CF = 1 if 0 <= x - left < width
  jnc @F                                                ;x isn't in the RECT => don't check y

  mov eax, [esi].POINT.y
  sub eax, [ecx].RECT.top                               ;eax = y - top
  mov edx, [ecx].RECT.bottom
  sub edx, [ecx].RECT.top                               ;edx = height
  cmp eax, edx                                          ;CF = 1 if 0 <= y - top < height
@@:
  sbb eax, eax
  neg eax                                               ;eax = TRUE if CF was set
  pop esi
  ret 8
IsPntInRect endp

OPTION PROC:DEFAULT

end
