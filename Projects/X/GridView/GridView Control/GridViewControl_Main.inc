; ==================================================================================================
; Title:      GridViewControl_Main.inc
; Author:     G. Friedrich
; Version:    See GridViewControl.asm
; Purpose:    ObjAsm GridView Control Application.
; ==================================================================================================


CStr szApplication, "OAC_GridViewControl"


Object Application, ApplicationID, SdiApp
  RedefineMethod    Init
  StaticMethod      Startup
  StaticMethod      AddRows,          HWND, DWORD
  StaticMethod      SetupGrid,        HWND

  VirtualEvent      OnCommand,        WM_COMMAND
  VirtualEvent      OnNotify,         WM_NOTIFY
  RedefineMethod    OnSize,           WPARAM, LPARAM

  DefineVariable    hGridLeft,        HWND,       0
  DefineVariable    hGridRight,       HWND,       0
  DefineVariable    hFocusGrid,       HWND,       0
ObjectEnd


.code
; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.AddRows
; Purpose:    Add demo rows to a grid.
; Arguments:  Arg1: Grid window HANDLE.
;             Arg2: Number of rows.
; Return:     Nothing.

Method Application.AddRows, uses xbx xdi xsi, hGrid:HWND, dCount:DWORD
  local RowData[COL_COUNT]:POINTER, cName[64]:CHR, cFile[MAX_PATH]:CHR, dIndex:DWORD

  SetObject xsi
  invoke SendMessage, hGrid, GVM_GETROWCOUNT, 0, 0
  mov dIndex, eax
  xor ebx, ebx
  .while ebx < dCount
    mov eax, dIndex
    add eax, ebx
    inc eax
    mov edi, eax                                        ;edi = running number
    invoke wsprintf, addr cName, $OfsCStr("Item %u"), edi
    invoke wsprintf, addr cFile, $OfsCStr("C:\Data\File_%u.txt"), edi
    lea xax, cName
    mov RowData[COL_NAME*sizeof(POINTER)], xax
    mov eax, edi
    imul eax, 37
    sub eax, 5000
    mov RowData[COL_VALUE*sizeof(POINTER)], xax         ;Only the low DWORD is used
    mov eax, edi
    and eax, 1
    mov RowData[COL_ACTIVE*sizeof(POINTER)], xax
    mov eax, edi
    and eax, 3
    mov RowData[COL_KIND*sizeof(POINTER)], xax
    c2m RowData[COL_MODE*sizeof(POINTER)], $OfsCStr("Auto"), xax
    mov eax, edi
    and eax, 15
    add eax, 'A'
    or eax, HOTKEYF_CONTROL shl 8
    mov RowData[COL_HOTKEY*sizeof(POINTER)], xax
    lea xax, cFile
    mov RowData[COL_FILE*sizeof(POINTER)], xax
    c2m RowData[COL_ACTION*sizeof(POINTER)], $OfsCStr("Run"), xax
    invoke SendMessage, hGrid, GVM_ADDROW, 0, addr RowData
    inc ebx
  .endw
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Init
; Purpose:    Initialize the SDI application object.
; Arguments:  None.
; Return:     Nothing.

