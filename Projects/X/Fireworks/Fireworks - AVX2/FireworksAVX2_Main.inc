; ==================================================================================================
; Title:      FireworksAVX2_Main.inc
; Author:     G. Friedrich
; Version:    1.3.0
; Purpose:    ObjAsm Fireworks.
; Version:    Version 1.3.0, December 2026
;             - F11 = fill screen (borderless window over the whole monitor), again F11 or
;               Esc = back to the previous window placement.
;             Version 1.2.0, December 2026 (Fireworks - AVX2)
;             - AVX2 check at startup; minimum client width 16 (AVX2 flash).
;             Version 1.1.0, December 2026
;             - Same features and caption as Fireworks - GPU: Space = pause, G = gravity,
;               E = effects, left click = explosion at the mouse position, resizable window
;               (the Fireworks object is restarted with the new size), caption with size, fps
;               and modes.
;             Version 1.0.0
;             - Initial release.
; ==================================================================================================


CLS_STYLE       equ   CS_BYTEALIGNCLIENT or CS_VREDRAW or CS_HREDRAW
WND_STYLE       equ   WS_OVERLAPPEDWINDOW
WND_STYLE_EX    equ   WS_EX_APPWINDOW

CLIENT_WIDTH    equ   1280                  ;Same as Fireworks - GPU
CLIENT_HEIGHT   equ   720

TIMERID         equ   125
PF_AVX2_AVAILABLE equ 40                    ;IsProcessorFeaturePresent: AVX2 and OS support
MIN_WIDTH       equ   16                    ;Fireworks.Flash processes 16 pixels at once

CStr szFireworksApp, "Application"

Object Application, ApplicationID, SdiApp
  RedefineMethod    Init
  RedefineMethod    OnSize,         WPARAM, LPARAM
  StaticMethod      Restart
  StaticMethod      ShowTitle
  StaticMethod      Startup
  StaticMethod      ToggleFillScreen

  VirtualEvent      OnClose,        WM_CLOSE
  VirtualEvent      OnQueryEndSession, WM_QUERYENDSESSION
  VirtualEvent      OnEnterSizeMove,WM_ENTERSIZEMOVE
  VirtualEvent      OnExitSizeMove, WM_EXITSIZEMOVE
  VirtualEvent      OnKeyDown,      WM_KEYDOWN
  VirtualEvent      OnLButtonDown,  WM_LBUTTONDOWN
  VirtualEvent      OnTimer,        WM_TIMER

  DefineVariable    hTimer,         HANDLE,     0
  DefineVariable    dFps,           DWORD,      0
  DefineVariable    dClientWidth,   DWORD,      0       ;Size the Fireworks object runs with
  DefineVariable    dClientHeight,  DWORD,      0
  DefineVariable    bSizing,        DWORD,      FALSE   ;Inside the size / move loop
  DefineVariable    bFillScreen,    DWORD,      FALSE   ;F11 fill screen mode
  DefineVariable    SavedPlacement, WINDOWPLACEMENT, {} ;Window placement before fill screen

  Embed     Fwks,   Fireworks
ObjectEnd


.code
; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.Init
; Purpose:    Initialize the Application application object.
; Arguments:  None.
; Return:     Nothing.

Method Application.Init, uses xsi
  local Rct:RECT

  SetObject xsi
  ACall xsi.Init

  invoke IsProcessorFeaturePresent, PF_AVX2_AVAILABLE
  .if eax == FALSE
    invoke MessageBox, 0, $OfsCStr("This program needs a CPU with AVX2 (and FMA3)."), \
                       offset szAppTitle, MB_OK or MB_ICONERROR
    invoke ExitProcess, 1
  .endif

  mov Rct.left, 0
  mov Rct.top, 0
  mov Rct.right, CLIENT_WIDTH
  mov Rct.bottom, CLIENT_HEIGHT
  invoke AdjustWindowRectEx, addr Rct, WND_STYLE, FALSE, WND_STYLE_EX
  mov eax, Rct.right
  sub eax, Rct.left
  mov Rct.right, eax
  mov eax, Rct.bottom
  sub eax, Rct.top
  mov Rct.bottom, eax
  invoke CreateWindowEx, WND_STYLE_EX, offset szFireworksApp, offset szAppTitle, WND_STYLE, \
         CW_USEDEFAULT, CW_USEDEFAULT, Rct.right, Rct.bottom, NULL, NULL, hInstance, pSelf
  invoke ShowWindow, [xsi].hWnd, SW_SHOWNORMAL
  invoke UpdateWindow, [xsi].hWnd

  OCall xsi.Restart                                     ;Start the Fireworks object
  mov [xsi].hTimer, $invoke(SetTimer, [xsi].hWnd, TIMERID, 1000, NULL)
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnClose
; Purpose:    Event procedure for WM_CLOSE message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnClose, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  invoke MessageBox, [xsi].hWnd, $OfsCStr("Are you sure ?"), $OfsCStr("Application exit"), \
                     MB_YESNO or MB_ICONQUESTION
  .if eax == IDNO
    xor eax, eax
  .else
    OCall [xsi].Fwks::Fireworks.Done

    .if [xsi].hTimer != 0
      invoke KillTimer, [xsi].hWnd, TIMERID
    .endif

    invoke DefWindowProc, [xsi].hWnd, WM_CLOSE, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnQueryEndSession
