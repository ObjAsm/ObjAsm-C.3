; ==================================================================================================
; Title:      MsgBoxW.asm
; Author:     G. Friedrich
; Version:    C.1.3
; Notes:      Version C.1.3, November 2025
;               - MB_TEXTVIEW flag, ThmMsgBox merged into MsgBox.
;             Version C.1.2, May 2020
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc
SysSetup OOP, Lib64, WIDE_STRING, CPU(SSE2, FPU)

ProcName textequ <MsgBoxW>

; --------------------------------------------------------------------------------------------------
; Procedure:  MsgBoxW
; Purpose:    Show a customized MessageBox.
; Arguments:  Arg1: Parent HANDLE.
;             Arg2: -> Text. Markup text if MB_TEXTVIEW is set, otherwise plain text.
;             Arg3: -> Caption text.
;             Arg4: Flags (MB_xxx). MB_TEXTVIEW renders the text with a TextView control.
; Return:     eax = Zero if failed, otherwise pressed button ID.
; Note:       The non client theme is selected by the MB_ICONxxx flag from the themes installed
;             with SetMsgBoxThemes. Without MB_TEXTVIEW and without a theme for that style it is
;             a plain MessageBox. SetMsgBoxThemes, SetMsgBoxFlash and the shared data are
;             assembled in the ANSI module (MsgBoxA.asm), which must be part of the same library.

% include &ObjMemPath&Common\MsgBox_TX.inc

end
