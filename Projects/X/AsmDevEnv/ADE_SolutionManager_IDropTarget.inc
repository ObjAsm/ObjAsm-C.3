; ==================================================================================================
; Title:      ADE_SolutionManager_IDropTarget.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm support of project window objects.
; Notes:      Version C.1.0, October 2017
;               - Initial release.
; ==================================================================================================


; ==================================================================================================
; SolutionManager_IDropTarget implementation
; ==================================================================================================

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  IsSlnOrProjFile
; Purpose:    Check if a file is a solution (.adesln) or a project (.adeprj) file.
; Arguments:  Arg1: -> File name.
; Return:     eax = TRUE if it is a solution or project file, otherwise FALSE.

IsSlnOrProjFile proc uses xbx pFileName:PSTRING
  invoke PathFindExtension, pFileName
  mov xbx, xax
  invoke StrIComp, xbx, $OfsCStr(".adeprj")               ;Extensions are case insensitive
  .if eax != 0
    invoke StrIComp, xbx, $OfsCStr(".adesln")
  .endif
  .if eax == 0
    mov eax, TRUE
  .else
    xor eax, eax
  .endif
  ret
IsSlnOrProjFile endp

; --------------------------------------------------------------------------------------------------
; Method:     IDropTarget.DragEnter
; Purpose:    Indicate whether a drop can be accepted, and, if so, the effect of the drop.
; Arguments:  Arg1: -> IDataObject
;             Arg2: Key state MK_CONTROL, MK_SHIFT, MK_ALT, MK_BUTTON, MK_LBUTTON, MK_MBUTTON, MK_RBUTTON
;             Arg3: POINTL structure containing the current cursor coordinates in screen coordinates.
;             Arg4: -> DWORD Effect (DROPEFFECT_NONE, DROPEFFECT_COPY, DROPEFFECT_MOVE, DROPEFFECT_LINK)
; Return:     Operation result.

Method IDropTarget.DragEnter, uses xbx xsi, pIDataObject:POINTER, dKeyState:DWORD, Pt:POINTL, pEffect:POINTER
  local FormatEtc:FORMATETC, Medium:STGMEDIUM
  local dStrChars:DWORD, pFullFileName:PSTRING

  ANNOTATION use:Pt, dKeyState

;  DbgText "IDropTarget.DragEnter"
  SetObject xsi

  mov ebx, DROPEFFECT_NONE

  mov FormatEtc.cfFormat, CF_HDROP                      ;=> files
  mov FormatEtc.ptd, NULL
  mov FormatEtc.dwAspect, DVASPECT_CONTENT
  mov FormatEtc.lindex, -1
  mov FormatEtc.tymed, TYMED_HGLOBAL

  ICall pIDataObject::IDataObject.GetData, addr FormatEtc, addr Medium
  .if SUCCEEDED(eax)
    ;Get the first file
    invoke DragQueryFile, Medium.hGlobal, 0, NULL, 0    ;Get the number of Chars
    inc eax                                             ;Add the ZTC
    mov dStrChars, eax
    mov pFullFileName, $invoke(StrAlloc, dStrChars)     ;Allocate memory
    invoke DragQueryFile, Medium.hGlobal, 0, pFullFileName, dStrChars   ;Get the string
    invoke IsSlnOrProjFile, pFullFileName
    .if eax != FALSE
      ;Solution or project files: open the solution or add the projects.
      ;  Never DROPEFFECT_MOVE: the source (e.g. Explorer) would delete the file!
      mov ebx, DROPEFFECT_COPY
    .else
      ;Other files are added to a group of a project
      mov xax, [xsi].pOwner
      mov xcx, [xax].$Obj(Component).pOwner
      OCall xcx::SolutionManager.GetProjectCount
      .if eax != 0
        mov ebx, DROPEFFECT_LINK                        ;Groups are collapsed below
      .endif
    .endif
    invoke StrDispose, pFullFileName
    invoke ReleaseStgMedium, addr Medium
  .endif

  ;Only use an effect allowed by the source, otherwise fall back to "copy"
  mov xdx, pEffect
  mov eax, DWORD ptr [xdx]
  .if ebx != DROPEFFECT_NONE
    .if !(eax & ebx)
      .if eax & DROPEFFECT_COPY
        mov ebx, DROPEFFECT_COPY
      .else
        mov ebx, DROPEFFECT_NONE
      .endif
    .endif
  .endif
  mov DWORD ptr [xdx], ebx
  mov [xsi].dEffect, ebx

  ;Files are added to a group: show only the groups (restored by Drop or DragLeave).
  ;  Only after the final effect is known, otherwise nothing would restore them.
  .if ebx == DROPEFFECT_LINK
    mov xax, [xsi].pOwner
    mov xcx, [xax].$Obj(Component).pOwner
    OCall xcx::SolutionManager.GroupsCollapse
  .endif
  mov eax, S_OK
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     IDropTarget.DragOver
; Purpose:    Provide target feedback to the user and communicates the drop's effect to the
;             DoDragDrop function so it can communicate the effect of the drop back to the source.
; Arguments:  Arg1: Key state MK_CONTROL, MK_SHIFT, MK_ALT, MK_BUTTON, MK_LBUTTON, MK_MBUTTON, MK_RBUTTON
;             Arg2: POINTL structure containing the current cursor coordinates in screen coordinates.
;             Arg3: -> DWORD Effect (DROPEFFECT_NONE, DROPEFFECT_COPY, DROPEFFECT_MOVE, DROPEFFECT_LINK)
; Return:     Operation result.

