; ==================================================================================================
; Title:      MsgBox_TX.inc
; Author:     G. Friedrich
; Version:    C.1.8
; Purpose:    ObjAsm support of MsgBox dialogs.
;             It displays the MessageBox of the OS with two optional extensions:
;               - MB_TEXTVIEW: the text is markup, rendered by a TextView control.
;               - A custom non client area (NC_THEME, see Window.inc), installed with
;                 SetMsgBoxThemes and selected per call by the MB_ICONxxx flag.
;             Without both, the call is a plain MessageBox and no hook is set.
; Notes:      Version C.1.8, November 2025
;               - ThmMsgBox merged into MsgBox. The TextView rendering is now optional and
;                 selected with MB_TEXTVIEW (BIT22). ThmMsgBox_TX.inc is removed.
;               - SetMsgBoxNCThemes / SetMsgBoxNCFlash renamed to SetMsgBoxThemes /
;                 SetMsgBoxFlash. SetThmMsgBoxThemes / SetThmMsgBoxFlash are removed.
;               - MB_TEXTVIEW is masked before the flags reach the MessageBox API.
;               - Without MB_TEXTVIEW and without a theme for the style, the call is a plain
;                 MessageBox, no hook is set (taken from ThmMsgBox).
;               - The TextView instance lives in the stack frame of MsgBox instead of the heap,
;                 so it can no longer fail to be allocated.
;               - The grey band at the bottom is drawn on every WM_PAINT. It was drawn once
;                 only, and since WM_ERASEBKGND is suppressed, it was lost when the box was
;                 covered and uncovered.
;               - With a custom frame and without MB_TEXTVIEW, the icon is moved MBX_ICON_SHIFT
;                 and the static text control MBX_TEXT_SHIFT pixels to the right, so that both
;                 sit symmetrically in the client area.
;             Version C.1.7, November 2025
;               - Same mechanism as ThmMsgBox_TX.inc. The dialog is found by a WH_CBT hook when
;                 it is created and the call information travels in a thread local slot. The
;                 caption is no longer a transfer channel: MessageBox lays the box out with the
;                 real caption, which also sets the minimum width of the TextView.
;               - The dialog is subclassed, its original window procedure is kept and called with
;                 CallWindowProc instead of DefDlgProc.
;               - The MessageBox initializes itself first, the custom frame and the TextView
;                 layout follow.
;               - The custom frame only receives the frame messages once its theme is installed.
;               - Controls are put back where the MessageBox laid them out once the frame is
;                 installed, and the window size is locked against later resizing.
;               - WM_HELP reached the default procedure twice, now once.
;             Version C.1.6, November 2025
;               - Close button test masks MB_TYPEMASK only, so MB_DEFBUTTONx, MB_TOPMOST etc. no
;                 longer hide it. MB_CANCELTRYCONTINUE added.
;               - NCF_KEEP_SIZE, NCF_SQUARE_CORNERS and NCF_BTN_HELP are removed from the theme
;                 copy, as the comment always said. No window region, the drop shadow stays.
;               - The hook procedure calls CallNextHookEx.
;             Version C.1.5, November 2025
;               - The non client style of a message box can carry a frame flashing pattern.
;                 SetMsgBoxNCFlash sets it per style, SetMsgBoxNCThemes clears it.
;               - Optional custom non client area. SetMsgBoxNCThemes installs up to three
;                 NC_THEME structures (default, warning, error), which are selected by the
;                 MB_ICONxxx flag of each call. Without them nothing changes and the dialog
;                 keeps the standard frame of the OS.
;             Version C.1.4, June 2021
;               - Header added to transfer caption to properly identify the MsgBox window.
;             Version C.1.3, February 2021
;               - TextView internal update changes. GetExtent replaced.
;             Version C.1.2, May 2020
;               - Initial release.
;               - The arguments passed to the function are almost the same es the original API.
;               - If an icon is specified, e.g MB_ICONERROR, a text indentation of 65px is
;                 recommended.
;               - Don't use GWLP_USERDATA. It is used internally by the MessageBox implementation.
; ==================================================================================================


% include &MacPath&WinHelpers.inc
% include &MacPath&ConstDiv.inc
% include &IncPath&Windows\CommCtrl.inc
% include &IncPath&Windows\richedit.inc

LoadObjects Primer, Stream
LoadObjects Collection, DataCollection, SortedCollection, SortedDataCollection, XWCollection
LoadObjects WinPrimer, Window, TextView


ifndef TLS_OUT_OF_INDEXES
  TLS_OUT_OF_INDEXES     equ 0FFFFFFFFh
endif
ifndef MB_TYPEMASK
  MB_TYPEMASK            equ 0000000Fh
endif
ifndef MB_CANCELTRYCONTINUE
  MB_CANCELTRYCONTINUE   equ 00000006h
endif
ifndef MB_TEXTVIEW
  MB_TEXTVIEW            equ 00400000h          ;BIT22, see ObjMem.inc
endif

MBX_BTN_MAX_COUNT  equ 4      ;Max number of buttons shown on the dialog
MBX_MAX_CTRLS      equ 16     ;Controls of the dialog whose position is kept

MBX_ButtonInfo struc          ;Collected information of each button
  hWnd        HWND  ?
  Rect        RECT  {}
MBX_ButtonInfo ends

MBX_CtrlPos struc             ;Position of a control as the MessageBox laid it out
  hCtrl       HWND  ?
  Rect        RECT  {}        ;Client coordinates of the dialog
MBX_CtrlPos ends

MBX_DlgInfo struc
  hHook        HANDLE    ?    ;CBT hook, NULL once it is released
  pPrevWndProc POINTER   ?    ;Window procedure of the dialog before it was subclassed
  hDlg         HWND      ?    ;Dialog HANDLE
  pText        PSTRING   ?    ;Main text markup string
  pTextView    POINTER   ?    ;-> TextView instance in the frame of MsgBox, NULL = no TextView
  dOptions     DWORD     ?    ;MB_xxx, MB_TEXTVIEW masked
  dBandHeight  DWORD     ?    ;Drawing help, height of grey band at the bottom of the dialog
  dBtnCount    DWORD     ?    ;Index into MsgBoxBtns
  dFlags       DWORD     ?    ;MBXF_xxx
  pNCWnd       POINTER   ?    ;Window object rendering the non client area, NULL = none
  pNCTheme     PNC_THEME ?    ;Theme chosen for this call, NULL = standard OS frame
  dNCPeriod    DWORD     ?    ;Frame flashing of this call, 0 = none
  dNCPattern   DWORD     ?
  dNCBits      DWORD     ?
  dWndWidth    DWORD     ?    ;Locked window size, see WM_WINDOWPOSCHANGING
  dWndHeight   DWORD     ?
  dCtrlCount   DWORD     ?    ;Entries used in Ctrls
  Ctrls        MBX_CtrlPos MBX_MAX_CTRLS DUP({})                 ;Layout of the MessageBox
  NCTheme      NC_THEME  {}   ;Working copy, adapted to what a message box window can do
  Buttons      MBX_ButtonInfo MBX_BTN_MAX_COUNT DUP({?})       ;Button information
