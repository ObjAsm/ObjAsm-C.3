; ==================================================================================================
; Title:      Toolbar.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Purpose:    ObjAsm support Toolbar controls based on common controls Version 5.81.
; Notes:      Version C.1.1, November 2026
;               - Customization dialog support (CCS_ADJUSTABLE): HandleNotify, ResetButtons and
;                 SetBtnText added.
;             Version C.1.0, October 2017
;               - Initial release.
; ==================================================================================================


DEF_TOOLBAR struc
  xCtlID        XWORD     ?   ;Control ID
  dStyle        DWORD     ?   ;Style
  dExStyle      DWORD     ?   ;Extended style
  pTitle        PSTRING   ?   ;-> Window caption
  union
    rect        RECT      {}
    struct
      sdPosX    SDWORD    ?   ;X position
      sdPosY    SDWORD    ?   ;Y position
      dWidth    DWORD     ?   ;Width
      dHeight   DWORD     ?   ;Height
    ends
  ends
  dCount        DWORD     ?   ;Button count
DEF_TOOLBAR ends
PDEF_TOOLBAR typedef ptr DEF_TOOLBAR

; --------------------------------------------------------------------------------------------------
; Object:     Toolbar
; Purpose:    Implement a thin wrapper around the ToolbarWindow32 GDI control.

Object Toolbar, ToolbarID, WinControl                             ;Class "ToolbarWindow32"
  RedefineMethod    Done
  VirtualMethod     BtnEnable,          DWORD, DWORD
  VirtualMethod     BtnHide,            DWORD, DWORD
  RedefineMethod    GetHeight
  RedefineMethod    GetWidth
  RedefineMethod    Init,               POINTER, HWND, PDEF_TOOLBAR, \
                                        $ObjPtr(MaskedImageList), \
                                        $ObjPtr(MaskedImageList), \
                                        $ObjPtr(MaskedImageList)
  RedefineMethod    WndProc,            DWORD, WPARAM, LPARAM
  VirtualMethod     HandleNotify,       POINTER                 ;-> NMHDR
  VirtualMethod     ResetButtons
  VirtualMethod     SetBtnText,         DWORD, PSTRING          ;Command ID, -> Text

  DefineVariable    pDefStruc,          PDEF_TOOLBAR,   NULL    ;-> Initial button definition
  DefineVariable    pBtnTexts,          POINTER,        NULL    ;-> Array of button text PSTRINGs
ObjectEnd


; ==================================================================================================

if IMPLEMENT

; --------------------------------------------------------------------------------------------------
; Method:     Toolbar.Done
; Purpose:    Finalize the Toolbar object.
; Arguments:  None.
; Return:     Nothing.

Method Toolbar.Done, uses xbx xsi
  SetObject xsi
  Unsubclass Toolbar                                    ;Uses xsi
  .if [xsi].pBtnTexts != NULL
    mov xax, [xsi].pDefStruc
    mov ebx, [xax].DEF_TOOLBAR.dCount
    .while ebx > 0
      dec ebx
      mov xax, [xsi].pBtnTexts
      invoke StrDispose, POINTER ptr [xax + sizeof(POINTER)*xbx]
    .endw
    mov xax, [xsi].pBtnTexts
    MemFree xax
    mov [xsi].pBtnTexts, NULL
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Toolbar.BtnEnable
; Purpose:    Set the enable state of a Toolbar button.
; Arguments:  Arg1: Button ID.
;             Arg2: Enable TRUE or FALSE.
; Return:     Nothing.

Method Toolbar.BtnEnable,, dBtnID:DWORD, dAction:DWORD
  SetObject xcx
  invoke SendMessage, [xcx].hWnd, TB_ENABLEBUTTON, dBtnID, dAction
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Toolbar.BtnHide
; Purpose:    Set the hide state of a Toolbar button.
; Arguments:  Arg1: Button ID.
;             Arg2: Hide TRUE or FALSE.
; Return:     Nothing.

Method Toolbar.BtnHide,, dBtnID:DWORD, dAction:DWORD
  SetObject xcx
  invoke SendMessage, [xcx].hWnd, TB_HIDEBUTTON, dBtnID, dAction
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Toolbar.GetHeight
; Purpose:    Return the height of the Toolbar.
; Arguments:  None.
; Return:     eax = Heigth in pixels.

Method Toolbar.GetHeight
  local TBSize:POINT

  SetObject xcx
  invoke SendMessage, [xcx].hWnd, TB_GETMAXSIZE, 0, addr TBSize
  mov eax, TBSize.y
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Toolbar.GetWidth
; Purpose:    Return the total width of the Toolbar.
; Arguments:  None.
; Return:     eax = Width in pixels.

Method Toolbar.GetWidth
  local TBSize:POINT

  SetObject xcx
  invoke SendMessage, [xcx].hWnd, TB_GETMAXSIZE, 0, addr TBSize
  mov eax, TBSize.x
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Toolbar.Init
; Purpose:    Initialize the Toolbar control.
; Arguments:  Arg1: -> Owner object.
;             Arg2: Parent window HANDLE.
;             Arg3: -> DEF_TOOLBAR structure.
;             Arg4: -> MaskedImageList object for normal icons.
;             Arg5: -> MaskedImageList object for hot icons.
;             Arg6: -> MaskedImageList object for disabled icons.
; Return:     Nothing.

