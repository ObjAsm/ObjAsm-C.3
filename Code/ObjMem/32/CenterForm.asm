; ==================================================================================================
; Title:      CenterForm.asm
; Author:     G. Friedrich
; Version:    C.1.1
; Notes:      Version C.1.0, October 2017
;               - Initial release.
;             Version C.1.1, November 2026
;               - A window larger than the screen returned a huge value (unsigned shift of a
;                 negative difference), placing the window at 32767. Now 0 is returned.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\\Code\\OA_Setup32.inc
% include &ObjMemPath&ObjMemWin.cop

; --------------------------------------------------------------------------------------------------
; Procedure:  CenterForm
; Purpose:    Calculate the starting coordinate of a window based on the screen and the window size.
; Arguments:  Arg1: Window size in pixel.
;             Arg2: Screen size in pixel.
; Return:     eax = Starting point in pixel, 0 if the window is larger than the screen.

OPTION PROC:NONE

.code
align ALIGN_CODE
CenterForm proc dWindowSize:DWORD, dScreenSize:DWORD
  mov eax, [esp + 8]                                    ;Screen size
  sub eax, [esp + 4]                                    ;Window size
  jns @F                                                ;Window fits on the screen
  xor eax, eax                                          ;Larger than the screen => 0
@@:
  shr eax, 1
  ret 8
CenterForm endp

OPTION PROC:DEFAULT

end