MBX_DlgInfo ends

MBX_ICON_MASK            equ 0F0h             ;MB_ICONHAND ... MB_ICONASTERISK

; Non client styles used by all MsgBox calls of the process. A style is a theme plus an optional
; frame flashing pattern. They are installed once and picked per call according to the MB_ICONxxx
; flag. As long as no style has a theme, which is the initial state, the message box keeps the
; standard frame of the OS and nothing of the non client code below is reached.

MBX_NCSTYLE struc
  pTheme      PNC_THEME ?     ;NULL = fall back to the default style
  dPeriod     DWORD     ?     ;Duration of one flashing step in ms, 0 = no flashing
  dPattern    DWORD     ?     ;Flashing pattern, see Window.SetNCFlash
  dBits       DWORD     ?     ;Bits of the pattern in use
MBX_NCSTYLE ends

MBXNC_DEFAULT            equ 0                ;Used when no icon flag matches
MBXNC_WARNING            equ 1                ;MB_ICONWARNING / MB_ICONEXCLAMATION
MBXNC_ERROR              equ 2                ;MB_ICONERROR / MB_ICONSTOP / MB_ICONHAND
MBXNC_STYLE_COUNT        equ 3

externdef MBXNCStyles:MBX_NCSTYLE
externdef dMBXTlsIndex:DWORD
MBX_GetTlsIndex proto

if TARGET_STR_TYPE eq STR_TYPE_ANSI           ;Compile only once. These procs are valid for ANSI and WIDE

.data
MBXNCStyles   MBX_NCSTYLE MBXNC_STYLE_COUNT DUP({NULL, 0, 0, 0})
dMBXTlsIndex  DWORD       TLS_OUT_OF_INDEXES  ;Thread local slot, allocated on first use

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  SetMsgBoxThemes
; Purpose:    Set the non client themes used by the following MsgBox calls.
; Arguments:  Arg1: -> NC_THEME used when no other theme matches, NULL = standard OS frame.
;             Arg2: -> NC_THEME used for MB_ICONWARNING, NULL = take Arg1.
;             Arg3: -> NC_THEME used for MB_ICONERROR, NULL = take Arg1.
; Return:     Nothing.
; Note:       The themes must stay alive while message boxes are shown, so static structures
;             like the ones in NCStaticThemes.inc are the normal case. The flags of the theme
;             are adapted to the dialog when it is created, the structure itself is not
;             modified.
;             The flashing of all three styles is switched off here, so this call defines the
;             complete appearance. Call SetMsgBoxFlash afterwards to add a pattern, never
;             before.

align ALIGN_CODE
SetMsgBoxThemes proc uses xbx pDefault:POINTER, pWarning:POINTER, pError:POINTER
  lea xbx, MBXNCStyles
  m2m [xbx + MBXNC_DEFAULT*sizeof(MBX_NCSTYLE)].MBX_NCSTYLE.pTheme, pDefault, xax
  m2m [xbx + MBXNC_WARNING*sizeof(MBX_NCSTYLE)].MBX_NCSTYLE.pTheme, pWarning, xax
  m2m [xbx + MBXNC_ERROR*sizeof(MBX_NCSTYLE)].MBX_NCSTYLE.pTheme, pError, xax
  m2z [xbx + MBXNC_DEFAULT*sizeof(MBX_NCSTYLE)].MBX_NCSTYLE.dPeriod
  m2z [xbx + MBXNC_WARNING*sizeof(MBX_NCSTYLE)].MBX_NCSTYLE.dPeriod
  m2z [xbx + MBXNC_ERROR*sizeof(MBX_NCSTYLE)].MBX_NCSTYLE.dPeriod
  ret
SetMsgBoxThemes endp

; --------------------------------------------------------------------------------------------------
; Procedure:  SetMsgBoxFlash
; Purpose:    Let the frame of one message box style flash while the box is shown.
; Arguments:  Arg1: Style to change, MBXNC_DEFAULT, MBXNC_WARNING or MBXNC_ERROR.
;             Arg2: Duration of one flashing step in ms. Zero switches the flashing off.
;             Arg3: Pattern, a binary sequence of up to 32 steps (see Window.SetNCFlash).
;             Arg4: Number of bits of the pattern that are in use.
; Return:     Nothing.
; Note:       The alternate color set of the theme is what the flashing shows, so a theme whose
;             alternate set repeats the active one blinks invisibly. NCBlinkWarningTheme and
;             NCBlinkErrorTheme are the two that carry a different one.

align ALIGN_CODE
SetMsgBoxFlash proc uses xbx dStyle:DWORD, dPeriod:DWORD, dPattern:DWORD, dBitCount:DWORD
  mov eax, dStyle
  .if eax >= MBXNC_STYLE_COUNT
    ret                                                 ;Unknown style, nothing is changed
  .endif
  imul eax, eax, sizeof(MBX_NCSTYLE)
  lea xbx, MBXNCStyles
  add xbx, xax
  m2m [xbx].MBX_NCSTYLE.dPeriod, dPeriod, ecx
  m2m [xbx].MBX_NCSTYLE.dPattern, dPattern, ecx
  m2m [xbx].MBX_NCSTYLE.dBits, dBitCount, ecx
  ret
SetMsgBoxFlash endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MBX_GetTlsIndex
; Purpose:    Deliver the thread local slot that carries the MBX_DlgInfo of the running call to
;             the hook procedure.
; Arguments:  None.
; Return:     eax = TLS index or TLS_OUT_OF_INDEXES if none could be allocated.
; Note:       The slot is allocated on first use and kept for the lifetime of the process. Two
;             threads may race for it; the loser frees its own slot and takes the winner's.

