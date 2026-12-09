; ==================================================================================================
; Title:      D3D11App.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm SDI application base object of the Direct3D 11 demos.
; Notes:      Version C.1.0, December 2026
;               - Replaces the application code that every ObjAsm32 DirectX demo repeated: window
;                 class, main window, menu, about box, message loop with timing and the render
;                 calls.
;               - A demo derives its Application object from D3D11App and redefines:
;                   CreateScene     create the shaders, buffers and states (eax = TRUE if OK)
;                   ReleaseScene    release them
;                   ResizeScene     back buffer size changed (dWidth, dHeight, r4Aspect)
;                   Move            advance the animation by r4Delta seconds
;                                   (r4Time does not advance while bPaused is TRUE)
;                   Render          draw the scene between Clear and Present
;               - Rendering runs in OnIdle. Move gets the time since the last frame, measured
;                 with QueryPerformanceCounter. r4Time is the total animation time.
;               - Before this file, the demo defines szAppTitle, IDM_FILE_EXIT,
;                 IDM_HELP_ABOUT and optionally D3DAPP_WIDTH and D3DAPP_HEIGHT (window size).
;                 The menu resource is "MENU_APP", the icon "ICON_APP".
;               - Keys: Esc = quit, F11 or Alt+Enter = borderless window over the whole monitor
;                 and back (ToggleFullScreen). If the demo defines IDM_FULL_SCREEN, that menu
;                 command toggles it too and its item gets checked.
;               - Full screen is always this borderless window at the desktop resolution, also when
;                 the setup asks for it (on the chosen monitor). The display mode is never changed,
;                 so Explorer does not move the desktop icons of other monitors.
;               - CaptureMouse hides the cursor and keeps it in the client area (mouse steering).
;               - Help/About shows D3D11About (TextView about dialog, D3D11About.inc).
;               - Requires Direct3D11.inc.
; ==================================================================================================


ifndef D3DAPP_WIDTH
  D3DAPP_WIDTH    equ   640                             ;Main window size
endif
ifndef D3DAPP_HEIGHT
  D3DAPP_HEIGHT   equ   480
endif

include ..\Common\D3D11About.inc

D3DAPP_CLSSTYLE   equ   CS_BYTEALIGNWINDOW or CS_BYTEALIGNCLIENT
D3DAPP_STYLE      equ   WS_OVERLAPPEDWINDOW
D3DAPP_EXSTYLE    equ   WS_EX_APPWINDOW

CStr szD3D11AppClass, "OAC_D3D11Demo"

; --------------------------------------------------------------------------------------------------
; Object:     D3D11App
; Purpose:    SDI application that renders with Direct3D 11.

Object D3D11App,, SdiApp
  RedefineMethod    Done
  RedefineMethod    Init,           PD3D11_SETUP
  RedefineMethod    OnIdle,         XWORD
  StaticMethod      Startup
  VirtualMethod     CaptureMouse,   DWORD
  VirtualMethod     CreateScene
  VirtualMethod     Frame
  VirtualMethod     Move,           REAL4
  VirtualMethod     Recreate,       PD3D11_SETUP
  VirtualMethod     ReleaseScene
  VirtualMethod     Render
  VirtualMethod     ResizeScene
  VirtualMethod     SetFullScreen,  DWORD, HMONITOR
  VirtualMethod     ShowFps
  VirtualMethod     ToggleFullScreen

  VirtualEvent      OnCommand,      WM_COMMAND
  VirtualEvent      OnDestroy,      WM_DESTROY
  VirtualEvent      OnEraseBkgnd,   WM_ERASEBKGND
  VirtualEvent      OnKeyDown,      WM_KEYDOWN
  VirtualEvent      OnPaint,        WM_PAINT
  VirtualEvent      OnSetCursor,    WM_SETCURSOR
  VirtualEvent      OnSysChar,      WM_SYSCHAR
  VirtualEvent      OnSysKeyDown,   WM_SYSKEYDOWN
  RedefineMethod    OnSize,         WPARAM, LPARAM

  DefineVariable    pD3D,           $ObjPtr(Direct3D11),  NULL
  DefineVariable    bReady,         DWORD,      FALSE   ;TRUE when the scene is created
  DefineVariable    bPaused,        DWORD,      FALSE   ;TRUE: r4Time stands still
  DefineVariable    dWidth,         DWORD,      0       ;Back buffer size
  DefineVariable    dHeight,        DWORD,      0
  DefineVariable    r4Aspect,       REAL4,      1.0     ;dWidth / dHeight
  DefineVariable    r4Time,         REAL4,      0.0     ;Animation time in seconds
  DefineVariable    r4ClearColor,   REAL4,      4 dup(0.125)  ;RGBA
  DefineVariable    qFrequency,     QWORD,      0       ;Performance counter frequency
  DefineVariable    qLast,          QWORD,      0       ;Counter at the last frame
  DefineVariable    qFpsStart,      QWORD,      0       ;Counter at the start of the FPS period
  DefineVariable    dFrames,        DWORD,      0       ;Frames in the FPS period
  DefineVariable    dFps,           DWORD,      0       ;Frames per second (updated every second)
  DefineVariable    bCaptured,      DWORD,      FALSE   ;Cursor hidden and clipped
  DefineVariable    bFullScreen,    DWORD,      FALSE   ;Borderless window over the monitor (F11)
  DefineVariable    xSavedStyle,    XWORD,      0       ;Window style, menu and placement before
  DefineVariable    hSavedMenu,     HMENU,      0
  DefineVariable    SavedPlacement, WINDOWPLACEMENT, {}
