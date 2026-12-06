; ==================================================================================================
; Title:      Test_GUI.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - GUI, window and graphics.
; Version:    See ObjMemTest.asm
; Notes:      All windows used here are created hidden (never shown) and destroyed afterwards.
;             All graphic tests use memory DCs and DIB sections only.
; ==================================================================================================


% include &IncPath&Windows\Uxtheme.inc
% include &IncPath&Windows\winreg.inc
% includelib &LibPath&Windows\Uxtheme.lib
% includelib &LibPath&Windows\MSImg32.lib
% includelib &LibPath&Windows\COMCTL32.LIB


;SendChildMessage is public in SendChildrenMessage.asm, but has no prototype in ObjMem.inc
SendChildMessage proto :HWND, :POINTER

;Same layout as CHILD_MSG in Common\SendChildrenMessage_X.inc
GUI_CHILD_MSG struc
  dMsgID  DWORD   ?
  wParam  WPARAM  ?
  lParam  LPARAM  ?
GUI_CHILD_MSG ends

GUI_WM_TEST         equ   WM_APP + 123h                 ;Message counted by GUI_TestWndProc
GUI_TBM_FIRSTPIXEL  equ   80000000h                     ;See DrawTransparentBitmap.asm
GUI_ICC_LISTVIEW    equ   00000001h                     ;ICC_LISTVIEW_CLASSES
GUI_LWA_ALPHA       equ   00000002h
GUI_RRF_RT_DWORD    equ   00000018h                     ;RRF_RT_REG_DWORD or RRF_RT_REG_BINARY
GUI_WS_EX_LAYERED   equ   00080000h

GUI_LO equ 64                                           ;"Lo" channel value (BIT07 clear)
GUI_HI equ 192                                          ;"Hi" channel value (BIT07 set)

.const
;RGB24To16ColorIndex: one entry per documented rule (color, expected palette index)
GUI_RgbTab  DWORD $RGB(0,      0,      0     ), 00h
            DWORD $RGB(0,      0,      GUI_HI), 09h
            DWORD $RGB(0,      0,      GUI_LO), 01h
            DWORD $RGB(0,      GUI_HI, 0     ), 0Ah
            DWORD $RGB(0,      GUI_HI, GUI_HI), 0Bh
            DWORD $RGB(0,      GUI_HI, GUI_LO), 0Ah
            DWORD $RGB(0,      GUI_LO, 0     ), 02h
            DWORD $RGB(0,      GUI_LO, GUI_HI), 09h
            DWORD $RGB(0,      GUI_LO, GUI_LO), 03h
            DWORD $RGB(GUI_LO, 0,      0     ), 04h
            DWORD $RGB(GUI_LO, 0,      GUI_HI), 09h
            DWORD $RGB(GUI_LO, 0,      GUI_LO), 05h
            DWORD $RGB(GUI_LO, GUI_HI, 0     ), 0Ah
            DWORD $RGB(GUI_LO, GUI_HI, GUI_HI), 07h
            DWORD $RGB(GUI_LO, GUI_HI, GUI_LO), 08h
            DWORD $RGB(GUI_LO, GUI_LO, 0     ), 06h
            DWORD $RGB(GUI_LO, GUI_LO, GUI_HI), 08h
            DWORD $RGB(GUI_LO, GUI_LO, GUI_LO), 08h
            DWORD $RGB(GUI_HI, 0,      0     ), 0Ch
            DWORD $RGB(GUI_HI, 0,      GUI_HI), 0Dh
            DWORD $RGB(GUI_HI, 0,      GUI_LO), 0Dh
            DWORD $RGB(GUI_HI, GUI_HI, 0     ), 0Eh
            DWORD $RGB(GUI_HI, GUI_HI, GUI_HI), 0Fh
            DWORD $RGB(GUI_HI, GUI_HI, GUI_LO), 07h
            DWORD $RGB(GUI_HI, GUI_LO, 0     ), 06h
            DWORD $RGB(GUI_HI, GUI_LO, GUI_HI), 07h
            DWORD $RGB(GUI_HI, GUI_LO, GUI_LO), 08h
            ;Pure 0/255 colors
            DWORD $RGB(255,    255,    255   ), 0Fh
            DWORD $RGB(255,    0,      0     ), 0Ch
            DWORD $RGB(0,      255,    0     ), 0Ah
            DWORD $RGB(0,      0,      255   ), 09h
            DWORD $RGB(255,    255,    0     ), 0Eh
            DWORD $RGB(255,    0,      255   ), 0Dh
            DWORD $RGB(0,      255,    255   ), 0Bh
GUI_RGB_COUNT equ ($ - GUI_RgbTab)/(2*sizeof(DWORD))

;Minimal .bmp file image: 2x2 pixels, 24 bpp, bottom-up
;  top row:    red,  white
;  bottom row: blue, green
GUI_BmpFile label BYTE
            BYTE  "BM"                                  ;bfType
            DWORD 70                                    ;bfSize
            WORD  0, 0                                  ;bfReserved1/2
            DWORD 54                                    ;bfOffBits
            DWORD 40                                    ;biSize
            DWORD 2, 2                                  ;biWidth, biHeight
            WORD  1, 24                                 ;biPlanes, biBitCount
            DWORD 0, 16, 0, 0, 0, 0                     ;biCompression ... biClrImportant
            BYTE  0FFh, 000h, 000h,  000h, 0FFh, 000h,  0, 0   ;bottom row (BGR)
            BYTE  000h, 000h, 0FFh,  0FFh, 0FFh, 0FFh,  0, 0   ;top row (BGR)