align ALIGN_CODE
MBX_GetTlsIndex proc
  local dIndex:DWORD

  mov eax, dMBXTlsIndex
  .if eax == TLS_OUT_OF_INDEXES
    invoke TlsAlloc
    .if eax != TLS_OUT_OF_INDEXES
      mov dIndex, eax
      mov ecx, eax
      mov eax, TLS_OUT_OF_INDEXES
      lock cmpxchg dMBXTlsIndex, ecx
      .if !ZERO?                                        ;Another thread was faster, eax = its slot
        xchg eax, dIndex                                ;dIndex = winner, eax = own slot
        invoke TlsFree, eax
      .endif
      mov eax, dIndex
    .endif
  .endif
  ret
MBX_GetTlsIndex endp

endif

; --------------------------------------------------------------------------------------------------
; Procedure:  MBX_SelectNCStyle
; Purpose:    Choose the non client style that fits the flags of a MsgBox call.
; Arguments:  Arg1: MsgBox flags (MB_xxx).
; Return:     xax -> MBX_NCSTYLE. Its pTheme is NULL if the standard OS frame should be used.

.code
align ALIGN_CODE
MBX_SelectNCStyle proc private dFlags:DWORD
  mov eax, dFlags
  and eax, MBX_ICON_MASK
  .if eax == MB_ICONHAND                                ;= MB_ICONERROR = MB_ICONSTOP
    mov ecx, MBXNC_ERROR
  .elseif eax == MB_ICONEXCLAMATION                     ;= MB_ICONWARNING
    mov ecx, MBXNC_WARNING
  .else
    mov ecx, MBXNC_DEFAULT
  .endif
  imul ecx, ecx, sizeof(MBX_NCSTYLE)
  lea xax, MBXNCStyles
  add xax, xcx
  ;A style without a theme is not configured, the default style answers for it. MBXNC_DEFAULT is
  ;the first entry of the table, so that is where the fall back points.
  .if [xax].MBX_NCSTYLE.pTheme == NULL
    lea xax, MBXNCStyles
  .endif
  ret
MBX_SelectNCStyle endp

; --------------------------------------------------------------------------------------------------

%CStr MBX_DlgInfo_&TARGET_SUFFIX, "MBX_DlgInfo&TARGET_SUFFIX"

MBX_TEXTVIEW_CTLID  equ 0FFFFh                          ;Reuse the ID of the static text control
MBX_ICON_CTLID      equ 14h                             ;ID of the static control holding the icon
MBX_ICON_SHIFT      equ 4                               ;Pixels the icon is moved to the right with
                                                        ;   a custom frame (no TextView)
MBX_TEXT_SHIFT      equ 8                               ;Pixels the static text control is moved to
                                                        ;   the right with a custom frame (no TextView)

MBXF_TEXTVIEW       equ BIT00                           ;MB_TEXTVIEW, the text is rendered by TextView
MBXF_THEMED         equ BIT01                           ;The Window object answers the frame messages
MBXF_SIZE_LOCKED    equ BIT02                           ;dWndWidth/dWndHeight are enforced
MBXF_TV_ALIVE       equ BIT03                           ;TextView.Init was called, Done is due

align ALIGN_CODE
MBX_EnumDlgItems proc private uses xbx xdi hItem:HWND, lParam:LPARAM
  mov xbx, lParam
  .if [xbx].MBX_DlgInfo.dBtnCount < MBX_BTN_MAX_COUNT
    invoke GetMenu, hItem                               ;Get the control ID stored as hMenu
    .if eax <= IDCONTINUE                               ;Last known button ID
      imul eax, [xbx].MBX_DlgInfo.dBtnCount, sizeof(MBX_ButtonInfo)
      lea xdi, [xbx + xax].MBX_DlgInfo.Buttons
      mrm [xdi].MBX_ButtonInfo.hWnd, hItem, xcx
      invoke GetWindowRect, xcx, addr [xdi].MBX_ButtonInfo.Rect

      ;Calculate with, height and client position of each button
      mov ecx, [xdi].MBX_ButtonInfo.Rect.bottom
      sub ecx, [xdi].MBX_ButtonInfo.Rect.top
      mov [xdi].MBX_ButtonInfo.Rect.bottom, ecx

      mov edx, [xdi].MBX_ButtonInfo.Rect.right
      sub edx, [xdi].MBX_ButtonInfo.Rect.left
      mov [xdi].MBX_ButtonInfo.Rect.right, edx
      invoke ScreenToClient, [xbx].MBX_DlgInfo.hDlg, addr [xdi].MBX_ButtonInfo.Rect.left

      add [xbx].MBX_DlgInfo.dBtnCount, 1                ;Move index to next MBX_ButtonInfo
    .endif
    mov eax, TRUE                                       ;Continue enumeration
  .else
    xor eax, eax                                        ;Stop enumeration
  .endif
  ret
MBX_EnumDlgItems endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MBX_EnumSaveCtrl
; Purpose:    EnumChildWindows callback that records the position of each control of the dialog.
; Arguments:  Arg1: Control HANDLE.
;             Arg2: -> MBX_DlgInfo.
; Return:     eax = TRUE to continue, FALSE when the table is full.
; Note:       Only direct children of the dialog are recorded, EnumChildWindows also delivers
;             their descendants.

align ALIGN_CODE
MBX_EnumSaveCtrl proc private uses xbx xdi hCtrl:HWND, lParam:LPARAM
  mov xdi, lParam
  .if [xdi].MBX_DlgInfo.dCtrlCount >= MBX_MAX_CTRLS
    xor eax, eax                                        ;Table full, stop
    ret
  .endif
  invoke GetParent, hCtrl
  .if xax == [xdi].MBX_DlgInfo.hDlg
    mov eax, [xdi].MBX_DlgInfo.dCtrlCount
    imul eax, eax, sizeof(MBX_CtrlPos)
    lea xbx, [xdi].MBX_DlgInfo.Ctrls
    add xbx, xax
    m2m [xbx].MBX_CtrlPos.hCtrl, hCtrl, xax
    invoke GetWindowRect, hCtrl, addr [xbx].MBX_CtrlPos.Rect
    invoke MapWindowPoints, NULL, [xdi].MBX_DlgInfo.hDlg, addr [xbx].MBX_CtrlPos.Rect, 2
    inc [xdi].MBX_DlgInfo.dCtrlCount
  .endif
  mov eax, TRUE
  ret