ObjectEnd


.code
; ==================================================================================================
;    D3D11App implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.CaptureMouse
; Purpose:    Hide the cursor and keep it in the client area, or free it.
; Arguments:  Arg1: TRUE to capture, FALSE to free.
; Return:     Nothing.

Method D3D11App.CaptureMouse, uses xsi, bCapture:DWORD
  local Rect:RECT

  SetObject xsi
  mov eax, bCapture
  .if eax != [xsi].bCaptured
    mov [xsi].bCaptured, eax
    .if eax != FALSE
      invoke GetClientRect, [xsi].hWnd, addr Rect
      invoke ClientToScreen, [xsi].hWnd, addr Rect.left
      invoke ClientToScreen, [xsi].hWnd, addr Rect.right
      invoke ClipCursor, addr Rect
      invoke SetCursor, NULL
    .else
      invoke ClipCursor, NULL
      invoke LoadCursor, 0, IDC_ARROW
      invoke SetCursor, xax
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.CreateScene
; Purpose:    Create the scene resources. Redefined by the demo.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method D3D11App.CreateScene
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.Done
; Purpose:    Release the scene and Direct3D if the window did not do it.
; Arguments:  None.
; Return:     Nothing.

Method D3D11App.Done, uses xsi
  SetObject xsi
  OCall xsi.OnDestroy, 0, 0
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.Frame
; Purpose:    Draw one frame: clear, Render, present and update the FPS counter.
; Arguments:  None.
; Return:     Nothing.

Method D3D11App.Frame, uses xsi
  SetObject xsi
  .if [xsi].bReady == FALSE
    ExitMethod
  .endif
  OCall [xsi].pD3D::Direct3D11.Clear, addr [xsi].r4ClearColor
  OCall xsi.Render
  OCall [xsi].pD3D::Direct3D11.Present
  .if eax == DXGI_STATUS_OCCLUDED
    invoke Sleep, 50                                    ;Nothing visible, don't burn the CPU
  .else
    inc [xsi].dFrames
    OCall xsi.ShowFps
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.Init
; Purpose:    Create the main window, Direct3D and the scene.
; Arguments:  Arg1: -> D3D11_SETUP.
; Return:     Nothing. On failure there is no window and Run returns at once.

Method D3D11App.Init, uses xbx xsi, pSetup:PD3D11_SETUP
  local dPosX:DWORD, dPosY:DWORD

  SetObject xsi
  ACall xsi.Init
  invoke QueryPerformanceFrequency, addr [xsi].qFrequency

  ;Centered main window
  invoke GetSystemMetrics, SM_CXSCREEN
  sub eax, D3DAPP_WIDTH
  sar eax, 1
  mov dPosX, eax
  invoke GetSystemMetrics, SM_CYSCREEN
  sub eax, D3DAPP_HEIGHT
  sar eax, 1
  mov dPosY, eax
  invoke CreateWindowEx, D3DAPP_EXSTYLE, offset szD3D11AppClass, offset szAppTitle, \
                         D3DAPP_STYLE, dPosX, dPosY, D3DAPP_WIDTH, D3DAPP_HEIGHT, \
                         NULL, NULL, hInstance, pSelf
  .if [xsi].hWnd == 0
    ExitMethod
  .endif
  invoke ShowWindow, [xsi].hWnd, SW_SHOWNORMAL
  invoke UpdateWindow, [xsi].hWnd

  OCall xsi.Recreate, pSetup
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.Move
; Purpose:    Advance the animation. Redefined by the demo.
; Arguments:  Arg1: Time since the last frame in seconds.
; Return:     Nothing.