Method Toolbar.Init, uses xbx xsi, pOwner:POINTER, hParent:HWND, pDefStruc:PDEF_TOOLBAR, \
                                   pIlNormal:$ObjPtr(MaskedImageList), \
                                   pIlHot:$ObjPtr(MaskedImageList), \
                                   pIlDisabled:$ObjPtr(MaskedImageList)
  SetObject xsi
  mov xbx, pDefStruc
  assume xbx:PDEF_TOOLBAR
  invoke CreateWindowEx, 0, $OfsCStr("ToolbarWindow32"), [xbx].pTitle, [xbx].dStyle, \
                         [xbx].sdPosX, [xbx].sdPosY, [xbx].dWidth, [xbx].dHeight, hParent, \
                         [xbx].xCtlID, hInstance, NULL
  ACall xsi.Init, pOwner, xax
  mov [xsi].pDefStruc, xbx                              ;Needed by the customization dialog
  .if [xbx].dCount > 0
    mov eax, [xbx].dCount
    imul eax, eax, sizeof(POINTER)
    MemAlloc xax, MEM_INIT_ZERO
    mov [xsi].pBtnTexts, xax                            ;One text PSTRING per button
  .endif
  invoke SendMessage, [xsi].hWnd, TB_SETEXTENDEDSTYLE, 0, \
                      [xbx].dExStyle

  invoke SetWindowText, [xsi].hWnd, [xbx].pTitle
  .if pIlNormal != NULL
    mov xax, pIlNormal
    invoke SendMessage, [xsi].hWnd, TB_SETIMAGELIST, 0, \
                        [xax].$Obj(MaskedImageList).hImageList
  .endif
  .if pIlHot != NULL
    mov xax, pIlHot
    invoke SendMessage, [xsi].hWnd, TB_SETHOTIMAGELIST, 0, \
                        [xax].$Obj(MaskedImageList).hImageList
  .endif
  .if pIlDisabled != NULL
    mov xax, pIlDisabled
    invoke SendMessage, [xsi].hWnd, TB_SETDISABLEDIMAGELIST, 0, \
                        [xax].$Obj(MaskedImageList).hImageList
  .endif

  ;Add the toolbar buttons
  .if [xbx].dCount > 0
    invoke SendMessage, [xsi].hWnd, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0
    mov xax, xbx
    add xax, sizeof(DEF_TOOLBAR)                        ;xax -> buttons data
    invoke SendMessage, [xsi].hWnd, TB_ADDBUTTONS, [xbx].dCount, xax
    invoke SendMessage, [xsi].hWnd, TB_AUTOSIZE, 0, 0   ;Recalculate toolbar size
  .endif

  assume xbx:NOTHING

  Subclass Toolbar                                      ;Uses xsi
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Toolbar.HandleNotify
; Purpose:    Handle the notifications of the customization dialog. The dialog is shown when the
;             user double-clicks a toolbar created with the CCS_ADJUSTABLE style. The owner must
;             call this method from its WM_NOTIFY handler and return its result.
; Arguments:  Arg1: -> NMHDR.
; Return:     eax = Notification result.

Method Toolbar.HandleNotify, uses xbx xdi xsi, pNMHDR:POINTER
  local dMaxChars:DWORD

  SetObject xsi
  mov xdi, pNMHDR
  mov xax, [xdi].NMHDR.hwndFrom
  .if xax != [xsi].hWnd
    xor eax, eax                                        ;Not from this toolbar
    ExitMethod
  .endif

  mov edx, [xdi].NMHDR.code
  .if (edx == TBN_QUERYINSERT) || (edx == TBN_QUERYDELETE)
    mov eax, TRUE                                       ;Every button can be inserted or deleted

  .elseif edx == TBN_INITCUSTOMIZE
    mov eax, TBNRF_HIDEHELP                             ;No help button

  .elseif edx == TBN_GETBUTTONINFO
    ;Return the iItem-th button of the definition. Separators are provided by the dialog itself.
    mov xbx, [xsi].pDefStruc
    .if xbx != NULL
      mov ecx, [xdi].NMTOOLBAR.iItem
      lea xdx, [xbx + sizeof(DEF_TOOLBAR)]              ;xdx -> first TBBUTTON
      xor eax, eax                                      ;eax = Button index
      .while eax < [xbx].DEF_TOOLBAR.dCount
        .ifBitClr [xdx].TBBUTTON.fsStyle, BTNS_SEP
          test ecx, ecx
          jz @@Found
          dec ecx
        .endif
        inc eax
        add xdx, sizeof(TBBUTTON)
      .endw
    .endif
    xor eax, eax                                        ;No more buttons
    ExitMethod

  @@Found:
    mov ebx, eax                                        ;ebx = Button index
    invoke MemClone, addr [xdi].NMTOOLBAR.tbButton, xdx, sizeof(TBBUTTON)
    mov xcx, [xsi].pBtnTexts
    .if xcx != NULL
      mov xax, [xcx + sizeof(POINTER)*xbx]
      .if xax != NULL
        mov [xdi].NMTOOLBAR.tbButton.iString, xax       ;Text of an inserted button
        mov ecx, [xdi].NMTOOLBAR.cchText
        .if ([xdi].NMTOOLBAR.pszText != NULL) && (SDWORD ptr ecx > 1)
          dec ecx                                       ;Room for the ZTC
          mov dMaxChars, ecx                            ;ecx would be overwritten by invoke (x64)
          invoke StrCCopy, [xdi].NMTOOLBAR.pszText, xax, dMaxChars
        .endif
      .endif
    .endif
    mov eax, TRUE

  .elseif edx == TBN_RESET
    OCall xsi.ResetButtons
    xor eax, eax

  .elseif edx == TBN_TOOLBARCHANGE
    invoke SendMessage, [xsi].hWnd, TB_AUTOSIZE, 0, 0
    xor eax, eax

  .else
    xor eax, eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Toolbar.ResetButtons