MBX_EnumSaveCtrl endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MBX_ShiftCtrl
; Purpose:    Move a control of the dialog horizontally, keeping its size and vertical position.
; Arguments:  Arg1: Dialog HANDLE.
;             Arg2: Control ID.
;             Arg3: Horizontal offset in pixels, positive = to the right.
; Return:     Nothing. A missing control is ignored.

align ALIGN_CODE
MBX_ShiftCtrl proc private uses xbx hDlg:HWND, dCtlID:DWORD, sdOffset:SDWORD
  local CtlRect:RECT

  invoke GetDlgItem, hDlg, dCtlID
  .if xax != NULL
    mov xbx, xax
    invoke GetWindowRect, xbx, addr CtlRect
    invoke MapWindowPoints, NULL, hDlg, addr CtlRect, 2
    mov eax, sdOffset
    add CtlRect.left, eax
    invoke SetWindowPos, xbx, NULL, CtlRect.left, CtlRect.top, 0, 0, \
                         SWP_NOZORDER or SWP_NOACTIVATE or SWP_NOSIZE
  .endif
  ret
MBX_ShiftCtrl endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MBX_NCProc
; Purpose:    Hand a message to the Window object that renders the non client area of the dialog.
; Arguments:  Arg1: -> Window object.
;             Arg2: Message ID.
;             Arg3: wParam.
;             Arg4: lParam.
;             Arg5: -> DWORD receiving TRUE if the object answered the message.
; Return:     eax = Result of the event method, undefined if the message was not handled.
; Note:       These are the messages the Window object declares as events for the frame. They
;             are listed here instead of using DispatchEvent, because the dispatcher of the
;             object expects the instance in GWLP_USERDATA, a slot that belongs to the
;             MessageBox implementation and must not be touched.

align ALIGN_CODE
MBX_NCProc proc private uses xbx pWnd:POINTER, uMsg:DWORD, wParam:WPARAM, lParam:LPARAM, \
                        pHandled:POINTER
  mov xbx, pWnd
  mov xcx, pHandled
  mov dword ptr [xcx], TRUE                             ;Taken back below if nothing matches
  mov eax, uMsg
  .if eax == WM_GETOBJECTINSTANCE
    ;The flashing timer looks its object up with this message, it only has the window HANDLE.
    OCall xbx::Window.OnGetObjectInstance, wParam, lParam
  .elseif eax == WM_NCCALCSIZE
    OCall xbx::Window.OnNcCalcSize, wParam, lParam
  .elseif eax == WM_NCPAINT
    OCall xbx::Window.OnNcPaint, wParam, lParam
  .elseif eax == WM_NCACTIVATE
    OCall xbx::Window.OnNcActivate, wParam, lParam
  .elseif eax == WM_NCHITTEST
    OCall xbx::Window.OnNcHitTest, wParam, lParam
  .elseif eax == WM_NCLBUTTONDOWN
    OCall xbx::Window.OnNcLButtonDown, wParam, lParam
  .elseif eax == WM_NCLBUTTONUP
    OCall xbx::Window.OnNcLButtonUp, wParam, lParam
  .elseif eax == WM_NCMOUSEMOVE
    OCall xbx::Window.OnNcMouseMove, wParam, lParam
  .elseif eax == WM_NCMOUSELEAVE
    OCall xbx::Window.OnNcMouseLeave, wParam, lParam
  .elseif eax == WM_MOUSEMOVE || eax == WM_LBUTTONUP
    ;These two belong to the dialog, the object only needs them while a caption button holds
    ;the mouse capture. Without this test the MessageBox would never see them again.
    invoke GetCapture
    .if xax == [xbx].$Obj(Window).hWnd
      .if uMsg == WM_MOUSEMOVE
        OCall xbx::Window.OnMouseMove, wParam, lParam
      .else
        OCall xbx::Window.OnLButtonUp, wParam, lParam
      .endif
    .else
      mov xcx, pHandled
      mov dword ptr [xcx], FALSE
      xor eax, eax
    .endif
  .elseif eax == WM_SETTEXT
    OCall xbx::Window.OnSetText, wParam, lParam
  .elseif eax == WM_SETICON
    OCall xbx::Window.OnSetIcon, wParam, lParam
  .elseif eax == WM_WINDOWPOSCHANGED
    OCall xbx::Window.OnWindowPosChanged, wParam, lParam
  .elseif eax == WM_THEMECHANGED
    OCall xbx::Window.OnThemeChanged, wParam, lParam
  .elseif eax == WM_NCUAHDRAWCAPTION
    OCall xbx::Window.OnUAHDrawCaption, wParam, lParam
  .elseif eax == WM_NCUAHDRAWFRAME
    OCall xbx::Window.OnUAHDrawFrame, wParam, lParam
  .else
    mov xcx, pHandled
    mov dword ptr [xcx], FALSE
    xor eax, eax
  .endif
  ret
MBX_NCProc endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MBX_WndProc
; Purpose:    Window procedure that subclasses the MessageBox dialog.
; Arguments:  Arg1: Dialog HANDLE.
;             Arg2: Message ID.
;             Arg3: wParam.
;             Arg4: lParam.
; Return:     eax = Depends on the message ID.
; Note:       This is a window procedure, not a dialog procedure: results are returned directly,
;             DWLP_MSGRESULT is not involved. The dialog procedure of the MessageBox keeps
;             running behind the original window procedure.
;             The TextView part (MBXF_TEXTVIEW) and the custom frame part (pNCWnd != NULL) are
;             independent, each one can be active without the other.

align ALIGN_CODE
MBX_WndProc proc private uses xbx xdi xsi hDlg:HWND, uMsg:DWORD, wParam:WPARAM, lParam:LPARAM
  local TVDef:DEF_TEXTVIEW, CRect:RECT, WRect:RECT, WndSize:POINT, CtlOfs:POINT
  local dHandled:DWORD, xResult:XWORD, OldRect:RECT, NewRect:RECT
  local dIndex:DWORD, dCtlWidth:DWORD, dCtlHeight:DWORD