Method D3D11App.Move,, r4Delta:REAL4
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.OnCommand
; Purpose:    Event procedure for WM_COMMAND: File/Exit and Help/About.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method D3D11App.OnCommand, uses xsi, wParam:WPARAM, lParam:LPARAM
  local Dlg:$Obj(D3D11About)

  SetObject xsi
  mov xax, wParam
  .if ax == IDM_FILE_EXIT
    invoke SendMessage, [xsi].hWnd, WM_CLOSE, 0, 0
    xor eax, eax
  ifdef IDM_FULL_SCREEN
  .elseif ax == IDM_FULL_SCREEN
    OCall xsi.ToggleFullScreen
    xor eax, eax
  endif
  .elseif ax == IDM_HELP_ABOUT
    New Dlg::D3D11About
    OCall Dlg::D3D11About.Init, xsi, [xsi].hWnd
    OCall Dlg::D3D11About.Show
    OCall Dlg::D3D11About.Done
    invoke QueryPerformanceCounter, addr [xsi].qLast    ;Don't jump over the time in the dialog
    xor eax, eax
  .else
    invoke DefWindowProc, [xsi].hWnd, WM_COMMAND, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.OnDestroy
; Purpose:    Event procedure for WM_DESTROY: release the scene and Direct3D while the window
;             still exists (DXGI leaves full screen first).
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method D3D11App.OnDestroy, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  OCall xsi.CaptureMouse, FALSE
  .if [xsi].pD3D != NULL
    mov [xsi].bReady, FALSE
    OCall xsi.ReleaseScene                              ;Also after a failed CreateScene
    Destroy [xsi].pD3D
    mov [xsi].pD3D, NULL
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.OnEraseBkgnd
; Purpose:    Event procedure for WM_ERASEBKGND. Direct3D covers the whole client area.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = TRUE.

Method D3D11App.OnEraseBkgnd,, wParam:WPARAM, lParam:LPARAM
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.OnIdle
; Purpose:    Advance the animation and draw the next frame.
; Arguments:  Arg1: Number of OnIdle calls since the last message.
; Return:     eax = Non zero to keep getting OnIdle calls.

Method D3D11App.OnIdle, uses xsi, xCount:XWORD
  local qNow:QWORD, r4Delta:REAL4

  SetObject xsi
  .if [xsi].bReady == FALSE
    xor eax, eax
    ExitMethod
  .endif
  invoke IsIconic, [xsi].hWnd
  .if eax != FALSE
    xor eax, eax                                        ;Wait for the next message
    ExitMethod
  .endif
  invoke QueryPerformanceCounter, addr qNow
  fild qNow
  fild [xsi].qLast
  fsubp st(1), st(0)
  fild [xsi].qFrequency
  fdivp st(1), st(0)
  fstp r4Delta
  .if [xsi].bPaused == FALSE
    fld r4Delta
    fadd [xsi].r4Time
    fstp [xsi].r4Time
  .endif
  m2m DWORD ptr [xsi].qLast, DWORD ptr qNow, eax
  m2m DWORD ptr [xsi].qLast[4], DWORD ptr qNow[4], eax
  OCall xsi.Move, r4Delta
  OCall xsi.Frame
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.OnKeyDown
; Purpose:    Event procedure for WM_KEYDOWN: Esc = quit, F11 = full screen.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method D3D11App.OnKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  .if wParam == VK_ESCAPE
    invoke SendMessage, [xsi].hWnd, WM_CLOSE, 0, 0
  .elseif wParam == VK_F11
    OCall xsi.ToggleFullScreen
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.OnPaint
; Purpose:    Event procedure for WM_PAINT: draw a frame (needed while sizing).
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method D3D11App.OnPaint, uses xsi, wParam:WPARAM, lParam:LPARAM
  local PS:PAINTSTRUCT

  SetObject xsi
  invoke BeginPaint, [xsi].hWnd, addr PS
  invoke EndPaint, [xsi].hWnd, addr PS
  OCall xsi.Frame
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.OnSize
; Purpose:    Event procedure for WM_SIZE: resize the back buffer and tell the scene.
; Arguments:  Arg1: Resize type.
;             Arg2: New client width (low word) and height (high word).
; Return:     eax = Zero.

