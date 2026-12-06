; ==================================================================================================
; Title:      ChartTabSeriesHost.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm support of ChartTabSeriesHost objects.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;               - One host per series type: it only lists the pages whose pTabTitle matches
;                 its pTitle.
; ==================================================================================================



; ==================================================================================================
;    ChartTabSeriesHost implementation
; ==================================================================================================

IDC_CHT_SETUP_SERIES_STC    equ   5002
IDC_CHT_SETUP_SERIES_CBO    equ   5003

CHT_SERIES_HOST_STRIP       equ   19                    ;Height of the combobox strip in DLUs

;Empty dialog template. The controls are created in OnInitDialog, so that applications need no
;additional resource.
.const
align 4
ChtSeriesHostTmpl   dd    WS_CHILD or WS_CLIPSIBLINGS or DS_CONTROL     ;Style
                    dd    WS_EX_CONTROLPARENT                           ;Extended style
                    dw    0                                             ;Number of controls
                    dw    0, 0, 0, 0                                    ;Position and size
                    dw    0, 0, 0                                       ;No menu, class and title

;Position and size of the controls in DLUs
ChtSeriesHostStcPos RECT  {8, 7, 43, 8}
ChtSeriesHostCboPos RECT  {56, 5, 201, 120}
.code

; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeriesHost.AddPage
; Purpose:    Add the page of a series below the combobox.
; Arguments:  Arg1: -> ChartTabSeries. Its dialog must be a child of the host window.
; Return:     Nothing.

Method ChartTabSeriesHost.AddPage, uses xbx xsi, pPage:$ObjPtr(ChartTabSeries)
  local HostRect:RECT, PageRect:RECT

  SetObject xsi
  mov xbx, pPage
  invoke GetClientRect, [xsi].hWnd, addr HostRect
  invoke GetClientRect, [xbx].$Obj(ChartTabSeries).hWnd, addr PageRect
  mov eax, HostRect.bottom
  sub eax, [xsi].dStripHeight
  .if eax > PageRect.bottom
    mov PageRect.bottom, eax
  .endif
  invoke MoveWindow, [xbx].$Obj(ChartTabSeries).hWnd, 0, [xsi].dStripHeight, \
                     HostRect.right, PageRect.bottom, FALSE
  invoke ShowWindow, [xbx].$Obj(ChartTabSeries).hWnd, SW_HIDE
  mov xcx, [xsi].pSetup
  OCall [xcx].$Obj(ChartSetup).TabSeriesColl::Collection.Insert, xbx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeriesHost.CtlsSet
; Purpose:    Fill the combobox with the names of all series and show the page of the selected one.
; Arguments:  None.
; Return:     Nothing.

Method ChartTabSeriesHost.CtlsSet, uses xbx xdi xsi
  local cText[32]:CHR, hCombo:HWND, dItem:DWORD

  SetObject xsi
  mov hCombo, $invoke(GetDlgItem, [xsi].hWnd, IDC_CHT_SETUP_SERIES_CBO)
  invoke SendMessage, hCombo, CB_RESETCONTENT, 0, 0     ;The names may have changed
  mov dItem, 0
  mov xdi, [xsi].pSetup
  .ColForEach [xdi].$Obj(ChartSetup).TabSeriesColl, ebx
    mov xcx, [xsi].pTitle
    .if [xax].$Obj(ChartTabSeries).pTabTitle == xcx     ;Only the pages of this host
      .if [xsi].pPage == NULL
        mov [xsi].pPage, xax
      .endif
      mov xdi, xax
      mov xcx, [xdi].$Obj(ChartTabSeries).pOwner
      mov xax, [xcx].$Obj(ChartSeries).pName
      .if xax == NULL
        mov eax, dItem
        inc eax
        invoke wsprintf, addr cText, $OfsCStr("Series %d"), eax
        lea xax, cText
      .endif
      invoke SendMessage, hCombo, CB_ADDSTRING, 0, xax
      .if xdi == [xsi].pPage
        invoke SendMessage, hCombo, CB_SETCURSEL, dItem, 0
      .endif
      inc dItem
      mov xdi, [xsi].pSetup
    .endif
  .ColNext
  .if [xsi].pPage != NULL
    OCall xsi.SelectPage, [xsi].pPage
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeriesHost.Init
; Purpose:    Initialize the ChartTabSeriesHost object.
; Arguments:  Arg1: -> Owner object (TabCtrl).
;             Arg2: -> ChartSetup.
; Return:     Nothing.