;  DbgMessage uMsg, "MsgBoxBlgProc.WndProc"

  %mov xdx, offset MBX_DlgInfo_&TARGET_SUFFIX
  mov xdi, $invoke(GetProp, hDlg, xdx)
  .if xdi == NULL                                       ;Never expected, the property is set
    invoke DefDlgProc, hDlg, uMsg, wParam, lParam       ;   before the dialog is subclassed
    ret
  .endif

  ;--- Custom non client area -------------------------------------------------------------------
  ;Only once the theme is installed (WM_INITDIALOG). Before that the frame belongs to the OS.
  .ifBitSet [xdi].MBX_DlgInfo.dFlags, MBXF_THEMED
    .if uMsg != WM_NCDESTROY                            ;The object is released down below
      invoke MBX_NCProc, [xdi].MBX_DlgInfo.pNCWnd, uMsg, wParam, lParam, addr dHandled
      .if dHandled != FALSE
        ret                                             ;eax holds the result of the event
      .endif
    .endif
  .endif

  .if uMsg == WM_INITDIALOG
    ;The MessageBox initializes its controls first.
    invoke CallWindowProc, [xdi].MBX_DlgInfo.pPrevWndProc, hDlg, uMsg, wParam, lParam
    mov xResult, xax

    ;dFlags is not reset here, MBXF_TEXTVIEW was set by MsgBox before the call.
    m2m [xdi].MBX_DlgInfo.hDlg, hDlg, xax

    ;--- Install the non client theme -----------------------------------------------------------
    ; The theme of the application is not used directly, a copy is taken and adapted to what a
    ; message box window can do. It is neither sizable nor minimizable and it has no menu bar.
    ; NCF_KEEP_SIZE is dropped: the invisible frame margins it compensates for don't exist here,
    ; a dialog without WS_THICKFRAME has no resizing border.
    ; NCF_SQUARE_CORNERS is always set, whatever the application theme says. Once the custom
    ; frame is installed, the theme engine applies a window region with rounded TOP corners after
    ; every frame change. Only the rectangular region of NCF_SQUARE_CORNERS (see
    ; Window.OnWindowPosChanged) suppresses it. Without it the upper corners are rounded while
    ; the lower ones stay square. Price: no DWM drop shadow, as for any other themed window.
    mov xbx, [xdi].MBX_DlgInfo.pNCWnd
    .if xbx != NULL
      invoke MemClone, addr [xdi].MBX_DlgInfo.NCTheme, [xdi].MBX_DlgInfo.pNCTheme, sizeof(NC_THEME)
      BitClr [xdi].MBX_DlgInfo.NCTheme.dFlags, (NCF_BTN_MINIMIZE or NCF_BTN_MAXIMIZE or \
                                                NCF_BTN_HELP or NCF_SIZEABLE or NCF_KEEP_MENU or \
                                                NCF_KEEP_SIZE)
      BitSet [xdi].MBX_DlgInfo.NCTheme.dFlags, NCF_SQUARE_CORNERS

      ;The close button exists where the MessageBox enables SC_CLOSE: with a Cancel button or
      ;with OK alone. Only the button type bits count, MB_DEFBUTTONx, MB_TOPMOST etc. are masked.
      mov eax, [xdi].MBX_DlgInfo.dOptions
      and eax, MB_TYPEMASK
      .if eax == MB_OK || eax == MB_OKCANCEL || eax == MB_YESNOCANCEL || \
          eax == MB_RETRYCANCEL || eax == MB_CANCELTRYCONTINUE
        BitSet [xdi].MBX_DlgInfo.NCTheme.dFlags, NCF_BTN_CLOSE
      .else
        BitClr [xdi].MBX_DlgInfo.NCTheme.dFlags, NCF_BTN_CLOSE
      .endif

      ;A message box has no window icon. Leaving NCF_SHOW_ICON set would reserve the icon space
      ;and start the caption text behind an empty gap. The flag survives if the application gave
      ;the dialog an icon, which can be done from the parent with WM_SETICON.
      invoke SendMessage, hDlg, WM_GETICON, ICON_SMALL, 0
      .if xax == NULL
        invoke SendMessage, hDlg, WM_GETICON, ICON_BIG, 0
        .if xax == NULL
          BitClr [xdi].MBX_DlgInfo.NCTheme.dFlags, NCF_SHOW_ICON
        .endif
      .endif

      ;--- Record the layout of the MessageBox --------------------------------------------------
      ;Compared with the standard box, the window, the client area and the grey band came out
      ;identical, but the button sat 4 pixels higher: the frame change below makes the
      ;MessageBox move its controls, and the final size does not move them back. The positions
      ;are recorded here and restored once the frame is installed, so that the TextView layout
      ;further down starts from the layout of the MessageBox.
      m2z [xdi].MBX_DlgInfo.dCtrlCount
      invoke EnumChildWindows, hDlg, offset MBX_EnumSaveCtrl, xdi

      ;The flag goes first: SetNCTheme recalculates the frame, and that WM_NCCALCSIZE must
      ;already reach the object.
      invoke GetClientRect, hDlg, addr OldRect
      BitSet [xdi].MBX_DlgInfo.dFlags, MBXF_THEMED
      OCall xbx::Window.SetNCTheme, addr [xdi].MBX_DlgInfo.NCTheme

      ;--- Keep the client size -----------------------------------------------------------------
      ;The MessageBox has laid out text, icon and buttons for its own frame. The custom frame
      ;has other border and caption sizes, so the window size is recalculated: the client size
      ;the MessageBox laid out plus the non client size of the custom frame. The size is then
      ;locked (WM_WINDOWPOSCHANGING below): if anything sizes the window again after this
      ;message, for instance the MessageBox from its own frame metrics, the client area would
      ;no longer match the layout. Only the TextView layout further down changes it again.
      invoke GetClientRect, hDlg, addr NewRect
      invoke GetWindowRect, hDlg, addr WRect
      mov eax, WRect.right
      sub eax, WRect.left
      mov ecx, eax                                      ;Current width
      sub eax, NewRect.right                            ;Non client width of the custom frame
      add eax, OldRect.right
      mov [xdi].MBX_DlgInfo.dWndWidth, eax
      sub eax, ecx
      sar eax, 1
      sub WRect.left, eax                               ;Keep the center
      mov eax, WRect.bottom
      sub eax, WRect.top
      mov ecx, eax                                      ;Current height
      sub eax, NewRect.bottom                           ;Non client height of the custom frame
      add eax, OldRect.bottom
      mov [xdi].MBX_DlgInfo.dWndHeight, eax
      sub eax, ecx
      sar eax, 1
      sub WRect.top, eax
      BitSet [xdi].MBX_DlgInfo.dFlags, MBXF_SIZE_LOCKED
      invoke SetWindowPos, hDlg, NULL, WRect.left, WRect.top, \
                           [xdi].MBX_DlgInfo.dWndWidth, [xdi].MBX_DlgInfo.dWndHeight, \
                           SWP_NOZORDER or SWP_NOACTIVATE

      ;--- Restore the layout -------------------------------------------------------------------
      ;The client area has its original size again, so the recorded client coordinates apply.
      m2z dIndex
      .while TRUE
        mov eax, dIndex
        .break .if eax >= [xdi].MBX_DlgInfo.dCtrlCount
        imul eax, eax, sizeof(MBX_CtrlPos)
        lea xsi, [xdi].MBX_DlgInfo.Ctrls
        add xsi, xax
        mov eax, [xsi].MBX_CtrlPos.Rect.right
        sub eax, [xsi].MBX_CtrlPos.Rect.left
        mov dCtlWidth, eax
        mov eax, [xsi].MBX_CtrlPos.Rect.bottom
        sub eax, [xsi].MBX_CtrlPos.Rect.top
        mov dCtlHeight, eax
        invoke SetWindowPos, [xsi].MBX_CtrlPos.hCtrl, NULL, \
                             [xsi].MBX_CtrlPos.Rect.left, [xsi].MBX_CtrlPos.Rect.top, \
                             dCtlWidth, dCtlHeight, SWP_NOZORDER or SWP_NOACTIVATE
        inc dIndex
      .endw

      ;With the custom frame, icon and text of the MessageBox are not placed symmetrically in
      ;the client area. Both are moved to the right. The TextView layout further down positions
      ;icon and text on its own, so this correction only applies without it. Without an
      ;MB_ICONxxx flag there is no icon control, MBX_ShiftCtrl then does nothing.
      .ifBitClr [xdi].MBX_DlgInfo.dFlags, MBXF_TEXTVIEW
        invoke MBX_ShiftCtrl, hDlg, MBX_ICON_CTLID, MBX_ICON_SHIFT
        invoke MBX_ShiftCtrl, hDlg, MBX_TEXTVIEW_CTLID, MBX_TEXT_SHIFT
      .endif

      ;Frame flashing, if this style asked for one. The timer belongs to the Window object and
      ;runs on the dialog; the modal loop of the MessageBox dispatches its WM_TIMER like any
      ;other message, and Window.Done stops it when the dialog is destroyed.
      .if [xdi].MBX_DlgInfo.dNCPeriod != 0
        OCall xbx::Window.SetNCFlash, [xdi].MBX_DlgInfo.dNCPeriod, \
                                      [xdi].MBX_DlgInfo.dNCPattern, [xdi].MBX_DlgInfo.dNCBits
      .endif
    .endif

    ;--- TextView layout --------------------------------------------------------------------------
    .ifBitSet [xdi].MBX_DlgInfo.dFlags, MBXF_TEXTVIEW
      ;Destroy the original static control were the messagebox text is usually displayed,
      ;we don't need it anymore
      invoke GetDlgItem, hDlg, 0FFFFh                   ;0FFFFh = static control ID
      invoke DestroyWindow, xax

      ;Get button information
      mov [xdi].MBX_DlgInfo.dBtnCount, 0                ;Start with the first button
      invoke EnumChildWindows, hDlg, offset MBX_EnumDlgItems, xdi

      ;Calculate the height of the grey band at the bottom
      invoke GetClientRect, hDlg, addr CRect            ;Get the original client rect
      mov ecx, CRect.bottom
      sub ecx, [xdi].MBX_DlgInfo.Buttons.Rect.top
      shl ecx, 1
      sub ecx, [xdi].MBX_DlgInfo.Buttons.Rect.bottom
      mov [xdi].MBX_DlgInfo.dBandHeight, ecx

      ;Setup TextView
      mov TVDef.xCtlID, MBX_TEXTVIEW_CTLID
      mov TVDef.dStyle, 0
      mov TVDef.dExStyle, 0
      mov TVDef.sdPosX, 0
      mov TVDef.sdPosY, 0
      mov TVDef.dWidth, 200                             ;Min TextView width
      mov TVDef.dHeight, 100                            ;Min TextView height
      m2m TVDef.pText, [xdi].MBX_DlgInfo.pText, xax

      ;Adjust dialog size according to the TextView size
      mov TVDef.dWidth, $uMax(TVDef.dWidth, CRect.right)
      mov eax, CRect.bottom
      sub eax, [xdi].MBX_DlgInfo.dBandHeight
      mov TVDef.dHeight, $uMax(eax, TVDef.dHeight)

      ;The instance lives in the stack frame of MsgBox, which outlasts the dialog. It was set
      ;up there with New, here the control is created.
      mov xbx, [xdi].MBX_DlgInfo.pTextView
      OCall xbx::TextView.Init, NULL, hDlg, addr TVDef
      BitSet [xdi].MBX_DlgInfo.dFlags, MBXF_TV_ALIVE

      ;Set TextView as parent of the static control that holds the icon.
      ;This way it is placed on top of TextView control.
      invoke GetDlgItem, hDlg, MBX_ICON_CTLID
      .if xax != 0
        invoke SetParent, xax, [xbx].$Obj(TextView).hWnd
      .endif

      ;Update the dialog size and position
      invoke GetWindowRect, hDlg, addr WRect
      mov ecx, WRect.right
      sub ecx, WRect.left
      mov eax, [xbx].$Obj(TextView).Extent.x
      mov edx, CRect.right
      sub eax, edx
      add ecx, eax
      mov WndSize.x, ecx
      mov CtlOfs.x, eax
      sar eax, 1
      sub WRect.left, eax

      mov ecx, WRect.bottom
      sub ecx, WRect.top
      mov eax, [xbx].$Obj(TextView).Extent.y
      sub eax, CRect.bottom
      add eax, [xdi].MBX_DlgInfo.dBandHeight
      add ecx, eax
      mov WndSize.y, ecx
      mov CtlOfs.y, eax
      sar eax, 1
      sub WRect.top, eax

      ;With a custom frame the size is locked, the lock takes the new size over first.
      m2m [xdi].MBX_DlgInfo.dWndWidth, WndSize.x, eax
      m2m [xdi].MBX_DlgInfo.dWndHeight, WndSize.y, eax
      invoke MoveWindow, hDlg, WRect.left, WRect.top, WndSize.x, WndSize.y, FALSE

      ;Update TextView size
      invoke GetClientRect, hDlg, addr CRect            ;Get the updated client rect
      mov ecx, [xdi].MBX_DlgInfo.dBandHeight
      sub CRect.bottom, ecx
      invoke MoveWindow, [xbx].$Obj(TextView).hWnd, 0, 0, CRect.right, CRect.bottom, FALSE

      ;Modify button positions
      xor ebx, ebx
      .while ebx < [xdi].MBX_DlgInfo.dBtnCount
        imul eax, ebx, sizeof(MBX_ButtonInfo)
        lea xsi, [[xdi].MBX_DlgInfo.Buttons + xax]
        mov eax, CtlOfs.x
        mov ecx, CtlOfs.y
        add [xsi].MBX_ButtonInfo.Rect.left, eax
        add [xsi].MBX_ButtonInfo.Rect.top,  ecx
        invoke MoveWindow, [xsi].MBX_ButtonInfo.hWnd, \
                           [xsi].MBX_ButtonInfo.Rect.left, [xsi].MBX_ButtonInfo.Rect.top, \
                           [xsi].MBX_ButtonInfo.Rect.right, [xsi].MBX_ButtonInfo.Rect.bottom, \
                           FALSE
        add ebx, 1
      .endw
    .endif

    mov xax, xResult
    ret

  .elseif uMsg == WM_WINDOWPOSCHANGING
    ;Whoever sizes the window, the MessageBox included, gets the size of the custom frame.
    .ifBitSet [xdi].MBX_DlgInfo.dFlags, MBXF_SIZE_LOCKED
      mov xcx, lParam
      .ifBitClr [xcx].WINDOWPOS.flags, SWP_NOSIZE
        m2m [xcx].WINDOWPOS.cx_, [xdi].MBX_DlgInfo.dWndWidth, eax
        m2m [xcx].WINDOWPOS.cy, [xdi].MBX_DlgInfo.dWndHeight, eax
      .endif
    .endif

  .elseif uMsg == WM_NOTIFY                             ;Forward the message to the parent window
    .ifBitSet [xdi].MBX_DlgInfo.dFlags, MBXF_TEXTVIEW
      .if wParam == MBX_TEXTVIEW_CTLID
        invoke GetParent, hDlg
        invoke SendMessage, xax, WM_NOTIFY, wParam, lParam
      .endif
    .endif

  .elseif uMsg == WM_HELP                               ;Forward the message to the parent window
    .ifBitSet [xdi].MBX_DlgInfo.dFlags, MBXF_TEXTVIEW
      invoke GetParent, hDlg
      invoke SendMessage, xax, WM_HELP, wParam, lParam
    .endif

  .elseif uMsg == WM_PAINT
    ;Draw a grey band at the bottom like is is done in the latest OS versions.
    ;WM_ERASEBKGND is suppressed, so nothing else repaints the band area: it is drawn on every
    ;WM_PAINT. The MessageBox paints first, the band is drawn on top of it, with the buttons
    ;clipped out.
    .ifBitSet [xdi].MBX_DlgInfo.dFlags, MBXF_TEXTVIEW
      invoke CallWindowProc, [xdi].MBX_DlgInfo.pPrevWndProc, hDlg, uMsg, wParam, lParam
      mov xResult, xax
      invoke GetClientRect, hDlg, addr CRect
      mov ecx, CRect.bottom
      sub ecx, [xdi].MBX_DlgInfo.dBandHeight
      mov CRect.top, ecx
      invoke GetSysColor, COLOR_BTNFACE
      mov xsi, $invoke(CreateSolidBrush, eax)
      mov xbx, $invoke(GetDCEx, hDlg, NULL, DCX_CACHE or DCX_CLIPCHILDREN)
      invoke FillRect, xbx, addr CRect, xsi
      invoke DeleteObject, xsi
      invoke ReleaseDC, hDlg, xbx
      mov xax, xResult
      ret
    .endif

  .elseif uMsg == WM_ERASEBKGND
    .ifBitSet [xdi].MBX_DlgInfo.dFlags, MBXF_TEXTVIEW
      mov eax, TRUE                                     ;The TextView covers the background
      ret
    .endif

  .elseif uMsg == WM_DESTROY
    .ifBitSet [xdi].MBX_DlgInfo.dFlags, MBXF_TV_ALIVE
      BitClr [xdi].MBX_DlgInfo.dFlags, MBXF_TV_ALIVE
      mov xbx, [xdi].MBX_DlgInfo.pTextView

      ;Set the parent of the icon control to the original hDlg
      invoke GetDlgItem, [xbx].$Obj(TextView).hWnd, MBX_ICON_CTLID
      .if xax != 0
        invoke SetParent, xax, hDlg                     ;Restore original parent
      .endif

      ;Destroy the TextView control. The instance itself is not freed, it belongs to the stack
      ;frame of MsgBox.
      OCall xbx::TextView.Done
    .endif

  .elseif uMsg == WM_NCDESTROY                          ;Last message received
    ;Release the object that rendered the non client area. Its Done method stops a running
    ;frame flashing and deletes the caption fonts. The window still exists at this point, so
    ;the theme is not removed, it dies with the dialog.
    BitClr [xdi].MBX_DlgInfo.dFlags, MBXF_THEMED or MBXF_SIZE_LOCKED
    mov xbx, [xdi].MBX_DlgInfo.pNCWnd
    .if xbx != NULL
      m2z [xdi].MBX_DlgInfo.pNCWnd
      Destroy xbx
    .endif