.data?
GUI_dMsgCount   DWORD   ?                               ;GUI_WM_TEST messages received
GUI_xMsgSum     XWORD   ?                               ;Sum of wParam + lParam received

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  GUI_TestWndProc
; Purpose:    Window procedure of the hidden test windows. Counts GUI_WM_TEST messages.

GUI_TestWndProc proc hWnd:HWND, uMsg:DWORD, wParam:WPARAM, lParam:LPARAM
  .if uMsg == GUI_WM_TEST
    inc GUI_dMsgCount
    mov xax, wParam
    add xax, lParam
    add GUI_xMsgSum, xax
    mov eax, 1234
    ret
  .endif
  invoke DefWindowProc, hWnd, uMsg, wParam, lParam
  ret
GUI_TestWndProc endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GUI_CreateDib
; Purpose:    Create a top-down 32 bpp DIB section.
; Return:     xax = HBITMAP, xcx -> Pixels.

GUI_CreateDib proc dWidth:DWORD, dHeight:DWORD
  local bmi:BITMAPINFO, pBits:POINTER

  invoke MemZero, addr bmi, sizeof(bmi)
  mov bmi.bmiHeader.biSize, sizeof(BITMAPINFOHEADER)
  mov eax, dWidth
  mov bmi.bmiHeader.biWidth, eax
  mov eax, dHeight
  neg eax
  mov bmi.bmiHeader.biHeight, eax                       ;Top-down
  mov bmi.bmiHeader.biPlanes, 1
  mov bmi.bmiHeader.biBitCount, 32
  mov bmi.bmiHeader.biCompression, BI_RGB
  mov pBits, NULL
  invoke CreateDIBSection, NULL, addr bmi, DIB_RGB_COLORS, addr pBits, NULL, 0
  mov xcx, pBits
  ret
GUI_CreateDib endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GUI_FillRect
; Purpose:    Fill a rectangle of a DC with a solid color.

GUI_FillRect proc hDC:HDC, sdLeft:SDWORD, sdTop:SDWORD, sdRight:SDWORD, sdBottom:SDWORD, dColor:DWORD
  local Rct:RECT, hBrush:HBRUSH

  m2m Rct.left, sdLeft, eax
  m2m Rct.top, sdTop, eax
  m2m Rct.right, sdRight, eax
  m2m Rct.bottom, sdBottom, eax
  mov hBrush, $invoke(CreateSolidBrush, dColor)
  invoke FillRect, hDC, addr Rct, hBrush
  invoke DeleteObject, hBrush
  ret
GUI_FillRect endp


TestGUIFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local hWndP:HWND, hWnd2:HWND, hWndL:HWND, hWndLV:HWND
  local hChild1:HWND, hChild2:HWND, hChild3:HWND, hMenu:HMENU
  local hDC:HDC, hBmp:HBITMAP, hPrvBmp:HBITMAP, hBmp2:HBITMAP, hRgn:HRGN
  local Rct:RECT, Rct2:RECT, Pnt:POINT, MI:MONITORINFO, WC:WNDCLASSEX
  local TM:TEXTMETRIC, Sz:SIZE_, BmpInfo:BITMAP, ChildMsg:GUI_CHILD_MSG
  local dVal:DWORD, dVal2:DWORD, dIdx:DWORD, dMismatch:DWORD, dSize:DWORD
  local dColor:DWORD, dLwaFlags:DWORD, crKey:DWORD, bAlpha:BYTE
  local dWidth:DWORD, dHeight:DWORD, xVal:XWORD

  DbgText "Test group: GUI, window and graphics"
  DbgLine

; ==================================================================================================
; CenterForm  (start coordinate to center a window on the screen)
; ==================================================================================================
  CheckProc <invoke CenterForm, 100, 500>, <CenterForm>
  TestAssert <eax == 200>, <CenterForm test 1>
  CheckProc <invoke CenterForm, 101, 500>, <CenterForm>
  TestAssert <eax == 199>, <CenterForm test 2>
  CheckProc <invoke CenterForm, 500, 500>, <CenterForm>
  TestAssert <eax == 0>, <CenterForm test 3>
  ;Window larger than the screen => 0 (documented)
  CheckProc <invoke CenterForm, 600, 500>, <CenterForm>
  TestAssert <eax == 0>, <CenterForm test 4>
  CheckProc <invoke CenterForm, 0, 1920>, <CenterForm>
  TestAssert <eax == 960>, <CenterForm test 5>

  DbgLine