Method ChartTabSeriesHost.Init, uses xbx xsi, pOwner:POINTER, pSetup:POINTER
  SetObject xsi
  m2m [xsi].pSetup, pSetup, xax
  mov xbx, pOwner
  ACall xsi.Init, pOwner, [xbx].$Obj(TabCtrl).hWnd, offset ChtSeriesHostTmpl, \
                  offset $ObjTmpl(Application).hActiveMlsDlg
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeriesHost.OnCommand
; Purpose:    Event procedure for WM_COMMAND message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method ChartTabSeriesHost.OnCommand, uses xbx xdi xsi, wParam:WPARAM, lParam:LPARAM
  local cText[256]:CHR, cDefName[32]:CHR, dPrevIndex:DWORD, pNewName:PSTRING

  SetObject xsi
  .if DWORD ptr wParam == ((CBN_SELCHANGE shl 16) or IDC_CHT_SETUP_SERIES_CBO)
    invoke SendMessage, lParam, CB_GETCURSEL, 0, 0
    .if eax != CB_ERR
      mov ebx, eax
      mov xdi, [xsi].pPage
      .if xdi != NULL
        OCall xdi::ChartTabSeries.CtlsGet               ;Keep the changes, e.g. a new name
        ;Update only the entry of the previous series and only if its name changed. Rebuilding
        ;the list here (CB_RESETCONTENT) would empty the open dropdown list on every arrow key.
        OCall xsi.PageIndex, xdi
        .if eax != -1
          mov dPrevIndex, eax
          mov xcx, [xdi].$Obj(ChartTabSeries).pOwner
          mov xax, [xcx].$Obj(ChartSeries).pName
          .if xax == NULL
            mov eax, dPrevIndex
            inc eax
            invoke wsprintf, addr cDefName, $OfsCStr("Series %d"), eax
            lea xax, cDefName
          .endif
          mov pNewName, xax
          invoke SendMessage, lParam, CB_GETLBTEXTLEN, dPrevIndex, 0
          .if eax < lengthof cText
            invoke SendMessage, lParam, CB_GETLBTEXT, dPrevIndex, addr cText
            invoke lstrcmp, addr cText, pNewName
          .else
            mov eax, 1                                  ;Too long to compare => update
          .endif
          .if eax != 0
            invoke SendMessage, lParam, CB_DELETESTRING, dPrevIndex, 0
            invoke SendMessage, lParam, CB_INSERTSTRING, dPrevIndex, pNewName
            invoke SendMessage, lParam, CB_SETCURSEL, ebx, 0
          .endif
        .endif
      .endif
      OCall xsi.PageAt, ebx
      .if xax != NULL
        OCall xsi.SelectPage, xax
      .endif
    .endif
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeriesHost.OnCtlColorDlg
; Purpose:    Event procedure for WM_CTLCOLORDLG message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Brush to paint the background.

Method ChartTabSeriesHost.OnCtlColorDlg,, wParam:WPARAM, lParam:LPARAM
  local HC:HIGHCONTRAST

  mov HC.cbSize, sizeof HIGHCONTRAST
  invoke SystemParametersInfo, SPI_GETHIGHCONTRAST, sizeof(HIGHCONTRAST), addr HC, 0
  .ifBitSet HC.dwFlags, HCF_HIGHCONTRASTON
    xor eax, eax
  .else
    invoke GetStockObject, WHITE_BRUSH
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeriesHost.OnInitDialog
; Purpose:    Event procedure for WM_INITDIALOG message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = FALSE.