Method Application.Init, uses xsi
  local dWndPosX:DWORD, dWndPosY:DWORD, dWndWidth:DWORD, dWndHeight:DWORD

  SetObject xsi
  ACall xsi.Init
  mov dWndWidth, 900
  mov dWndHeight, 500
  mov dWndPosX, $32($invoke(CenterForm, dWndWidth,  $32($invoke(GetSystemMetrics, SM_CXSCREEN))))
  mov dWndPosY, $32($invoke(CenterForm, dWndHeight, $32($invoke(GetSystemMetrics, SM_CYSCREEN))))

  invoke CreateWindowEx, WS_EX_LEFT or WS_EX_APPWINDOW, \
                         offset szApplication, offset szAppTitle, \
                         WS_OVERLAPPEDWINDOW or WS_CLIPCHILDREN, \
                         dWndPosX, dWndPosY, dWndWidth, dWndHeight, \
                         NULL, NULL, hInstance, pSelf

  ;Two independent instances, created like a dialog control (the object is created and destroyed
  ;with the window).
  invoke CreateWindowEx, WS_EX_CLIENTEDGE, offset szGridViewAlias, NULL, \
                         WS_CHILD or WS_VISIBLE or WS_TABSTOP or \
                         GVS_HGRIDLINES or GVS_VGRIDLINES or GVS_NOSEL, \
                         0, 0, 100, 100, [xsi].hWnd, GRID_ID_LEFT, hInstance, NULL
  mov [xsi].hGridLeft, xax
  invoke CreateWindowEx, WS_EX_CLIENTEDGE, offset szGridViewAlias, NULL, \
                         WS_CHILD or WS_VISIBLE or WS_TABSTOP or GVS_HGRIDLINES, \
                         0, 0, 100, 100, [xsi].hWnd, GRID_ID_RIGHT, hInstance, NULL
  mov [xsi].hGridRight, xax
  m2m [xsi].hFocusGrid, [xsi].hGridLeft, xax

  OCall xsi.SetupGrid, [xsi].hGridLeft
  OCall xsi.AddRows, [xsi].hGridLeft, 50
  OCall xsi.SetupGrid, [xsi].hGridRight
  OCall xsi.AddRows, [xsi].hGridRight, 5

  invoke ShowWindow, [xsi].hWnd, SW_SHOWNORMAL
  invoke UpdateWindow, [xsi].hWnd
  invoke SetFocus, [xsi].hGridLeft
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnCommand
; Purpose:    Event procedure for WM_COMMAND message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnCommand, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local Dlg:$Obj(DialogAbout), hIcon:HICON

  SetObject xsi
  ;The grid that had the focus last
  invoke GetFocus
  .if xax == [xsi].hGridLeft || xax == [xsi].hGridRight
    mov [xsi].hFocusGrid, xax
  .endif
  mov xbx, [xsi].hFocusGrid

  mov xax, wParam
  .if ax == IDM_EXIT
    invoke SendMessage, [xsi].hWnd, WM_SYSCOMMAND, SC_CLOSE, NULL
  .elseif ax == IDM_SCHEME_SYSTEM
    invoke SendMessage, [xsi].hGridLeft, GVM_SETCOLORSCHEME, GVCS_SYSTEM, 0
    invoke SendMessage, [xsi].hGridRight, GVM_SETCOLORSCHEME, GVCS_SYSTEM, 0
  .elseif ax == IDM_SCHEME_LIGHT
    invoke SendMessage, [xsi].hGridLeft, GVM_SETCOLORSCHEME, GVCS_LIGHT, 0
    invoke SendMessage, [xsi].hGridRight, GVM_SETCOLORSCHEME, GVCS_LIGHT, 0
  .elseif ax == IDM_SCHEME_DARK
    invoke SendMessage, [xsi].hGridLeft, GVM_SETCOLORSCHEME, GVCS_DARK, 0
    invoke SendMessage, [xsi].hGridRight, GVM_SETCOLORSCHEME, GVCS_DARK, 0
  .elseif ax == IDM_ADD_ROWS
    invoke SetCursor, $invoke(LoadCursor, 0, IDC_WAIT)
    OCall xsi.AddRows, xbx, 10000
    invoke SetCursor, $invoke(LoadCursor, 0, IDC_ARROW)
  .elseif ax == IDM_DELETE_ROW
    invoke SendMessage, xbx, GVM_GETCURROW, 0, 0
    invoke SendMessage, xbx, GVM_DELROW, xax, 0
  .elseif ax == IDM_CLEAR
    invoke SendMessage, xbx, GVM_RESETCONTENT, 0, 0
  .elseif ax == IDM_ABOUT
    New Dlg::DialogAbout
    mov hIcon, $invoke(LoadIcon, hInstance, offset szIcoName)
    OCall Dlg::DialogAbout.Init, xsi, [xsi].hWnd, hIcon, offset szAboutText
    OCall Dlg::DialogAbout.Show
    OCall Dlg::DialogAbout.Done
    invoke DestroyIcon, hIcon
  .else
    invoke DefWindowProc, [xsi].hWnd, WM_COMMAND, wParam, lParam
    ExitMethod
  .endif
  invoke SetFocus, xbx
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnNotify
; Purpose:    Event procedure for WM_NOTIFY message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     Nothing.