; ==================================================================================================
; IsPntInRect  (point in RECT: left/top inclusive, right/bottom exclusive like PtInRect)
; ==================================================================================================
  mov Rct.left, 10
  mov Rct.top, 20
  mov Rct.right, 30
  mov Rct.bottom, 40
  mov Pnt.x, 15
  mov Pnt.y, 25
  CheckProc <invoke IsPntInRect, addr Pnt, addr Rct>, <IsPntInRect>
  TestAssert <xax == TRUE>, <IsPntInRect test 1>
  ;Left/top edge => inside
  mov Pnt.x, 10
  mov Pnt.y, 20
  CheckProc <invoke IsPntInRect, addr Pnt, addr Rct>, <IsPntInRect>
  TestAssert <xax == TRUE>, <IsPntInRect test 2>
  ;Last pixel => inside
  mov Pnt.x, 29
  mov Pnt.y, 39
  CheckProc <invoke IsPntInRect, addr Pnt, addr Rct>, <IsPntInRect>
  TestAssert <xax == TRUE>, <IsPntInRect test 3>
  ;Right edge => outside
  mov Pnt.x, 30
  mov Pnt.y, 25
  CheckProc <invoke IsPntInRect, addr Pnt, addr Rct>, <IsPntInRect>
  TestAssert <xax == FALSE>, <IsPntInRect test 4>
  ;Bottom edge => outside
  mov Pnt.x, 15
  mov Pnt.y, 40
  CheckProc <invoke IsPntInRect, addr Pnt, addr Rct>, <IsPntInRect>
  TestAssert <xax == FALSE>, <IsPntInRect test 5>
  ;Left of the rect
  mov Pnt.x, 9
  mov Pnt.y, 25
  CheckProc <invoke IsPntInRect, addr Pnt, addr Rct>, <IsPntInRect>
  TestAssert <xax == FALSE>, <IsPntInRect test 6>
  ;Above the rect
  mov Pnt.x, 15
  mov Pnt.y, 19
  CheckProc <invoke IsPntInRect, addr Pnt, addr Rct>, <IsPntInRect>
  TestAssert <xax == FALSE>, <IsPntInRect test 7>
  ;Negative coordinates
  mov Pnt.x, -5
  mov Pnt.y, -5
  CheckProc <invoke IsPntInRect, addr Pnt, addr Rct>, <IsPntInRect>
  TestAssert <xax == FALSE>, <IsPntInRect test 8>
  mov Rct.left, -10
  mov Rct.top, -10
  mov Rct.right, 10
  mov Rct.bottom, 10
  CheckProc <invoke IsPntInRect, addr Pnt, addr Rct>, <IsPntInRect>
  TestAssert <xax == TRUE>, <IsPntInRect test 9>
  mov Pnt.x, 10
  mov Pnt.y, 0
  CheckProc <invoke IsPntInRect, addr Pnt, addr Rct>, <IsPntInRect>
  TestAssert <xax == FALSE>, <IsPntInRect test 10>
  ;Empty RECT (left = right, top = bottom), point far away
  ; Was LIBRARY BUG (fixed): with right - left = 0 the unsigned range check never produces a carry, so every
  ;   point is reported inside an empty rect (PtInRect returns FALSE).
  mov Rct.left, 10
  mov Rct.top, 10
  mov Rct.right, 10
  mov Rct.bottom, 10
  mov Pnt.x, 1000
  mov Pnt.y, 1000
  CheckProc <invoke IsPntInRect, addr Pnt, addr Rct>, <IsPntInRect>
  TestAssert <xax == FALSE>, <IsPntInRect test 11>

  DbgLine

; ==================================================================================================
; RGB24To16ColorIndex  (24 bit color to 16 color palette index, rule table of the source)
; Note: "Hi" means BIT07 set, so the classic VGA dark colors (80h) map to the light indices.
; Was LIBRARY BUG (fixed): RdLo + GrLo + BlHi (e.g. 00C04040h) returns COLOR_LIGHTGRAY (7), but the documented
;   rule table says COLOR_DARKGRAY (8). The "RdLo + GrLo" branch is an exact copy of the
;   "RdHi + GrLo" branch (copy/paste?). Either the code or the rule table is wrong.
; ==================================================================================================
  mov dMismatch, 0
  mov dIdx, 0
  .while dIdx < GUI_RGB_COUNT
    mov eax, dIdx
    lea xcx, GUI_RgbTab
    mov edx, [xcx + 8*xax]
    mov dColor, edx
    CheckProc <invoke RGB24To16ColorIndex, dColor>, <RGB24To16ColorIndex>
    mov ecx, dIdx
    lea xdx, GUI_RgbTab
    .if eax != [xdx + 8*xcx + 4]
      inc dMismatch
      DbgHex dColor, "RGB24To16ColorIndex mismatch for color"
    .endif
    inc dIdx
  .endw
  TestAssert <dMismatch == 0>, <RGB24To16ColorIndex test 1>

  DbgLine

; ==================================================================================================
; GetDlgBaseUnits  (average char width of A..Za..z and text height of a DC)
; ==================================================================================================
  mov hDC, $invoke(CreateCompatibleDC, NULL)
  invoke GetTextMetrics, hDC, addr TM
  invoke GetTextExtentPoint32A, hDC, \
         $OfsCStrA("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"), 52, addr Sz
  mov eax, Sz.cx_
  xor edx, edx
  mov ecx, 52
  div ecx
  mov dVal, eax                                         ;Expected X DBU
  CheckProc <invoke GetDlgBaseUnits, hDC>, <GetDlgBaseUnits>
  mov dVal2, ecx
  TestAssert <(eax == dVal) && (eax !!= 0)>, <GetDlgBaseUnits test 1>
  mov eax, TM.tmHeight
  TestAssert <(eax == dVal2) && (eax !!= 0)>, <GetDlgBaseUnits test 2>
  invoke DeleteDC, hDC

  DbgLine