Method ChartTabSeriesHost.OnInitDialog, uses xbx xdi xsi, wParam:WPARAM, lParam:LPARAM
  local Pos:RECT, hFont:HFONT, hSetupWnd:HWND

  SetObject xsi
  mov xcx, [xsi].pSetup
  m2m hSetupWnd, [xcx].$Obj(ChartSetup).hWnd, xax
  mov hFont, $invoke(SendMessage, hSetupWnd, WM_GETFONT, 0, 0)

  mov Pos.left, 0
  mov Pos.top, 0
  mov Pos.right, 0
  mov Pos.bottom, CHT_SERIES_HOST_STRIP
  invoke MapDialogRect, hSetupWnd, addr Pos             ;Has the font of the pages
  m2m [xsi].dStripHeight, Pos.bottom, eax

  invoke MemClone, addr Pos, offset ChtSeriesHostStcPos, sizeof(RECT)
  invoke MapDialogRect, hSetupWnd, addr Pos
  invoke CreateWindowEx, 0, $OfsCStr("Static"), $OfsCStr("S&eries:"), \
                         WS_CHILD or WS_VISIBLE or SS_RIGHT, \
                         Pos.left, Pos.top, Pos.right, Pos.bottom, \
                         [xsi].hWnd, IDC_CHT_SETUP_SERIES_STC, hInstance, 0
  invoke SendMessage, xax, WM_SETFONT, hFont, FALSE

  invoke MemClone, addr Pos, offset ChtSeriesHostCboPos, sizeof(RECT)
  invoke MapDialogRect, hSetupWnd, addr Pos
  invoke CreateWindowEx, 0, $OfsCStr("ComboBox"), NULL, \
                         WS_CHILD or WS_VISIBLE or WS_TABSTOP or WS_VSCROLL or CBS_DROPDOWNLIST, \
                         Pos.left, Pos.top, Pos.right, Pos.bottom, \
                         [xsi].hWnd, IDC_CHT_SETUP_SERIES_CBO, hInstance, 0
  invoke SendMessage, xax, WM_SETFONT, hFont, FALSE

  ACall xsi.OnInitDialog, wParam, lParam
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeriesHost.PageAt
; Purpose:    Return the page shown at a combobox position.
; Arguments:  Arg1: Combobox index.
; Return:     xax -> ChartTabSeries or NULL.

Method ChartTabSeriesHost.PageAt, uses xbx xdi xsi, dIndex:DWORD
  local dItem:DWORD, pFound:$ObjPtr(ChartTabSeries)

  SetObject xsi
  mov dItem, 0
  mov pFound, NULL
  mov xdi, [xsi].pSetup
  .ColForEach [xdi].$Obj(ChartSetup).TabSeriesColl, ebx
    mov xcx, [xsi].pTitle
    .if [xax].$Obj(ChartTabSeries).pTabTitle == xcx
      mov ecx, dItem
      .if ecx == dIndex
        mov pFound, xax
        .break
      .endif
      inc dItem
    .endif
  .ColNext
  mov xax, pFound
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeriesHost.PageIndex
; Purpose:    Return the combobox position of a page.
; Arguments:  Arg1: -> ChartTabSeries.
; Return:     eax = Combobox index or -1 if not found.

Method ChartTabSeriesHost.PageIndex, uses xbx xdi xsi, pPage:$ObjPtr(ChartTabSeries)
  local dItem:DWORD, dFound:DWORD

  SetObject xsi
  mov dItem, 0
  mov dFound, -1
  mov xdi, [xsi].pSetup
  .ColForEach [xdi].$Obj(ChartSetup).TabSeriesColl, ebx
    mov xcx, [xsi].pTitle
    .if [xax].$Obj(ChartTabSeries).pTabTitle == xcx
      .if xax == pPage
        m2m dFound, dItem, ecx
        .break
      .endif
      inc dItem
    .endif
  .ColNext
  mov eax, dFound
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeriesHost.SelectPage
; Purpose:    Show the page of a series and hide the previous one.
; Arguments:  Arg1: -> ChartTabSeries.
; Return:     Nothing.

Method ChartTabSeriesHost.SelectPage, uses xbx xdi xsi, pPage:$ObjPtr(ChartTabSeries)
  local TCI:TC_ITEM

  SetObject xsi
  mov xbx, pPage
  mov xdi, [xsi].pPage
  .if xdi != NULL && xdi != xbx
    invoke ShowWindow, [xdi].$Obj(ChartTabSeries).hWnd, SW_HIDE
  .endif
  mov [xsi].pPage, xbx
  invoke ShowWindow, [xbx].$Obj(ChartTabSeries).hWnd, SW_SHOW

  ;The tab shows the icon of the series type
  mov TCI.mask_, TCIF_IMAGE
  m2m TCI.iImage, [xbx].$Obj(ChartTabSeries).dIconIndex, eax
  mov xcx, [xsi].pSetup
  invoke SendMessage, [xcx].$Obj(ChartSetup).TabControl.hWnd, TCM_SETITEM, \
                      [xsi].dTabIndex, addr TCI
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeriesHost.Show
; Purpose:    Create the host window from the memory template.
; Arguments:  None.
; Return:     Nothing.

Method ChartTabSeriesHost.Show, uses xsi
  SetObject xsi
  mov xax, $MethodAddr(Dialog.DlgProc)
  invoke CreateDialogIndirectParam, hInstance, [xsi].pTemplate, [xsi].hParent, xax, xsi
MethodEnd