Method Application.OnNotify, uses xbx xdi xsi, wParam:WPARAM, lParam:LPARAM
  local OFN:OPENFILENAME, cBuffer[GV_BUFFER_CHARS]:CHR

  SetObject xsi
  mov xdi, lParam
  mov xax, wParam
  .if xax == GRID_ID_LEFT || xax == GRID_ID_RIGHT
    mov eax, [xdi].NMHDR.code
    .if eax == GVN_HEADERCLICK
      invoke SendMessage, [xdi].NMHDR.hwndFrom, GVM_COLUMNSORT, [xdi].GV_NOTIFY.dCol, GVSORT_INVERT

    .elseif eax == GVN_BUTTONCLICK
      .if [xdi].GV_NOTIFY.dCol == COL_FILE
        ;lpdata -> current text (GV_BUFFER_CHARS characters). Return the new text in it.
        invoke lstrcpyn, addr cBuffer, [xdi].GV_NOTIFY.pData, lengthof(cBuffer)
        invoke MemZero, addr OFN, sizeof(OFN)
        mov OFN.lStructSize, sizeof(OFN)
        m2m OFN.hwndOwner, [xsi].hWnd, xax
        lea xax, cBuffer
        mov OFN.lpstrFile, xax
        mov OFN.nMaxFile, lengthof(cBuffer)
        mov OFN.Flags, OFN_HIDEREADONLY or OFN_PATHMUSTEXIST
        invoke GetOpenFileName, addr OFN
        .if eax != FALSE
          invoke lstrcpy, [xdi].GV_NOTIFY.pData, addr cBuffer
          mov [xdi].GV_NOTIFY.dCancel, FALSE
        .else
          mov [xdi].GV_NOTIFY.dCancel, TRUE
        .endif
      .else
        mov eax, [xdi].GV_NOTIFY.dRow
        inc eax
        invoke wsprintf, addr cBuffer, $OfsCStr("Action of row %u"), eax
        invoke MessageBox, [xsi].hWnd, addr cBuffer, offset szAppTitle, MB_OK or MB_ICONINFORMATION
        mov [xdi].GV_NOTIFY.dCancel, TRUE               ;Keep the button text
      .endif

    .elseif eax == GVN_BEFOREUPDATE
      ;The name must not be empty
      .if [xdi].GV_NOTIFY.dCol == COL_NAME
        mov xax, [xdi].GV_NOTIFY.pData
        .if CHR ptr [xax] == 0
          invoke MessageBeep, MB_ICONWARNING
          mov [xdi].GV_NOTIFY.dCancel, TRUE
        .endif
      .endif
    .endif
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnSize
; Purpose:    Event procedure for WM_SIZE message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method Application.OnSize, uses xbx xdi xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  .if wParam != SIZE_MINIMIZED && [xsi].hGridLeft != 0
    mov xax, lParam
    movzx ebx, ax                                       ;Width
    shr eax, 16
    movzx edi, ax                                       ;Height
    mov eax, ebx
    shr eax, 1
    sub eax, 2
    invoke MoveWindow, [xsi].hGridLeft, 0, 0, eax, edi, TRUE
    mov eax, ebx
    shr eax, 1
    add eax, 2
    sub ebx, eax
    invoke MoveWindow, [xsi].hGridRight, eax, 0, ebx, edi, TRUE
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.SetupGrid
; Purpose:    Add the demo columns to a grid.
; Arguments:  Arg1: Grid window HANDLE.
; Return:     Nothing.