Method D3D11App.OnSize, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local dNewWidth:DWORD, dNewHeight:DWORD

  SetObject xsi
  ACall xsi.OnSize, wParam, lParam
  .if [xsi].bReady != FALSE && wParam != SIZE_MINIMIZED
    mov xax, lParam
    movzx ecx, ax
    shr eax, 16
    .if ecx != 0 && eax != 0
      mov dNewWidth, ecx
      mov dNewHeight, eax
      mov xbx, [xsi].pD3D
      OCall xbx::Direct3D11.Resize, dNewWidth, dNewHeight
      m2m [xsi].dWidth, [xbx].$Obj(Direct3D11).dWidth, eax
      m2m [xsi].dHeight, [xbx].$Obj(Direct3D11).dHeight, eax
      fild [xsi].dWidth
      fidiv [xsi].dHeight
      fstp [xsi].r4Aspect
      OCall xsi.ResizeScene
      OCall xsi.Frame
    .endif
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.Recreate
; Purpose:    (Re)create Direct3D and the scene with new settings.
; Arguments:  Arg1: -> D3D11_SETUP.
; Return:     eax = TRUE if succeeded. On failure the window is destroyed.

Method D3D11App.Recreate, uses xbx xsi, pSetup:PD3D11_SETUP
  SetObject xsi
  OCall xsi.OnDestroy, 0, 0                             ;Release the old scene and device
  mov xbx, $New(Direct3D11)
  mov [xsi].pD3D, xbx
  OCall xbx::Direct3D11.Init, xsi, [xsi].hWnd, pSetup
  .if FAILED(eax)
    invoke MessageBox, [xsi].hWnd, $OfsCStr("The Direct3D 11 device could not be created.", 13, 10, \
                       "One or more of the selected settings may be wrong."), \
                       offset szAppTitle, MB_OK or MB_ICONERROR
    invoke DestroyWindow, [xsi].hWnd
    xor eax, eax
    ExitMethod
  .endif

  ;Full screen choice of the setup: borderless window over the chosen monitor
  mov xax, [xbx].$Obj(Direct3D11).hMonitor
  .if xax != 0
    OCall xsi.SetFullScreen, TRUE, xax
  .elseif [xsi].bFullScreen != FALSE
    OCall xsi.SetFullScreen, FALSE, 0
  .endif
  OCall xbx::Direct3D11.Resize, 0, 0                   ;Back buffer = new client size

  OCall xsi.CreateScene
  .if eax == FALSE
    invoke DestroyWindow, [xsi].hWnd
    xor eax, eax
    ExitMethod
  .endif
  mov [xsi].bReady, TRUE
  m2m [xsi].dWidth, [xbx].$Obj(Direct3D11).dWidth, eax
  m2m [xsi].dHeight, [xbx].$Obj(Direct3D11).dHeight, eax
  fild [xsi].dWidth
  fidiv [xsi].dHeight
  fstp [xsi].r4Aspect
  OCall xsi.ResizeScene

  invoke QueryPerformanceCounter, addr [xsi].qLast
  m2m DWORD ptr [xsi].qFpsStart, DWORD ptr [xsi].qLast, eax
  m2m DWORD ptr [xsi].qFpsStart[4], DWORD ptr [xsi].qLast[4], eax
  mov eax, TRUE
MethodEnd


; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.ReleaseScene
; Purpose:    Release the scene resources. Redefined by the demo.
; Arguments:  None.
; Return:     Nothing.

Method D3D11App.ReleaseScene
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.Render
; Purpose:    Draw the scene. Redefined by the demo.
; Arguments:  None.
; Return:     Nothing.