; Purpose:    Event procedure for WM_QUERYENDSESSION message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = TRUE if the session can end, otherwise FALSE.

Method Application.OnQueryEndSession, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  invoke MessageBox, [xsi].hWnd, $OfsCStr("Are you sure ?"), $OfsCStr("Application exit"), \
                     MB_YESNO or MB_ICONQUESTION
  .if eax == IDNO
    xor eax, eax
  .else
    mov eax, TRUE
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnEnterSizeMove
; Purpose:    The user starts to resize or move the window: restart only when it ends.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method Application.OnEnterSizeMove,, wParam:WPARAM, lParam:LPARAM
  SetObject xcx
  mov [xcx].bSizing, TRUE
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnExitSizeMove
; Purpose:    The user ended resizing or moving the window: restart with the new size.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method Application.OnExitSizeMove, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov [xsi].bSizing, FALSE
  OCall xsi.Restart
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnKeyDown
; Purpose:    Esc = leave fill screen or quit, F11 = fill screen on / off, Space = pause / resume,
;             G = gravity on / off, E = effects on / off.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method Application.OnKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  .if eax == VK_ESCAPE
    .if [xsi].bFillScreen != FALSE                      ;Esc leaves fill screen first
      OCall xsi.ToggleFillScreen
    .else
      invoke SendMessage, [xsi].hWnd, WM_CLOSE, 0, 0
    .endif
  .elseif eax == VK_F11
    OCall xsi.ToggleFillScreen
  .elseif eax == VK_SPACE
    .if [xsi].Fwks.dPaused == FALSE
      mov [xsi].Fwks.dPaused, TRUE
      invoke SetWindowText, [xsi].hWnd, $OfsCStr("Paused - press Space to resume")
    .else
      mov [xsi].Fwks.dFrameCount, 0
      mov [xsi].Fwks.dPaused, FALSE
      OCall xsi.ShowTitle
    .endif
  .elseif eax == 'G'
    xor [xsi].Fwks.dMode, mask FWK_GMode
    OCall xsi.ShowTitle
  .elseif eax == 'E'
    xor [xsi].Fwks.dMode, mask FWK_EMode
    OCall xsi.ShowTitle
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnLButtonDown
; Purpose:    Explode the shell with the shortest remaining life at the mouse position.
; Arguments:  Arg1: Key flags.
;             Arg2: Mouse position (client coordinates).
; Return:     eax = Zero.

Method Application.OnLButtonDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  local dPosX:DWORD, dPosY:DWORD

  SetObject xsi
  .if [xsi].Fwks.hFireThread != 0 && [xsi].Fwks.dPaused == FALSE
    mov xax, lParam
    movsx ecx, ax
    sub ecx, [xsi].Fwks.OutputRect.left                 ;Client => Pixelfield coordinates
    mov dPosX, ecx
    sar eax, 16
    movsx eax, ax
    sub eax, [xsi].Fwks.OutputRect.top
    mov dPosY, eax
    OCall [xsi].Fwks::Fireworks.Launch, dPosX, dPosY
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnSize
; Purpose:    Restart the Fireworks object with the new size (maximize, restore).
;             While the user drags the frame, the restart waits for WM_EXITSIZEMOVE.
; Arguments:  Arg1: Resize type.
;             Arg2: New client width (low word) and height (high word).
; Return:     eax = Zero.

Method Application.OnSize, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  ACall xsi.OnSize, wParam, lParam
  .if wParam != SIZE_MINIMIZED && [xsi].bSizing == FALSE && [xsi].Fwks.hFireThread != 0
    OCall xsi.Restart
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnTimer
; Purpose:    Event procedure for WM_TIMER message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnTimer, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  .if [xsi].Fwks.dPaused == FALSE
    mov eax, [xsi].Fwks.dFrameCount
    mov [xsi].dFps, eax
    sub [xsi].Fwks.dFrameCount, eax                     ;Keep frames counted meanwhile
    OCall xsi.ShowTitle
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Restart
; Purpose:    (Re)start the Fireworks object with the current client size, if it changed.
; Arguments:  None.
; Return:     Nothing.