Method Application.SetupGrid, uses xsi, hGrid:HWND
  local ColDef:GV_COLUMNDEF, dDpi:DWORD, hDC:HDC

  SetObject xsi
  mov hDC, $invoke(GetDC, hGrid)
  invoke GetDeviceCaps, hDC, LOGPIXELSY                ;System DPI is fine for the demo
  mov dDpi, eax
  invoke ReleaseDC, hGrid, hDC

  invoke MemZero, addr ColDef, sizeof(ColDef)
  invoke MulDiv, 110, dDpi, 96
  mov ColDef.dWidth, eax
  c2m ColDef.pHdrText, $OfsCStr("Name"), xax
  mov ColDef.dType, GVCT_EDITTEXT
  mov ColDef.dTextMax, 63
  invoke SendMessage, hGrid, GVM_ADDCOL, 0, addr ColDef

  invoke MulDiv, 70, dDpi, 96
  mov ColDef.dWidth, eax
  c2m ColDef.pHdrText, $OfsCStr("Value"), xax
  mov ColDef.dHdrAlign, GVA_RIGHT
  mov ColDef.dCellAlign, GVA_RIGHT
  mov ColDef.dType, GVCT_EDITLONG
  mov ColDef.dTextMax, 0
  invoke SendMessage, hGrid, GVM_ADDCOL, 0, addr ColDef

  invoke MulDiv, 55, dDpi, 96
  mov ColDef.dWidth, eax
  c2m ColDef.pHdrText, $OfsCStr("Active"), xax
  mov ColDef.dHdrAlign, GVA_CENTER
  mov ColDef.dCellAlign, GVA_CENTER
  mov ColDef.dType, GVCT_CHECKBOX
  invoke SendMessage, hGrid, GVM_ADDCOL, 0, addr ColDef

  invoke MulDiv, 80, dDpi, 96
  mov ColDef.dWidth, eax
  c2m ColDef.pHdrText, $OfsCStr("Kind"), xax
  mov ColDef.dHdrAlign, GVA_LEFT
  mov ColDef.dCellAlign, GVA_LEFT
  mov ColDef.dType, GVCT_COMBOBOX
  invoke SendMessage, hGrid, GVM_ADDCOL, 0, addr ColDef

  invoke MulDiv, 80, dDpi, 96
  mov ColDef.dWidth, eax
  c2m ColDef.pHdrText, $OfsCStr("Mode"), xax
  mov ColDef.dType, GVCT_EDITCOMBOBOX
  mov ColDef.dTextMax, 31
  invoke SendMessage, hGrid, GVM_ADDCOL, 0, addr ColDef

  invoke MulDiv, 90, dDpi, 96
  mov ColDef.dWidth, eax
  c2m ColDef.pHdrText, $OfsCStr("Hot key"), xax
  mov ColDef.dType, GVCT_HOTKEY
  mov ColDef.dTextMax, 0
  invoke SendMessage, hGrid, GVM_ADDCOL, 0, addr ColDef

  invoke MulDiv, 160, dDpi, 96
  mov ColDef.dWidth, eax
  c2m ColDef.pHdrText, $OfsCStr("File"), xax
  mov ColDef.dType, GVCT_EDITBUTTON
  mov ColDef.dTextMax, MAX_PATH - 1
  invoke SendMessage, hGrid, GVM_ADDCOL, 0, addr ColDef

  invoke MulDiv, 60, dDpi, 96
  mov ColDef.dWidth, eax
  c2m ColDef.pHdrText, $OfsCStr("Action"), xax
  mov ColDef.dHdrAlign, GVA_CENTER
  mov ColDef.dType, GVCT_BUTTON
  mov ColDef.dTextMax, 0
  invoke SendMessage, hGrid, GVM_ADDCOL, 0, addr ColDef

  ;Combo box items: data = order of addition, the list is sorted
  invoke SendMessage, hGrid, GVM_COMBOADDSTRING, COL_KIND, $OfsCStr("Alpha")
  invoke SendMessage, hGrid, GVM_COMBOADDSTRING, COL_KIND, $OfsCStr("Beta")
  invoke SendMessage, hGrid, GVM_COMBOADDSTRING, COL_KIND, $OfsCStr("Gamma")
  invoke SendMessage, hGrid, GVM_COMBOADDSTRING, COL_KIND, $OfsCStr("Delta")
  invoke SendMessage, hGrid, GVM_COMBOADDSTRING, COL_MODE, $OfsCStr("Auto")
  invoke SendMessage, hGrid, GVM_COMBOADDSTRING, COL_MODE, $OfsCStr("Manual")
  invoke SendMessage, hGrid, GVM_COMBOADDSTRING, COL_MODE, $OfsCStr("Off")
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Startup
; Purpose:    Register the Application window class with the operating system.
; Arguments:  None.
; Return:     Nothing.

Method Application.Startup
  local WC:WNDCLASSEX

  mov WC.cbSize, sizeof(WNDCLASSEX)
  m2z WC.style
  m2m WC.lpfnWndProc, $MethodAddr(Application.WndProc), xax
  m2z WC.cbClsExtra
  m2z WC.cbWndExtra
  m2m WC.hInstance, hInstance, xax
  mov WC.hbrBackground, COLOR_BTNFACE + 1
  c2m WC.lpszMenuName, $OfsCStr("MENU_APP"), xax
  c2m WC.lpszClassName, offset szApplication, xax
  mov WC.hIcon, $invoke(LoadIcon, hInstance, offset szIcoName)
  mov WC.hCursor, $invoke(LoadCursor, 0, IDC_ARROW)
  m2z WC.hIconSm

  invoke RegisterClassEx, addr WC
MethodEnd