%   invoke RemoveProp, hDlg, offset MBX_DlgInfo_&TARGET_SUFFIX

  .endif

  invoke CallWindowProc, [xdi].MBX_DlgInfo.pPrevWndProc, hDlg, uMsg, wParam, lParam
  ret
MBX_WndProc endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MBX_HookProc
; Purpose:    WH_CBT hook procedure set by MsgBox. It catches the creation of the dialog.
; Arguments:  Arg1: Hook code.
;             Arg2: Depends on the hook code, HCBT_CREATEWND: window HANDLE.
;             Arg3: Depends on the hook code, HCBT_CREATEWND: -> CBT_CREATEWND.
; Return:     eax = Result of CallNextHookEx. Zero lets the window be created.
; Note:       HCBT_CREATEWND arrives before WM_NCCREATE and before the first WM_NCCALCSIZE, so
;             the dialog is subclassed before it receives any message. Only a window of the
;             dialog class "#32770" is taken; the first one the thread creates during the call is
;             the MessageBox. The hook is released right there.

align ALIGN_CODE
MBX_HookProc proc private uses xbx xdi xsi dCode:DWORD, wParam:WPARAM, lParam:LPARAM
  local cClass[16]:CHR

  .if dCode == HCBT_CREATEWND
    invoke MBX_GetTlsIndex
    invoke TlsGetValue, eax
    mov xdi, xax                                        ;xdi -> MBX_DlgInfo of this call
    .if xdi != NULL && [xdi].MBX_DlgInfo.hHook != NULL
      mov xbx, wParam                                   ;xbx = HANDLE of the new window
      invoke GetClassName, xbx, addr cClass, lengthof(cClass)
      invoke lstrcmp, addr cClass, $OfsCStr("#32770")
      .if eax == 0
        ;Save a pointer to MBX_DlgInfo as a window property
