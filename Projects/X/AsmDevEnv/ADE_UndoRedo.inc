; ==================================================================================================
; Title:      ADE_UndoRedo.inc
; Author:     G. Friedrich
; Version:    See ADE.asm
; Purpose:    ObjAsm Assembler Development Environment.
; ==================================================================================================


; ==================================================================================================
; Application implementation
; ==================================================================================================

AAT_DELETECHARS     equ   0
AAT_DELETELINE      equ   1
AAT_INSERTCHARS     equ   2
AAT_INSERTLINE      equ   3
AAT_SELECTION       equ   4

;Note: this is the only definition of ACTION. Remove any other copy (e.g. in the class headers).
ACTION struct
  dAction         DWORD               ?         ;AAT_xxx
  dGroup          DWORD               ?         ;ActionGroup ID
  pEditorLine     $ObjPtr(EditorLine) ?         ;Affected EditorLine (NULL for AAT_SELECTION)
  dLineIndex      DWORD               ?         ;Line index of pEditorLine
  dPosIndex       DWORD               ?         ;Char index (AAT_xxxCHARS)
  dChrCount       DWORD               ?         ;Char count (AAT_xxxCHARS)
  pChars          PSTRING             ?         ;Chars (AAT_xxxCHARS)
  dOwnsLine       DWORD               ?         ;TRUE if pEditorLine is not in the editor and must be
                                                ;  destroyed with this ACTION (AAT_xxxLINE only)
  SelBegLocation  LOCATION            <>        ;Selection begin (AAT_SELECTION only)
  SelEndLocation  LOCATION            <>        ;Selection end (AAT_SELECTION only)
ACTION ends
PACTION typedef ptr ACTION

;; --------------------------------------------------------------------------------------------------
;; Method:     Application.Undo
;; Purpose:    Perform an Undo operation.
;; Arguments:  Arg1: .
;; Return:     Nothing.
;
;Method Application.Undo, uses xbx xdi xsi, dLangID:DWORD
;MethodEnd
;