Method IDropTarget.DragOver, uses xbx xsi, dKeyState:DWORD, Pt:POINTL, pEffect:POINTER
  local tvht:TVHITTESTINFO, TestItem:TVITEM

  ANNOTATION use:dKeyState

;  DbgText "IDropTarget.DragOver"
  SetObject xsi

  .if [xsi].dEffect != DROPEFFECT_LINK
    mov ebx, [xsi].dEffect                              ;Solution/project files or nothing

  .else
    invoke ScreenToClient, [xsi].hTreeView, addr Pt
    ;Find out if the pointer is on the item. If it is, highlight the item as a drop target.
    s2s POINT ptr tvht.pt, POINT ptr Pt.x, xax, xdx
    invoke SendMessage, [xsi].hTreeView, TVM_HITTEST, 0, addr tvht
    .if xax != 0
      ;Show the groups of the project under the cursor, collapse the other projects
      mov xcx, [xsi].pOwner
      mov xcx, [xcx].$Obj(Component).pOwner
      OCall xcx::SolutionManager.DragShowProject, xax
      invoke SendMessage, [xsi].hTreeView, TVM_HITTEST, 0, addr tvht   ;The layout may have changed
    .endif
    .if xax != 0
      mov TestItem.hItem, xax
      mov TestItem.mask_, TVIF_HANDLE or TVIF_PARAM
      invoke SendMessage, [xsi].hTreeView, TVM_GETITEM, 0, addr TestItem

      mov xax, TestItem.lParam
      .if [xax].PROJECTITEM.dType == PIT_PROJECT || [xax].PROJECTITEM.dType == PIT_SOLUTION
        mov ebx, DROPEFFECT_NONE
        xor eax, eax
      .else
        mov ebx, [xsi].dEffect
        mov xax, TestItem.hItem
      .endif
    .else
      mov ebx, DROPEFFECT_NONE
      xor eax, eax
    .endif
    invoke SendMessage, [xsi].hTreeView, TVM_SELECTITEM, TVGN_DROPHILITE, xax
  .endif

  mov xcx, pEffect
  mov DWORD ptr [xcx], ebx

  mov eax, S_OK
MethodEnd
; --------------------------------------------------------------------------------------------------
; Method:     IDropTarget.DragLeave
; Purpose:    Remove target feedback and releases the data object.
; Arguments:  None.
; Return:     Operation result.