%       invoke SetProp, xbx, offset MBX_DlgInfo_&TARGET_SUFFIX, xdi
        ;Attach a Window object to the dialog if this call asked for a custom frame. The object
        ;does not create or own the window, WinPrimer.Init only stores the HANDLE.
        .if [xdi].MBX_DlgInfo.pNCTheme != NULL
          mov xsi, $New(Window)
          mov [xdi].MBX_DlgInfo.pNCWnd, xsi
          .if xsi != NULL
            OCall xsi::Window.Init, NULL, xbx
          .endif
        .endif
        ;Subclass the dialog
        invoke SetWindowLongPtr, xbx, GWLP_WNDPROC, offset MBX_WndProc
        mov [xdi].MBX_DlgInfo.pPrevWndProc, xax
        ;Release the hook, its job is done
        invoke UnhookWindowsHookEx, [xdi].MBX_DlgInfo.hHook
        m2z [xdi].MBX_DlgInfo.hHook
      .endif
    .endif
  .endif
  invoke CallNextHookEx, NULL, dCode, wParam, lParam
  ret
MBX_HookProc endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MsgBoxA / MsgBoxW
; Purpose:    Show a customized MessageBox.
; Arguments:  Arg1: Parent HANDLE.
;             Arg2: -> Text. Markup text if MB_TEXTVIEW is set, otherwise plain text.
;             Arg3: -> Caption text.
;             Arg4: Options [MB_xxx]. MB_TEXTVIEW renders the text with a TextView control.
; Return:     eax = Zero if failed, otherwise pressed button ID.
; Note:       Without MB_TEXTVIEW and without a theme for the selected style (SetMsgBoxThemes)
;             this is a plain MessageBox call, no hook is set.
;             With MB_TEXTVIEW the MessageBox is called without text, the markup is shown by a
;             TextView. The TextView instance lives in this stack frame, which outlasts the
;             dialog: New prepares it here, the dialog creates and destroys the control.
;             MB_TEXTVIEW is not an API flag and is removed before MessageBox is called.
;             If no thread local slot can be allocated, the call falls back to a plain MessageBox
;             (with MB_TEXTVIEW, showing the markup as it is).
;             A previous value of the thread local slot is restored at the end, so a message box
;             shown while another one is open in the same thread works as well.

