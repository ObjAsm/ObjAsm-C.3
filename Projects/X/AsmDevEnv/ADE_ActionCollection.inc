; ==================================================================================================
; Title:      ADE_ActionCollection.inc
; Author:     G. Friedrich
; Version:    See ADE.asm
; Purpose:    ObjAsm ActionCollection object implementation.
; ==================================================================================================


; ==================================================================================================
; ActionCollection implementation
; ==================================================================================================

.code
; --------------------------------------------------------------------------------------------------
; Method:     ActionCollection.DisposeHistory
; Purpose:    Dispose the Undo/Redo history.
; Arguments:  None.
; Return:     Nothing.

Method ActionCollection.DisposeHistory, uses xsi
  SetObject xsi
  ;The save point is kept only if the text currently matches the file
  mov eax, [xsi].dActionIndex
  .if eax == [xsi].dSaveIndex
    mov [xsi].dSaveIndex, 0
  .else
    mov [xsi].dSaveIndex, -1
  .endif
  OCall xsi.DisposeAll
  mov [xsi].dActionIndex, 0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ActionCollection.DestroyItem
; Purpose:    Auxiliar function to dispose a item from the collection. Don't call directly!
; Arguments:  -> Item (ACTION).
; Return:     Nothing.

Method ActionCollection.DestroyItem, uses xdi xsi, pItem:PACTION
  SetObject xsi
  mov xdi, pItem
  .if xdi != NULL
    .if [xdi].ACTION.dAction == AAT_DELETELINE || [xdi].ACTION.dAction == AAT_INSERTLINE
      ;The EditorLine is only disposed here if it is not in control of the editor, i.e.
      ;  an applied AAT_DELETELINE or an undone AAT_INSERTLINE (see EditorLine.Undo/Redo).
      .if [xdi].ACTION.dOwnsLine != FALSE && [xdi].ACTION.pEditorLine != NULL
        Destroy [xdi].ACTION.pEditorLine::EditorLine.Done
      .endif
    .endif
    .if [xdi].ACTION.dAction == AAT_DELETECHARS || [xdi].ACTION.dAction == AAT_INSERTCHARS
      invoke StrDispose, [xdi].ACTION.pChars
    .endif
    MemFree xdi                                         ;Free data
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ActionCollection.GetUndoAction
; Purpose:    Get the last undo ACTION.
; Arguments:  Arg1: ActionGroup.
; Return:     xax -> ACTION or NULL if failed.

Method ActionCollection.GetUndoAction, uses xsi, dActionGroup:DWORD
  SetObject xsi
  mov eax, [xsi].dActionIndex
  .if eax != 0
    dec eax
    OCall xsi.ItemAt, eax
    mov ecx, dActionGroup
    .if ecx == 0
      dec [xsi].dActionIndex
    .else
      .if [xax].ACTION.dGroup == ecx
        dec [xsi].dActionIndex
      .else
        xor eax, eax
      .endif
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ActionCollection.GetRedoAction
; Purpose:    Get the last redo ACTION.
; Arguments:  Arg1: ActionGroup.
; Return:     xax -> ACTION or NULL if failed.

Method ActionCollection.GetRedoAction, uses xsi, dActionGroup:DWORD
  SetObject xsi
  mov eax, [xsi].dActionIndex
  .if eax != [xsi].dCount
    OCall xsi.ItemAt, eax
    mov ecx, dActionGroup
    .if ecx == 0
      inc [xsi].dActionIndex
    .else
      .if [xax].ACTION.dGroup == ecx
        inc [xsi].dActionIndex
      .else
        xor eax, eax
      .endif
    .endif
  .else
    xor eax, eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ActionCollection.GetNewActionGroup
; Purpose:    Get a new ActionGroup ID.
; Arguments:  None.
; Return:     eax = ActionGroup ID.

Method ActionCollection.GetNewActionGroup
  SetObject xcx
  mov eax, [xcx].dActionGroup
  inc eax
  mov [xcx].dActionGroup, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ActionCollection.Insert
; Purpose:    Insert item at the end of the collection.
; Arguments:  Arg1: -> New item. This argument should never be NULL.
; Return:     xax -> Inserted item or NULL if failed.

Method ActionCollection.Insert, uses xbx xdi xsi, pItem:PACTION
  SetObject xsi
  mov ebx, [xsi].dCount
  .if ebx > [xsi].dActionIndex
    ;If the save point lies in the redo range, it can't be reached anymore
    mov eax, [xsi].dSaveIndex
    .if eax > [xsi].dActionIndex
      mov [xsi].dSaveIndex, -1
    .endif
    ;Dispose all now invalid redo actions
    .while TRUE
      dec ebx
      OCall xsi.DisposeAt, ebx
      .break .if ebx == [xsi].dActionIndex
    .endw
  .endif

  mov edi, [xsi].dCount
  .if edi > 1
    ;The last ACTION must be the selection ACTION of the new item's group
    dec edi
    OCall xsi.ItemAt, edi
    mov xcx, pItem
    mov edx, [xcx].ACTION.dGroup
    .if [xax].ACTION.dAction == AAT_SELECTION && [xax].ACTION.dGroup == edx
      dec edi                                 ;Get last ACTION skipping the selection ACTION
      OCall xsi.ItemAt, edi
      mov xcx, pItem
      ;Don't merge with an action recorded before the save point, otherwise Undo could not
      ;  return to the saved state (-1 = no save point => always allowed)
      .if [xax].ACTION.dAction == AAT_INSERTCHARS && [xcx].ACTION.dAction == AAT_INSERTCHARS && \
          SDWORD ptr edi >= SDWORD ptr [xsi].dSaveIndex
        mov xdx, [xax].ACTION.pEditorLine
        .if xdx == [xcx].ACTION.pEditorLine
          mov edx, [xax].ACTION.dPosIndex
          add edx, [xax].ACTION.dChrCount
          .if edx == [xcx].ACTION.dPosIndex

            ;Include the last ACTION in the previous group
            mov ebx, [xax].ACTION.dGroup
            mov [xcx].ACTION.dGroup, ebx

            ;Dispose the last selection ACTION
            inc edi
            OCall xsi.DisposeAt, edi
            dec [xsi].dActionIndex
          .endif
        .endif
      .endif
    .endif
  .endif

  ACall xsi::DataCollection.Insert, pItem
  inc [xsi].dActionIndex
MethodEnd