Method IDropTarget.DragLeave, uses xsi
;  DbgText "IDropTarget.DragLeave"
  SetObject xsi
  ;Restore the previous expansion state of all groups (only if they were collapsed in DragEnter)
  mov xax, [xsi].pOwner
  mov xcx, [xax].$Obj(Component).pOwner
  OCall xcx::SolutionManager.GroupsExpandRestore, 0
  mov [xsi].dEffect, DROPEFFECT_NONE
  mov eax, S_OK
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     IDropTarget.Drop
; Purpose:    Incorporate the source data into the target window, removes target feedback, and
;             releases the data object.
; Arguments:  Arg1: -> IDataObject
;             Arg2: Key state MK_CONTROL, MK_SHIFT, MK_ALT, MK_BUTTON, MK_LBUTTON, MK_MBUTTON, MK_RBUTTON
;             Arg3: POINTL structure containing the current cursor coordinates in screen coordinates.
;             Arg4: -> DWORD Effect (DROPEFFECT_NONE, DROPEFFECT_COPY, DROPEFFECT_MOVE, DROPEFFECT_LINK)
; Return:     Operation result.

Method IDropTarget.Drop, uses xbx xdi xsi, pIDataObject:POINTER, dKeyState:DWORD, Pt:POINTL, pEffect:POINTER
  local FormatEtc:FORMATETC, Medium:STGMEDIUM
  local pFullFileName:PSTRING, pSlnMgr:$ObjPtr(SolutionManager)
  local dStrChars:DWORD, dEffect:DWORD
  local hItem:HTREEITEM, hDropOnItem:HTREEITEM, DropOnItem:TVITEM, tvht:TVHITTESTINFO

  ANNOTATION use:dKeyState