; ==================================================================================================
; AppsUseLightTheme / SystemUsesLightTheme  (compared with RegGetValue, default TRUE)
; ==================================================================================================
  mov dVal, TRUE
  mov dSize, sizeof(DWORD)
  invoke RegGetValueW, HKEY_CURRENT_USER, \
                       $OfsCStrW("Software\Microsoft\Windows\CurrentVersion\Themes\Personalize"), \
                       $OfsCStrW("AppsUseLightTheme"), GUI_RRF_RT_DWORD, NULL, addr dVal, addr dSize
  .if eax != ERROR_SUCCESS
    mov dVal, TRUE
  .endif
  CheckProc <invoke AppsUseLightTheme>, <AppsUseLightTheme>
  TestAssert <eax == dVal>, <AppsUseLightTheme test 1>

  mov dVal, TRUE
  mov dSize, sizeof(DWORD)
  invoke RegGetValueW, HKEY_CURRENT_USER, \
                       $OfsCStrW("Software\Microsoft\Windows\CurrentVersion\Themes\Personalize"), \
                       $OfsCStrW("SystemUsesLightTheme"), GUI_RRF_RT_DWORD, NULL, addr dVal, addr dSize
  .if eax != ERROR_SUCCESS
    mov dVal, TRUE
  .endif
  CheckProc <invoke SystemUsesLightTheme>, <SystemUsesLightTheme>
  TestAssert <eax == dVal>, <SystemUsesLightTheme test 1>

  DbgLine

; ==================================================================================================
; AreVisualStylesEnabled  (compared with IsThemeActive && IsAppThemed)
; ==================================================================================================
  mov dVal, FALSE
  invoke IsThemeActive
  .if eax != 0
    invoke IsAppThemed
    .if eax != 0
      mov dVal, TRUE
    .endif
  .endif
  ; Was LIBRARY BUG (fixed): 64\AreVisualStylesEnabled.asm declared the uxtheme imports with
  ;   "proto stdcall" => decorated externals _IsThemeActive@0 / _IsAppThemed@0 (LNK2019).
  CheckProc <invoke AreVisualStylesEnabled>, <AreVisualStylesEnabled>
  .if eax != 0
    mov eax, TRUE
  .endif
  TestAssert <eax == dVal>, <AreVisualStylesEnabled test 1>

  DbgLine

; ==================================================================================================
; Hidden test windows (never shown)
; ==================================================================================================
  invoke MemZero, addr WC, sizeof(WC)
  mov WC.cbSize, sizeof(WNDCLASSEX)
  lea xax, GUI_TestWndProc
  mov WC.lpfnWndProc, xax
  m2m WC.hInstance, hInstance, xax
  c2m WC.lpszClassName, $OfsCStr("ObjMemTestGuiCls"), xax
  invoke RegisterClassEx, addr WC

  ;Parent window with both scrollbars and 3 children
  invoke CreateWindowEx, 0, $OfsCStr("ObjMemTestGuiCls"), $OfsCStr("ObjMemTest P"), \
                         WS_OVERLAPPEDWINDOW or WS_HSCROLL or WS_VSCROLL, \
                         100, 100, 300, 200, NULL, NULL, hInstance, NULL
  mov hWndP, xax
  invoke CreateWindowEx, 0, $OfsCStr("ObjMemTestGuiCls"), NULL, WS_CHILD, \
                         0, 0, 10, 10, hWndP, 1, hInstance, NULL
  mov hChild1, xax
  invoke CreateWindowEx, 0, $OfsCStr("ObjMemTestGuiCls"), NULL, WS_CHILD, \
                         10, 0, 10, 10, hWndP, 2, hInstance, NULL
  mov hChild2, xax
  invoke CreateWindowEx, 0, $OfsCStr("ObjMemTestGuiCls"), NULL, WS_CHILD, \
                         20, 0, 10, 10, hWndP, 3, hInstance, NULL
  mov hChild3, xax
  ;Plain window without scrollbars and children
  invoke CreateWindowEx, 0, $OfsCStr("ObjMemTestGuiCls"), $OfsCStr("ObjMemTest 2"), \
                         WS_OVERLAPPEDWINDOW, 120, 120, 300, 200, NULL, NULL, hInstance, NULL
  mov hWnd2, xax

  .if (hWndP == 0) || (hChild1 == 0) || (hChild2 == 0) || (hChild3 == 0) || (hWnd2 == 0)
    TestFail "GUI test windows could not be created"
  .else

; ==================================================================================================
; GetRawClientRect  (client rect including scrollbars)
; ==================================================================================================
  invoke GetClientRect, hWndP, addr Rct2
  CheckProc <invoke GetRawClientRect, hWndP, addr Rct>, <GetRawClientRect>
  invoke GetSystemMetrics, SM_CXVSCROLL
  add eax, Rct2.right
  TestAssert <(eax == Rct.right) && (Rct.left == 0)>, <GetRawClientRect test 1>
  invoke GetSystemMetrics, SM_CYHSCROLL
  add eax, Rct2.bottom
  TestAssert <(eax == Rct.bottom) && (Rct.top == 0)>, <GetRawClientRect test 2>
  ;Without scrollbars = GetClientRect
  invoke GetClientRect, hWnd2, addr Rct2
  CheckProc <invoke GetRawClientRect, hWnd2, addr Rct>, <GetRawClientRect>
  mov eax, Rct2.right
  mov ecx, Rct2.bottom
  TestAssert <(eax == Rct.right) && (ecx == Rct.bottom)>, <GetRawClientRect test 3>

  DbgLine