Method D3D11App.Render
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.ResizeScene
; Purpose:    React to a new back buffer size (dWidth, dHeight, r4Aspect). Redefined by the demo.
; Arguments:  None.
; Return:     Nothing.

Method D3D11App.ResizeScene
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.OnSetCursor
; Purpose:    Event procedure for WM_SETCURSOR: no cursor in the client area while the mouse is
;             captured (CaptureMouse).
; Arguments:  Arg1: Window handle.
;             Arg2: Hit test code (low word), message (high word).
; Return:     eax = TRUE if the cursor was set.

Method D3D11App.OnSetCursor, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, lParam
  .if [xsi].bCaptured != FALSE && ax == HTCLIENT
    invoke SetCursor, NULL
    mov eax, TRUE
  .else
    invoke DefWindowProc, [xsi].hWnd, WM_SETCURSOR, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.OnSysChar
; Purpose:    Event procedure for WM_SYSCHAR: no beep for Alt+Enter.
; Arguments:  Arg1: Character code.
;             Arg2: Key data.
; Return:     eax = Zero if handled.

Method D3D11App.OnSysChar, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  .if wParam == VK_RETURN
    xor eax, eax
  .else
    invoke DefWindowProc, [xsi].hWnd, WM_SYSCHAR, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.OnSysKeyDown
; Purpose:    Event procedure for WM_SYSKEYDOWN: Alt+Enter = F11 (borderless full screen).
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero if handled.

Method D3D11App.OnSysKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, lParam
  .if wParam == VK_RETURN && (eax & BIT29)              ;Alt down
    .ifBitClr eax, BIT30                                ;Not a repetition
      OCall xsi.ToggleFullScreen
    .endif
    xor eax, eax
  .else
    invoke DefWindowProc, [xsi].hWnd, WM_SYSKEYDOWN, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.ShowFps
; Purpose:    Show the frame rate in the caption once per second.
; Arguments:  None.
; Return:     Nothing.

Method D3D11App.ShowFps, uses xsi
  local qNow:QWORD, qDelta:QWORD, dFps:DWORD, cTitle[256]:CHR

  SetObject xsi
  invoke QueryPerformanceCounter, addr qNow
  mov eax, DWORD ptr qNow
  mov edx, DWORD ptr qNow[4]
  sub eax, DWORD ptr [xsi].qFpsStart
  sbb edx, DWORD ptr [xsi].qFpsStart[4]
  mov DWORD ptr qDelta, eax
  mov DWORD ptr qDelta[4], edx
  ;Compare delta with the frequency (both are positive)
  .if edx < DWORD ptr [xsi].qFrequency[4]
    ExitMethod
  .elseif edx == DWORD ptr [xsi].qFrequency[4]
    .if eax < DWORD ptr [xsi].qFrequency
      ExitMethod
    .endif
  .endif
  ;fps = frames * frequency / delta
  fild [xsi].dFrames
  fild [xsi].qFrequency
  fmulp st(1), st(0)
  fild qDelta
  fdivp st(1), st(0)
  fistp dFps
  m2m [xsi].dFps, dFps, eax
  invoke wsprintf, addr cTitle, $OfsCStr("%s  -  %u x %u  -  %u fps"), offset szAppTitle, \
                   [xsi].dWidth, [xsi].dHeight, dFps
  invoke SetWindowText, [xsi].hWnd, addr cTitle
  m2m DWORD ptr [xsi].qFpsStart, DWORD ptr qNow, eax
  m2m DWORD ptr [xsi].qFpsStart[4], DWORD ptr qNow[4], eax
  mov [xsi].dFrames, 0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.Startup
; Purpose:    Register the window class of the demos.
; Arguments:  None.
; Return:     Nothing.

Method D3D11App.Startup
  local WC:WNDCLASSEX

  mov WC.cbSize, sizeof(WNDCLASSEX)
  mov WC.style, D3DAPP_CLSSTYLE
  m2m WC.lpfnWndProc, $MethodAddr(D3D11App.WndProc), xax
  m2z WC.cbClsExtra
  m2z WC.cbWndExtra
  m2m WC.hInstance, hInstance, xax
  m2z WC.hbrBackground
  c2m WC.lpszMenuName, $OfsCStr("MENU_APP"), xax
  c2m WC.lpszClassName, offset szD3D11AppClass, xax
  mov WC.hIcon, $invoke(LoadIcon, hInstance, $OfsCStr("ICON_APP"))
  mov WC.hCursor, $invoke(LoadCursor, 0, IDC_ARROW)
  m2z WC.hIconSm
  invoke RegisterClassEx, addr WC
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.SetFullScreen
; Purpose:    Switch between the window and a borderless window that covers a monitor. The
;             display mode is not changed.
; Arguments:  Arg1: TRUE = full screen, FALSE = back to the window.
;             Arg2: Monitor HANDLE or 0 for the monitor of the window.
; Return:     Nothing.