;  DbgText "IDropTarget.Drop"
  SetObject xsi
  mov dEffect, DROPEFFECT_NONE

  mov FormatEtc.cfFormat, CF_HDROP                      ;=> files
  mov FormatEtc.ptd, NULL
  mov FormatEtc.dwAspect, DVASPECT_CONTENT
  mov FormatEtc.lindex, -1
  mov FormatEtc.tymed, TYMED_HGLOBAL
  ICall pIDataObject::IDataObject.GetData, addr FormatEtc, addr Medium
  .if SUCCEEDED(eax)
    ;http://msdn.microsoft.com/library/default.asp?url=/library/en-us/shellcc/platform/shell/
    ;  programmersguide/shell_basics/shell_basics_programming/transferring/datascenarios.asp

    .if [xsi].dEffect == DROPEFFECT_COPY
      ;Solution and project files: a solution replaces the current one, projects are added
      mov xcx, [xsi].pOwner
      mrm pSlnMgr, [xcx].$Obj(Component).pOwner, xax
      xor ebx, ebx
      .while TRUE
        invoke DragQueryFile, Medium.hGlobal, -1, NULL, 0   ;Dropped files count
        .break .if ebx >= eax
        invoke DragQueryFile, Medium.hGlobal, ebx, NULL, 0  ;Get the number of Chars
        inc eax                                             ;Add the ZTC
        mov dStrChars, eax
        mov pFullFileName, $invoke(StrAlloc, dStrChars)     ;Allocate memory
        invoke DragQueryFile, Medium.hGlobal, ebx, pFullFileName, dStrChars   ;Get the string
        invoke IsSlnOrProjFile, pFullFileName
        .if eax != FALSE
          mov xax, pSlnMgr
          mov xcx, [xax].$Obj(SolutionManager).pOwner       ;xcx -> Application
          OCall xcx::Application.ProjectOpen, pFullFileName
          mov dEffect, DROPEFFECT_COPY                      ;Never DROPEFFECT_MOVE
        .endif
        invoke StrDispose, pFullFileName
        inc ebx
      .endw

    .elseif [xsi].dEffect == DROPEFFECT_LINK
      invoke SendMessage, [xsi].hTreeView, TVM_SELECTITEM, TVGN_DROPHILITE, 0   ;Reset DropLite
      mov xcx, [xsi].pOwner
      mrm pSlnMgr, [xcx].$Obj(Component).pOwner, xax
      m2z hItem                                         ;Last inserted or found item
      invoke ScreenToClient, [xsi].hTreeView, addr Pt
      ;Find out if the pointer is on an item
      s2s POINT ptr tvht.pt, POINT ptr Pt, xax, xdx
      invoke SendMessage, [xsi].hTreeView, TVM_HITTEST, 0, addr tvht
      .if xax != 0
        mov hDropOnItem, xax
        mov DropOnItem.hItem, xax
        mov DropOnItem.mask_, TVIF_HANDLE or TVIF_PARAM
        invoke SendMessage, [xsi].hTreeView, TVM_GETITEM, 0, addr DropOnItem
        mov xax, DropOnItem.lParam
        .if [xax].PROJECTITEM.dType != PIT_PROJECT && [xax].PROJECTITEM.dType != PIT_SOLUTION
          ;Make sure we drop on a "Group" item (files, commands and scripts => their group)
          .if [xax].PROJECTITEM.dType != PIT_GROUP
            invoke SendMessage, [xsi].hTreeView, TVM_GETNEXTITEM, TVGN_PARENT, hDropOnItem
            mov hDropOnItem, xax
          .endif

          ;Get the files and insert them in the TreeView
          mov ebx, $32($invoke(DragQueryFile, Medium.hGlobal, -1, NULL, 0))   ;Get the dropped files count
          .while ebx != 0
            dec ebx
            invoke DragQueryFile, Medium.hGlobal, ebx, NULL, 0        ;Get the number of Chars
            inc eax                                                   ;Add the ZTC
            mov dStrChars, eax
            mov pFullFileName, $invoke(StrAlloc, dStrChars)           ;Allocate memory
            invoke DragQueryFile, Medium.hGlobal, ebx, pFullFileName, dStrChars   ;Get the string
            OCall pSlnMgr::SolutionManager.FileAdd, hDropOnItem, pFullFileName
            .if xax != 0
              mov hItem, xax
              mov dEffect, DROPEFFECT_LINK
            .elseif xcx != 0
              ;Already present => Yes: replace it, No: skip this file, Cancel: skip the rest
              mov hItem, xcx                            ;hItem = found item
              OCall pSlnMgr::SolutionManager.GroupsExpandRestore, hItem
              invoke SendMessage, [xsi].hTreeView, TVM_SELECTITEM, TVGN_CARET, hItem
              invoke SlnAskReplace, pSlnMgr, hItem, MB_YESNOCANCEL  ;Item, group and project
              .if eax == IDCANCEL
                invoke StrDispose, pFullFileName
                .break
              .elseif eax == IDYES
                ;Remove the existing item, then add the dropped file to the target group
                OCall pSlnMgr::SolutionManager.MarkDirty, hItem
                invoke SendMessage, [xsi].hTreeView, TVM_DELETEITEM, 0, hItem
                m2z hItem
                OCall pSlnMgr::SolutionManager.FileAdd, hDropOnItem, pFullFileName
                .if xax != 0
                  mov hItem, xax
                  mov dEffect, DROPEFFECT_LINK
                .endif
              .endif                                    ;IDNO: this file is skipped
            .endif
            invoke StrDispose, pFullFileName
          .endw
        .endif
      .endif

      ;Restore the expansion state of the groups in all cases and show the last item
      OCall pSlnMgr::SolutionManager.GroupsExpandRestore, hItem
      .if hItem != 0
        invoke SendMessage, [xsi].hTreeView, TVM_SELECTITEM, TVGN_CARET, hItem
        invoke SetFocus, [xsi].hTreeView
      .endif
      .if dEffect != DROPEFFECT_NONE
        OCall pSlnMgr::SolutionManager.Changed
      .endif
    .endif
    invoke ReleaseStgMedium, addr Medium
  .endif
  ;Make sure that the groups collapsed in DragEnter are always restored (e.g. GetData failed)
  mov xax, [xsi].pOwner
  mov xcx, [xax].$Obj(Component).pOwner
  OCall xcx::SolutionManager.GroupsExpandRestore, 0
  mrm [xsi].dEffect, dEffect, edx
  mov xcx, pEffect
  mov DWORD ptr [xcx], edx
  mov eax, S_OK
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     IDropTarget.Init
; Purpose:    Initialize the IDropTarget object.
; Arguments:  Arg1: -> Owner object.
;             Arg2: TreeView window HANDLE.
; Return:     Nothing.

Method IDropTarget.Init, uses xsi, pOwner:POINTER, hTreeView:HWND
  SetObject xsi
  ACall xsi.Init, pOwner
  m2m [xsi].hTreeView, hTreeView, xax
MethodEnd