; ==================================================================================================
; IsScrollBarVisible  (WS_HSCROLL / WS_VSCROLL style check)
; ==================================================================================================
  CheckProc <invoke IsScrollBarVisible, hWndP, SB_VERT>, <IsScrollBarVisible>
  TestAssert <eax == TRUE>, <IsScrollBarVisible test 1>
  CheckProc <invoke IsScrollBarVisible, hWndP, SB_HORZ>, <IsScrollBarVisible>
  TestAssert <eax == TRUE>, <IsScrollBarVisible test 2>
  CheckProc <invoke IsScrollBarVisible, hWnd2, SB_VERT>, <IsScrollBarVisible>
  TestAssert <eax == FALSE>, <IsScrollBarVisible test 3>
  CheckProc <invoke IsScrollBarVisible, hWnd2, SB_HORZ>, <IsScrollBarVisible>
  TestAssert <eax == FALSE>, <IsScrollBarVisible test 4>

  DbgLine

; ==================================================================================================
; SetClientSize  (resize the window so that the client area has the given size)
; ==================================================================================================
  CheckProc <invoke SetClientSize, hWnd2, 250, 150>, <SetClientSize>
  invoke GetClientRect, hWnd2, addr Rct
  TestAssert <(Rct.right == 250) && (Rct.bottom == 150)>, <SetClientSize test 1>
  ;With a menu bar
  mov hMenu, $invoke(CreateMenu)
  invoke AppendMenu, hMenu, MF_STRING, 1, $OfsCStr("File")
  invoke AppendMenu, hMenu, MF_STRING, 2, $OfsCStr("Edit")
  invoke SetMenu, hWnd2, hMenu                          ;Destroyed with the window
  CheckProc <invoke SetClientSize, hWnd2, 320, 180>, <SetClientSize>
  invoke GetClientRect, hWnd2, addr Rct
  TestAssert <(Rct.right == 320) && (Rct.bottom == 180)>, <SetClientSize test 2>
  invoke IsWindowVisible, hWnd2
  TestAssert <eax == FALSE>, <SetClientSize test 3>

  DbgLine

; ==================================================================================================
; MoveWindowVisible  (move a window, but keep it inside the work area of a monitor)
; ==================================================================================================
  invoke GetWindowRect, hWndP, addr Rct2
  mov eax, Rct2.right
  sub eax, Rct2.left
  mov dWidth, eax
  mov eax, Rct2.bottom
  sub eax, Rct2.top
  mov dHeight, eax
  CheckProc <invoke MoveWindowVisible, hWndP, -5000, -5000>, <MoveWindowVisible>
  invoke GetWindowRect, hWndP, addr Rct
  invoke MonitorFromWindow, hWndP, MONITOR_DEFAULTTONEAREST
  mov MI.cbSize, sizeof(MONITORINFO)
  mov xcx, xax
  invoke GetMonitorInfo, xcx, addr MI
  mov eax, Rct.left
  mov ecx, Rct.top
  TestAssert <(SDWORD ptr eax !>= MI.rcWork.left) && (SDWORD ptr ecx !>= MI.rcWork.top)>, <MoveWindowVisible test 1>
  mov eax, Rct.right
  mov ecx, Rct.bottom
  TestAssert <(SDWORD ptr eax !<= MI.rcWork.right) && (SDWORD ptr ecx !<= MI.rcWork.bottom)>, <MoveWindowVisible test 2>
  mov eax, Rct.right
  sub eax, Rct.left
  mov ecx, Rct.bottom
  sub ecx, Rct.top
  TestAssert <(eax == dWidth) && (ecx == dHeight)>, <MoveWindowVisible test 3>
  ;A position that is already visible is kept
  mov eax, MI.rcWork.left
  add eax, 10
  mov dVal, eax
  mov eax, MI.rcWork.top
  add eax, 10
  mov dVal2, eax
  CheckProc <invoke MoveWindowVisible, hWndP, dVal, dVal2>, <MoveWindowVisible>
  invoke GetWindowRect, hWndP, addr Rct
  mov eax, dVal
  mov ecx, dVal2
  TestAssert <(eax == Rct.left) && (ecx == Rct.top)>, <MoveWindowVisible test 4>
  invoke IsWindowVisible, hWndP
  TestAssert <eax == FALSE>, <MoveWindowVisible test 5>

  DbgLine