; Purpose:    Restore the buttons given in the DEF_TOOLBAR structure passed to Init.
; Arguments:  None.
; Return:     Nothing.

Method Toolbar.ResetButtons, uses xbx xdi xsi
  local tbbi:TBBUTTONINFO, dCmdID:DWORD

  SetObject xsi
  ;Remove all buttons
  invoke SendMessage, [xsi].hWnd, TB_BUTTONCOUNT, 0, 0
  mov ebx, eax
  .while ebx > 0
    dec ebx
    invoke SendMessage, [xsi].hWnd, TB_DELETEBUTTON, ebx, 0
  .endw

  ;Add the initial buttons and their texts
  mov xdi, [xsi].pDefStruc
  .if xdi != NULL
    .if [xdi].DEF_TOOLBAR.dCount > 0
      lea xax, [xdi + sizeof(DEF_TOOLBAR)]
      invoke SendMessage, [xsi].hWnd, TB_ADDBUTTONS, [xdi].DEF_TOOLBAR.dCount, xax
      .if [xsi].pBtnTexts != NULL
        mov tbbi.cbSize, sizeof(TBBUTTONINFO)
        mov tbbi.dwMask, TBIF_TEXT
        xor ebx, ebx
        .while ebx < [xdi].DEF_TOOLBAR.dCount
          mov xax, [xsi].pBtnTexts
          mov xax, [xax + sizeof(POINTER)*xbx]
          .if xax != NULL
            mov tbbi.pszText, xax
            imul eax, ebx, sizeof(TBBUTTON)
            mov eax, [xdi + xax + sizeof(DEF_TOOLBAR)].TBBUTTON.idCommand
            mov dCmdID, eax
            invoke SendMessage, [xsi].hWnd, TB_SETBUTTONINFO, dCmdID, addr tbbi
          .endif
          inc ebx
        .endw
      .endif
    .endif
  .endif
  invoke SendMessage, [xsi].hWnd, TB_AUTOSIZE, 0, 0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Toolbar.SetBtnText
; Purpose:    Set the text of a button. The text is also kept for the customization dialog, so
;             that a removed button gets its text back when it is inserted again.
; Arguments:  Arg1: Button command ID.
;             Arg2: -> Text.
; Return:     Nothing.

Method Toolbar.SetBtnText, uses xbx xdi xsi, dCmdID:DWORD, pText:PSTRING
  local tbbi:TBBUTTONINFO

  SetObject xsi
  mov xdi, [xsi].pDefStruc
  .if (xdi != NULL) && ([xsi].pBtnTexts != NULL)
    xor ebx, ebx
    .while ebx < [xdi].DEF_TOOLBAR.dCount
      imul eax, ebx, sizeof(TBBUTTON)
      mov eax, [xdi + xax + sizeof(DEF_TOOLBAR)].TBBUTTON.idCommand
      .if eax == dCmdID
        mov xax, [xsi].pBtnTexts
        lea xax, [xax + sizeof(POINTER)*xbx]
        invoke StrReplaceWithCopy, xax, pText
        .break
      .endif
      inc ebx
    .endw
  .endif

  mov tbbi.cbSize, sizeof(TBBUTTONINFO)
  mov tbbi.dwMask, TBIF_TEXT
  m2m tbbi.pszText, pText, xax
  invoke SendMessage, [xsi].hWnd, TB_SETBUTTONINFO, dCmdID, addr tbbi   ;Fails if not present
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Toolbar.WndProc
; Purpose:    Processing of window messages. Before invoking it, the window must be subclassed.
; Arguments:  Arg1: Message identifier.
;             Arg2: First message parameter.
;             Arg3: Second message parameter.
; Return:     eax = This value is the result of the message processing and depends on the msg ID.
; Note:       Window handle is passed in pSelf (hidden parameter).

Method Toolbar.WndProc,, uMsg:DWORD, wParam:WPARAM, lParam:LPARAM
  ;DbgMessage uMsg,, "Toolbar"
  GetSubclassingInst Toolbar, pSelf
  OCall xax::Toolbar.Dispatch, pSelf, uMsg, wParam, lParam
MethodEnd

endif