Method Application.Restart, uses xsi
  local CRect:RECT

  SetObject xsi
  invoke GetClientRect, [xsi].hWnd, addr CRect
  mov eax, CRect.right
  mov ecx, CRect.bottom
  .if eax >= MIN_WIDTH && ecx >= 4
    .if eax != [xsi].dClientWidth || ecx != [xsi].dClientHeight
      mov [xsi].dClientWidth, eax
      mov [xsi].dClientHeight, ecx
      .if [xsi].Fwks.hFireThread != 0
        OCall [xsi].Fwks::Fireworks.Done
      .endif
      OCall [xsi].Fwks::Fireworks.Init, xsi, [xsi].hWnd, addr CRect
      OCall xsi.ShowTitle
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ShowTitle
; Purpose:    Show size, frames per second and modes in the title bar (as Fireworks - GPU).
; Arguments:  None.
; Return:     Nothing.

Method Application.ShowTitle, uses xbx xdi xsi
  local cTitle[256]:CHR

  SetObject xsi
  .if [xsi].Fwks.dPaused != FALSE
    ExitMethod
  .endif
  .ifBitSet [xsi].Fwks.dMode, mask FWK_GMode
    mov xbx, $OfsCStr("atmosphere")
  .else
    mov xbx, $OfsCStr("outer space")
  .endif
  .ifBitSet [xsi].Fwks.dMode, mask FWK_EMode
    mov xdi, $OfsCStr("on")
  .else
    mov xdi, $OfsCStr("off")
  .endif
  invoke wsprintf, addr cTitle, $OfsCStr("%s  -  %u x %u  -  %u fps  -  G: %s, E: %s"), \
                   offset szAppTitle, [xsi].dClientWidth, [xsi].dClientHeight, [xsi].dFps, \
                   xbx, xdi
  invoke SetWindowText, [xsi].hWnd, addr cTitle
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Startup
; Purpose:    Register the object class with the OS.
; Arguments:  None.
; Return:     Nothing.

Method Application.Startup
  local WC:WNDCLASSEX

  mov WC.cbSize, sizeof WNDCLASSEX
  mov WC.style, CLS_STYLE
  m2m WC.lpfnWndProc, $MethodAddr(Application.WndProc), xdx
  m2z WC.cbClsExtra
  m2z WC.cbWndExtra
  m2m WC.hInstance, hInstance, xdx
  mov WC.hbrBackground, $invoke(GetStockObject, BLACK_BRUSH)
  m2z WC.lpszMenuName
  c2m WC.lpszClassName, offset szFireworksApp, xdx
  mov WC.hIcon, $invoke(LoadIcon, hInstance, $OfsCStr("ICON_APP"))
  mov WC.hCursor, $invoke(LoadCursor, 0, IDC_ARROW)
  m2z WC.hIconSm

  invoke RegisterClassEx, addr WC
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ToggleFillScreen
; Purpose:    F11: switch between the normal window and a borderless window that covers the whole
;             monitor the window is on. The placement before is saved and restored.
;             WM_SIZE adapts the rendering to the new size.
; Arguments:  None.
; Return:     Nothing.

Method Application.ToggleFillScreen, uses xsi
  local MonInfo:MONITORINFO, dWidth:DWORD, dHeight:DWORD

  SetObject xsi
  .if [xsi].bFillScreen == FALSE
    mov [xsi].SavedPlacement.length_, sizeof WINDOWPLACEMENT
    invoke GetWindowPlacement, [xsi].hWnd, addr [xsi].SavedPlacement
    mov MonInfo.cbSize, sizeof MONITORINFO
    invoke MonitorFromWindow, [xsi].hWnd, MONITOR_DEFAULTTONEAREST
    invoke GetMonitorInfo, xax, addr MonInfo
    mov eax, MonInfo.rcMonitor.right
    sub eax, MonInfo.rcMonitor.left
    mov dWidth, eax
    mov eax, MonInfo.rcMonitor.bottom
    sub eax, MonInfo.rcMonitor.top
    mov dHeight, eax
    mov [xsi].bFillScreen, TRUE
    invoke SetWindowLongPtr, [xsi].hWnd, GWL_STYLE, WS_POPUP or WS_VISIBLE
    invoke SetWindowPos, [xsi].hWnd, HWND_TOP, MonInfo.rcMonitor.left, MonInfo.rcMonitor.top, \
                         dWidth, dHeight, SWP_FRAMECHANGED or SWP_NOOWNERZORDER
  .else
    mov [xsi].bFillScreen, FALSE
    invoke SetWindowLongPtr, [xsi].hWnd, GWL_STYLE, WND_STYLE or WS_VISIBLE
    invoke SetWindowPlacement, [xsi].hWnd, addr [xsi].SavedPlacement
    invoke SetWindowPos, [xsi].hWnd, NULL, 0, 0, 0, 0, SWP_NOMOVE or SWP_NOSIZE or SWP_NOZORDER or \
                         SWP_NOOWNERZORDER or SWP_FRAMECHANGED
  .endif
MethodEnd