; ==================================================================================================
; GetBottomWindow  (Z order bottom child window)
; ==================================================================================================
  invoke GetTopWindow, hWndP
  invoke GetWindow, xax, GW_HWNDLAST
  mov xVal, xax
  CheckProc <invoke GetBottomWindow, hWndP>, <GetBottomWindow>
  mov xcx, xVal
  TestAssert <(xax == xcx) && (xax !!= 0)>, <GetBottomWindow test 1>
  ;No children => 0 expected
  ; Was LIBRARY BUG (fixed): when GetTopWindow returns 0 the loop is never entered and the uninitialized
  ;   rdi (here the caller's -1 from CheckProc) is returned instead of 0.
  CheckProc <invoke GetBottomWindow, hWnd2>, <GetBottomWindow>
  TestAssert <xax == 0>, <GetBottomWindow test 2>

  DbgLine

; ==================================================================================================
; SendChildrenMessage / SendChildMessage  (send a message to all children)
; ==================================================================================================
  mov GUI_dMsgCount, 0
  mov GUI_xMsgSum, 0
  CheckProc <invoke SendChildrenMessage, hWndP, GUI_WM_TEST, 5, 7>, <SendChildrenMessage>
  TestAssert <GUI_dMsgCount == 3>, <SendChildrenMessage test 1>
  TestAssert <GUI_xMsgSum == 3*(5 + 7)>, <SendChildrenMessage test 2>
  ;No children => no message
  mov GUI_dMsgCount, 0
  CheckProc <invoke SendChildrenMessage, hWnd2, GUI_WM_TEST, 5, 7>, <SendChildrenMessage>
  TestAssert <GUI_dMsgCount == 0>, <SendChildrenMessage test 3>
  ;EnumChildWindows callback called directly
  mov GUI_dMsgCount, 0
  mov GUI_xMsgSum, 0
  mov ChildMsg.dMsgID, GUI_WM_TEST
  mov ChildMsg.wParam, 100
  mov ChildMsg.lParam, 23
  CheckProc <invoke SendChildMessage, hChild2, addr ChildMsg>, <SendChildMessage>
  TestAssert <eax == TRUE>, <SendChildMessage test 1>
  TestAssert <(GUI_dMsgCount == 1) && (GUI_xMsgSum == 123)>, <SendChildMessage test 2>

  DbgLine

  .endif

; ==================================================================================================
; WndFadeIn / WndFadeOut
; ==================================================================================================
  ; skipped: WndFadeIn always calls ShowWindow (SW_SHOWNA / SW_SHOWNORMAL) => would show a window
  TestSkip "WndFadeIn: skipped - always shows the window (ShowWindow)"
  ;WndFadeOut only changes the alpha value of a layered window, it never shows it
  invoke CreateWindowEx, GUI_WS_EX_LAYERED or WS_EX_TOOLWINDOW, $OfsCStr("ObjMemTestGuiCls"), \
                         NULL, WS_POPUP, 0, 0, 50, 50, NULL, NULL, hInstance, NULL
  mov hWndL, xax
  .if xax != 0
    CheckProc <invoke WndFadeOut, hWndL, 255, 0, 85, 0>, <WndFadeOut>
    mov bAlpha, 0FFh
    mov dLwaFlags, 0
    invoke GetLayeredWindowAttributes, hWndL, addr crKey, addr bAlpha, addr dLwaFlags
    TestAssert <(eax !!= 0) && (bAlpha == 0)>, <WndFadeOut test 1>
    TestAssert <dLwaFlags & GUI_LWA_ALPHA>, <WndFadeOut test 2>
    invoke IsWindowVisible, hWndL
    TestAssert <eax == FALSE>, <WndFadeOut test 3>
    ;Start < Stop => nothing is changed
    CheckProc <invoke WndFadeOut, hWndL, 10, 200, 10, 0>, <WndFadeOut>
    invoke GetLayeredWindowAttributes, hWndL, addr crKey, addr bAlpha, addr dLwaFlags
    TestAssert <bAlpha == 0>, <WndFadeOut test 4>
    invoke DestroyWindow, hWndL
  .else
    TestFail "WndFadeOut: layered test window could not be created"
  .endif

  DbgLine

; ==================================================================================================
; LoadCommonControls  (InitCommonControlsEx wrapper)
; ==================================================================================================
  CheckProc <invoke LoadCommonControls, GUI_ICC_LISTVIEW>, <LoadCommonControls>
  invoke CreateWindowEx, 0, $OfsCStr("SysListView32"), NULL, WS_POPUP, \
                         0, 0, 50, 50, NULL, NULL, hInstance, NULL
  mov hWndLV, xax
  TestAssert <hWndLV !!= 0>, <LoadCommonControls test 1>
  .if hWndLV != 0
    invoke DestroyWindow, hWndLV
  .endif

  DbgLine

  ;Destroy the test windows
  .if hWndP != 0
    invoke DestroyWindow, hWndP                         ;Destroys the children too
  .endif
  .if hWnd2 != 0
    invoke DestroyWindow, hWnd2                         ;Destroys the menu too
  .endif
  invoke UnregisterClass, $OfsCStr("ObjMemTestGuiCls"), hInstance

; ==================================================================================================
; DrawRoundedRect  (anti-aliased rounded rect, memory DC)
; ==================================================================================================
  mov hDC, $invoke(CreateCompatibleDC, NULL)
  mov hBmp, $invoke(GUI_CreateDib, 64, 64)
  mov hPrvBmp, $invoke(SelectObject, hDC, hBmp)
  invoke GUI_FillRect, hDC, 0, 0, 64, 64, $RGB(255,255,255)
  CheckProc <invoke DrawRoundedRect, hDC, 10, 10, 40, 30, 8, $RGB(255,0,0)>, <DrawRoundedRect>
  invoke GdiFlush
  invoke GetPixel, hDC, 30, 25                          ;Center
  TestAssert <eax == $RGB(255,0,0)>, <DrawRoundedRect test 1>
  invoke GetPixel, hDC, 30, 10                          ;Middle of the top edge
  TestAssert <eax == $RGB(255,0,0)>, <DrawRoundedRect test 2>
  invoke GetPixel, hDC, 10, 25                          ;Middle of the left edge
  TestAssert <eax == $RGB(255,0,0)>, <DrawRoundedRect test 3>
  invoke GetPixel, hDC, 49, 39                          ;Last pixel of the bottom-right corner
  TestAssert <eax !!= $RGB(255,0,0)>, <DrawRoundedRect test 4>
  invoke GetPixel, hDC, 10, 10                          ;Top-left corner, outside the arc
  TestAssert <eax !!= $RGB(255,0,0)>, <DrawRoundedRect test 5>
  invoke GetPixel, hDC, 50, 25                          ;Right of the rect
  TestAssert <eax == $RGB(255,255,255)>, <DrawRoundedRect test 6>
  invoke GetPixel, hDC, 30, 40                          ;Below the rect
  TestAssert <eax == $RGB(255,255,255)>, <DrawRoundedRect test 7>
  invoke GetPixel, hDC, 30, 39                          ;Middle of the bottom edge
  TestAssert <eax == $RGB(255,0,0)>, <DrawRoundedRect test 8>

  DbgLine

; ==================================================================================================
; DrawTransparentBitmap  (bitmap with a transparent color onto a memory DC)
; ==================================================================================================
  ;Source: 4x4 magenta with one red pixel at (1,1) and one green pixel at (3,2)
  mov hBmp2, $invoke(GUI_CreateDib, 4, 4)
  mov pTemp, xax
  invoke CreateCompatibleDC, NULL
  mov xVal, xax
  invoke SelectObject, xVal, hBmp2
  mov pTemp, xax
  invoke GUI_FillRect, xVal, 0, 0, 4, 4, $RGB(255,0,255)
  invoke SetPixelV, xVal, 1, 1, $RGB(255,0,0)
  invoke SetPixelV, xVal, 3, 2, $RGB(0,255,0)
  invoke SelectObject, xVal, pTemp
  invoke DeleteDC, xVal
  ;Destination background: blue
  invoke GUI_FillRect, hDC, 0, 0, 64, 64, $RGB(0,0,255)
  CheckProc <invoke DrawTransparentBitmap, hDC, hBmp2, 4, 4, $RGB(255,0,255)>, <DrawTransparentBitmap>
  invoke GdiFlush
  invoke GetPixel, hDC, 5, 5
  TestAssert <eax == $RGB(255,0,0)>, <DrawTransparentBitmap test 1>
  invoke GetPixel, hDC, 7, 6
  TestAssert <eax == $RGB(0,255,0)>, <DrawTransparentBitmap test 2>
  invoke GetPixel, hDC, 4, 4                            ;Transparent pixel
  TestAssert <eax == $RGB(0,0,255)>, <DrawTransparentBitmap test 3>
  invoke GetPixel, hDC, 6, 5                            ;Transparent pixel
  TestAssert <eax == $RGB(0,0,255)>, <DrawTransparentBitmap test 4>
  invoke GetPixel, hDC, 8, 8                            ;Outside the bitmap
  TestAssert <eax == $RGB(0,0,255)>, <DrawTransparentBitmap test 5>
  ;TBM_FIRSTPIXEL: top-left pixel (magenta) is the transparent color
  invoke GUI_FillRect, hDC, 0, 0, 64, 64, $RGB(255,255,0)
  CheckProc <invoke DrawTransparentBitmap, hDC, hBmp2, 20, 20, GUI_TBM_FIRSTPIXEL>, <DrawTransparentBitmap>
  invoke GdiFlush
  invoke GetPixel, hDC, 21, 21
  TestAssert <eax == $RGB(255,0,0)>, <DrawTransparentBitmap test 6>
  invoke GetPixel, hDC, 20, 20
  TestAssert <eax == $RGB(255,255,0)>, <DrawTransparentBitmap test 7>
  ;The source bitmap must be unchanged
  mov xVal, $invoke(CreateCompatibleDC, NULL)
  invoke SelectObject, xVal, hBmp2
  mov pTemp, xax
  invoke GetPixel, xVal, 0, 0
  mov dVal, eax
  invoke GetPixel, xVal, 1, 1
  mov dVal2, eax
  invoke SelectObject, xVal, pTemp
  invoke DeleteDC, xVal
  TestAssert <(dVal == $RGB(255,0,255)) && (dVal2 == $RGB(255,0,0))>, <DrawTransparentBitmap test 8>
  invoke DeleteObject, hBmp2

  invoke SelectObject, hDC, hPrvBmp
  invoke DeleteObject, hBmp
  invoke DeleteDC, hDC

  DbgLine

; ==================================================================================================
; Bmp2Rgn  (region of the non transparent pixels)
; ==================================================================================================
  ;8x8 red (transparent) bitmap with a blue 4x4 square at (2,2)-(5,5) and a blue pixel at (0,0)
  mov hBmp, $invoke(GUI_CreateDib, 8, 8)
  mov hDC, $invoke(CreateCompatibleDC, NULL)
  mov hPrvBmp, $invoke(SelectObject, hDC, hBmp)
  invoke GUI_FillRect, hDC, 0, 0, 8, 8, $RGB(255,0,0)
  invoke GUI_FillRect, hDC, 2, 2, 6, 6, $RGB(0,0,255)
  invoke SetPixelV, hDC, 0, 0, $RGB(0,0,255)
  invoke SelectObject, hDC, hPrvBmp
  invoke DeleteDC, hDC
  CheckProc <invoke Bmp2Rgn, hBmp, $RGB(255,0,0)>, <Bmp2Rgn>
  mov hRgn, xax
  TestAssert <xax !!= 0>, <Bmp2Rgn test 1>
  .if hRgn != 0
    invoke PtInRegion, hRgn, 3, 3
    TestAssert <eax !!= 0>, <Bmp2Rgn test 2>
    invoke PtInRegion, hRgn, 5, 5
    TestAssert <eax !!= 0>, <Bmp2Rgn test 3>
    invoke PtInRegion, hRgn, 6, 6
    TestAssert <eax == 0>, <Bmp2Rgn test 4>
    invoke PtInRegion, hRgn, 1, 1
    TestAssert <eax == 0>, <Bmp2Rgn test 5>
    invoke PtInRegion, hRgn, 0, 0                       ;Orientation check (top-left)
    TestAssert <eax !!= 0>, <Bmp2Rgn test 6>
    invoke PtInRegion, hRgn, 0, 7                       ;Bottom-left is transparent
    TestAssert <eax == 0>, <Bmp2Rgn test 7>
    invoke GetRgnBox, hRgn, addr Rct
    TestAssert <(Rct.left == 0) && (Rct.top == 0) && (Rct.right == 6) && (Rct.bottom == 6)>, <Bmp2Rgn test 8>
    invoke DeleteObject, hRgn
  .endif
  ;Inverted: blue is transparent => the red area is the region
  CheckProc <invoke Bmp2Rgn, hBmp, $RGB(0,0,255)>, <Bmp2Rgn>
  mov hRgn, xax
  .if xax != 0
    invoke PtInRegion, hRgn, 0, 0
    TestAssert <eax == 0>, <Bmp2Rgn test 9>
    invoke PtInRegion, hRgn, 7, 7
    TestAssert <eax !!= 0>, <Bmp2Rgn test 10>
    invoke DeleteObject, hRgn
  .else
    TestFail "Bmp2Rgn test 9: FAIL"
  .endif
  invoke DeleteObject, hBmp
  ;Invalid bitmap handle => 0
  CheckProc <invoke Bmp2Rgn, 0, 0>, <Bmp2Rgn>
  TestAssert <xax == 0>, <Bmp2Rgn test 11>

  DbgLine

; ==================================================================================================
; CreateBitmapFromFileInMem  (HBITMAP from a .bmp file image in memory)
; ==================================================================================================
  CheckProc <invoke CreateBitmapFromFileInMem, offset GUI_BmpFile>, <CreateBitmapFromFileInMem>
  mov hBmp, xax
  TestAssert <xax !!= 0>, <CreateBitmapFromFileInMem test 1>
  .if hBmp != 0
    invoke GetObject, hBmp, sizeof(BITMAP), addr BmpInfo
    TestAssert <(BmpInfo.bmWidth == 2) && (BmpInfo.bmHeight == 2)>, <CreateBitmapFromFileInMem test 2>
    mov hDC, $invoke(CreateCompatibleDC, NULL)
    mov hPrvBmp, $invoke(SelectObject, hDC, hBmp)
    invoke GetPixel, hDC, 0, 0
    TestAssert <eax == $RGB(255,0,0)>, <CreateBitmapFromFileInMem test 3>
    invoke GetPixel, hDC, 1, 0
    TestAssert <eax == $RGB(255,255,255)>, <CreateBitmapFromFileInMem test 4>
    invoke GetPixel, hDC, 0, 1
    TestAssert <eax == $RGB(0,0,255)>, <CreateBitmapFromFileInMem test 5>
    invoke GetPixel, hDC, 1, 1
    TestAssert <eax == $RGB(0,255,0)>, <CreateBitmapFromFileInMem test 6>
    invoke SelectObject, hDC, hPrvBmp
    invoke DeleteDC, hDC
    invoke DeleteObject, hBmp
  .endif

  DbgLine

; ==================================================================================================
; Skipped procedures
; ==================================================================================================
  ; skipped: need a PNG / compressed resource in the executable, the test project has none
  TestSkip "LoadPngFromResourceA: skipped - needs a PNG resource in the executable"
  TestSkip "LoadPngFromResourceW: skipped - needs a PNG resource in the executable"
  TestSkip "CreateBitmapFromCompressedFileInRes: skipped - needs a compressed resource in the executable"
  TestSkip "CreateIconFromCompressedFileInRes: skipped - needs a compressed resource in the executable"
  TestSkip "CreateCursorFromCompressedFileInRes: skipped - needs a compressed resource in the executable"
  ; skipped: interactive (shows a message box and waits for the user)
  TestSkip "MsgBoxA: skipped - interactive"
  TestSkip "MsgBoxW: skipped - interactive"

; ==================================================================================================
; SetMsgBoxThemes / SetMsgBoxFlash
; ==================================================================================================
  ; skipped: both procs only store settings (no UI), but they are assembled in MsgBoxA.obj, which
  ;   references the TextView object template (TPL_OA_TextView). Linking them requires the TextView
  ;   object and its collection objects (XWCollection, DataCollection, SortedDataCollection, ...)
  ;   in the executable, which the test project does not load.
  TestSkip "SetMsgBoxThemes: skipped - links MsgBoxA.obj, needs the TextView object in the exe"
  TestSkip "SetMsgBoxFlash: skipped - links MsgBoxA.obj, needs the TextView object in the exe"

  invoke TestSaveBitmapFunctions

  ret
TestGUIFunctions endp