Method D3D11App.SetFullScreen, uses xbx xsi, bFull:DWORD, hMonitor:HMONITOR
  local Mi:MONITORINFO, sdWidth:SDWORD, sdHeight:SDWORD

  SetObject xsi
  mov xbx, [xsi].hWnd
  .if bFull != FALSE
    .if [xsi].bFullScreen == FALSE
      ;Remember the window, then remove frame and menu
      mov DWORD ptr [xsi].SavedPlacement, sizeof WINDOWPLACEMENT  ;length
      invoke GetWindowPlacement, xbx, addr [xsi].SavedPlacement
      invoke GetWindowLongPtr, xbx, GWL_STYLE
      mov [xsi].xSavedStyle, xax
      invoke GetMenu, xbx
      mov [xsi].hSavedMenu, xax
    .endif
    .if hMonitor == 0
      mov hMonitor, $invoke(MonitorFromWindow, xbx, MONITOR_DEFAULTTONEAREST)
    .endif
    mov Mi.cbSize, sizeof MONITORINFO
    invoke GetMonitorInfo, hMonitor, addr Mi
    mov eax, Mi.rcMonitor.right
    sub eax, Mi.rcMonitor.left
    mov sdWidth, eax
    mov eax, Mi.rcMonitor.bottom
    sub eax, Mi.rcMonitor.top
    mov sdHeight, eax
    mov [xsi].bFullScreen, TRUE
    invoke SetMenu, xbx, NULL
    mov eax, DWORD ptr [xsi].xSavedStyle                ;Upper half of xax = 0
    and eax, not WS_OVERLAPPEDWINDOW
    or eax, WS_POPUP
    invoke SetWindowLongPtr, xbx, GWL_STYLE, xax
    invoke SetWindowPos, xbx, HWND_TOP, Mi.rcMonitor.left, Mi.rcMonitor.top, sdWidth, sdHeight, \
                         SWP_FRAMECHANGED or SWP_NOOWNERZORDER
  .elseif [xsi].bFullScreen != FALSE
    mov [xsi].bFullScreen, FALSE
    invoke SetWindowLongPtr, xbx, GWL_STYLE, [xsi].xSavedStyle
    invoke SetMenu, xbx, [xsi].hSavedMenu
    invoke SetWindowPlacement, xbx, addr [xsi].SavedPlacement
    invoke SetWindowPos, xbx, NULL, 0, 0, 0, 0, SWP_NOMOVE or SWP_NOSIZE or SWP_NOZORDER or \
                         SWP_NOOWNERZORDER or SWP_FRAMECHANGED
  .endif
  mov eax, MF_BYCOMMAND or MF_UNCHECKED
  .if [xsi].bFullScreen != FALSE
    mov eax, MF_BYCOMMAND or MF_CHECKED
  .endif
  ifdef IDM_FULL_SCREEN
    .if [xsi].hSavedMenu != 0
      invoke CheckMenuItem, [xsi].hSavedMenu, IDM_FULL_SCREEN, eax
    .endif
  endif
  ;The clip rectangle of the cursor follows the new client area
  .if [xsi].bCaptured != FALSE
    mov [xsi].bCaptured, FALSE
    OCall xsi.CaptureMouse, TRUE
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11App.ToggleFullScreen
; Purpose:    F11, Alt+Enter: switch between the window and a borderless window that covers the
;             monitor of the window.
; Arguments:  None.
; Return:     Nothing.

Method D3D11App.ToggleFullScreen, uses xsi
  SetObject xsi
  xor eax, eax
  .if [xsi].bFullScreen == FALSE
    inc eax
  .endif
  OCall xsi.SetFullScreen, eax, 0
MethodEnd