align ALIGN_CODE
ProcName proc hParent:HANDLE, pText:POINTER, pCaption:POINTER, dOptions:DWORD
  local Info:MBX_DlgInfo, TV:$Obj(TextView)
  local dTlsIndex:DWORD, pPrevInfo:POINTER, dResult:DWORD
  local dApiOptions:DWORD, pApiText:POINTER

  ;MB_TEXTVIEW is ours, the API never sees it.
  mov eax, dOptions
  and eax, not MB_TEXTVIEW
  mov dApiOptions, eax
  m2m pApiText, pText, xax

  ; Prepare information to pass to the MessageBox dialog.
  m2m Info.pText, pText, xax
  m2m Info.dOptions, dApiOptions, eax
  m2z Info.dFlags
  m2z Info.pTextView
  m2z Info.pNCWnd
  m2z Info.pPrevWndProc
  m2z Info.hHook
  m2z Info.hDlg
  m2z Info.dCtrlCount
  invoke MBX_SelectNCStyle, dOptions                    ;pTheme NULL = standard OS frame
  mov xcx, xax
  m2m Info.pNCTheme, [xcx].MBX_NCSTYLE.pTheme, xax
  m2m Info.dNCPeriod, [xcx].MBX_NCSTYLE.dPeriod, eax
  m2m Info.dNCPattern, [xcx].MBX_NCSTYLE.dPattern, eax
  m2m Info.dNCBits, [xcx].MBX_NCSTYLE.dBits, eax

  .ifBitSet dOptions, MB_TEXTVIEW
    BitSet Info.dFlags, MBXF_TEXTVIEW
  .elseif Info.pNCTheme == NULL
    invoke MessageBox, hParent, pText, pCaption, dApiOptions    ;Nothing to customize
    ret
  .endif

  invoke MBX_GetTlsIndex
  .if eax == TLS_OUT_OF_INDEXES
    invoke MessageBox, hParent, pText, pCaption, dApiOptions    ;No slot, plain MessageBox
    ret
  .endif
  mov dTlsIndex, eax

  .ifBitSet Info.dFlags, MBXF_TEXTVIEW
    New TV::TextView                                    ;Control created in WM_INITDIALOG
    lea xax, TV
    mov Info.pTextView, xax
    m2z pApiText                                        ;The TextView shows the text
  .endif

  invoke TlsGetValue, dTlsIndex
  mov pPrevInfo, xax
  invoke TlsSetValue, dTlsIndex, addr Info

  invoke SetWindowsHookEx, WH_CBT, offset MBX_HookProc, 0, $32($invoke(GetCurrentThreadId))
  mov Info.hHook, xax

  invoke MessageBox, hParent, pApiText, pCaption, dApiOptions
  mov dResult, eax

  .if Info.hHook != NULL                                ;The dialog was never created
    invoke UnhookWindowsHookEx, Info.hHook
  .endif
  invoke TlsSetValue, dTlsIndex, pPrevInfo
  mov eax, dResult
  ret
ProcName endp
