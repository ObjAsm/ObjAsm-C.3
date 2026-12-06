; ==================================================================================================
; Title:      RibbonApp_Main.inc
; Author:     G. Friedrich
; Version:    See RibbonApp.asm
; Purpose:    ObjAsm Ribbon Application.
; ==================================================================================================


CLSSTYLE equ CS_BYTEALIGNWINDOW or CS_BYTEALIGNCLIENT or CS_VREDRAW or CS_HREDRAW

CStr szRibbonApp, "OAC_RibbonApp"

Object Application, ApplicationID, SdiApp
  RedefineMethod    Init
  RedefineMethod    Done
  StaticMethod      Startup

  VirtualEvent      OnCommand,          WM_COMMAND
  VirtualEvent      OnClose,            WM_CLOSE
  VirtualEvent      OnDestroy,          WM_DESTROY
  VirtualEvent      OnPaint,            WM_PAINT
  VirtualEvent      OnQueryEndSession,  WM_QUERYENDSESSION

  DefineVariable    pUIApplication,       $ObjPtr(UIApplication)

ObjectEnd


; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.Done
; Purpose:    Finalizes the application object.
; Arguments:  None.
; Return:     Nothing.

Method Application.Done, uses xsi
  SetObject xsi
  .if [xsi].pUIApplication != NULL                      ;Normally already released in OnDestroy
    OCall [xsi].pUIApplication::UIApplication.Release
    m2z [xsi].pUIApplication
  .endif
  ACall xsi.Done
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
  mov dWndWidth, 900                                    ;Default creation width
  mov dWndHeight, 600                                   ;Default creation height

  mov dWndPosX, $32($invoke(CenterForm, dWndWidth,  $32($invoke(GetSystemMetrics, SM_CXSCREEN))))
  mov dWndPosY, $32($invoke(CenterForm, dWndHeight, $32($invoke(GetSystemMetrics, SM_CYSCREEN))))

  invoke CreateWindowEx, WS_EX_LEFT or WS_EX_APPWINDOW, \
                         offset szRibbonApp, offset szAppTitle, WS_OVERLAPPEDWINDOW, \
                         dWndPosX, dWndPosY, dWndWidth, dWndHeight, NULL, NULL, hInstance, pSelf

  mov [xsi].pUIApplication, $New(UIApplication)
  OCall xax::UIApplication.Init, xsi, [xsi].hWnd, $OfsCStrW("APPLICATION_RIBBON")
  .if FAILED(eax)
    ;Without the ribbon, the application has no commands => inform and quit
    invoke MessageBox, [xsi].hWnd, $OfsCStr("The ribbon could not be loaded."), \
                       offset szAppTitle, MB_OK or MB_ICONERROR
    .if [xsi].hWnd != 0
      invoke DestroyWindow, [xsi].hWnd                  ;OnDestroy releases the UIApplication,
    .else                                               ;  WM_NCDESTROY ends the message loop
      OCall [xsi].pUIApplication::UIApplication.Release
      m2z [xsi].pUIApplication
      invoke PostQuitMessage, 0
    .endif
  .else
    invoke ShowWindow, [xsi].hWnd, SW_SHOWNORMAL        ;Show the window
    invoke UpdateWindow, [xsi].hWnd                     ;Update if necessary
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnCommand
; Purpose:    Event procedure for WM_COMMAND message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnCommand, uses xsi, wParam:WPARAM, lParam:LPARAM
  local cBuffer[MAX_PATH]:CHR, Dlg:$Obj(DialogAbout)

  SetObject xsi
  mov xax, wParam
  .if ax == IDM_EXIT
    invoke SendMessage, [xsi].hWnd, WM_SYSCOMMAND, SC_CLOSE, NULL
    xor eax, eax

  .elseif ax == IDM_ABOUT
    New Dlg::DialogAbout
    invoke LoadIcon, hInstance, $OfsCStr("ICON_APP")    ;Shared icon, must not be destroyed
    OCall Dlg::DialogAbout.Init, xsi, [xsi].hWnd, xax, offset szAboutText
    OCall Dlg::DialogAbout.Show
    OCall Dlg::DialogAbout.Done
    xor eax, eax

  .elseif ax == IDM_HELP
    invoke ExpandEnvironmentStrings, $OfsCStr("%OBJASM_PATH%\Help\ObjAsm_Reference_Volume-I.pdf"), \
                                     addr cBuffer, lengthof(cBuffer)
    invoke PdfView, [xsi].hWnd, addr cBuffer, NULL
    xor eax, eax

  .elseif ax == IDM_HOME
    invoke ShellExecute, [xsi].hWnd, $OfsCStr("open"), $OfsCStr("http://objasm.x10host.com"), \
                         NULL, NULL, SW_SHOWNORMAL
    xor eax, eax

  .else
    invoke DefWindowProc, [xsi].hWnd, WM_COMMAND, wParam, lParam
  .endif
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
    invoke DefWindowProc, [xsi].hWnd, WM_CLOSE, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnDestroy
; Purpose:    Event procedure for WM_DESTROY message.
;             The ribbon framework must be destroyed while the host window still exists.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method Application.OnDestroy, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  .if [xsi].pUIApplication != NULL
    OCall [xsi].pUIApplication::UIApplication.Release   ;Destroys the ribbon and the UIApplication
    m2z [xsi].pUIApplication
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnPaint
; Purpose:    Event procedure for WM_PAINT message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnPaint, uses xsi, wParam:WPARAM, lParam:LPARAM
  local PS:PAINTSTRUCT, hDC:HDC, Rct:RECT

  SetObject xsi
  mov hDC, $invoke(BeginPaint, [xsi].hWnd, addr PS)

  invoke GetClientRect, [xsi].hWnd, addr Rct
  mov xax, [xsi].pUIApplication
  .if xax != NULL                                       ;Skip the area covered by the ribbon
    m2m Rct.top, [xax].$Obj(UIApplication).dRibbonHeight, edx
  .endif
  invoke DrawEdge, hDC, addr Rct, EDGE_SUNKEN, BF_RECT

  invoke EndPaint, [xsi].hWnd, addr PS
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnQueryEndSession
; Purpose:    Event procedure for WM_QUERYENDSESSION message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = TRUE to allow the session to end, FALSE to block it.

Method Application.OnQueryEndSession, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  invoke MessageBox, [xsi].hWnd, $OfsCStr("Are you sure ?"), $OfsCStr("Application exit"), \
                     MB_YESNO or MB_ICONQUESTION
  .if eax == IDNO
    xor eax, eax                                        ;FALSE = block the session end
  .else
    mov eax, TRUE                                       ;TRUE = allow the session end
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Startup
; Purpose:    Register the Application window class with the operating system.
; Arguments:  None.
; Return:     Nothing.

Method Application.Startup
  local WC:WNDCLASSEX, hBmp:HBITMAP

  mov WC.cbSize, sizeof(WNDCLASSEX)
  mov WC.style, CLSSTYLE
  m2m WC.lpfnWndProc, $MethodAddr(Application.WndProc), xax
  m2z WC.cbClsExtra
  m2z WC.cbWndExtra
  m2m WC.hInstance, hInstance, xax
  mov hBmp, $invoke(LoadBitmap, hInstance, $OfsCStr("BMP_BACKGROUND"))
  mov WC.hbrBackground, $invoke(CreatePatternBrush, hBmp)
  invoke DeleteObject, hBmp                             ;The brush keeps its own copy
  m2z WC.lpszMenuName
  c2m WC.lpszClassName, offset szRibbonApp, xax
  mov WC.hIcon, $invoke(LoadIcon, hInstance, $OfsCStr("ICON_APP"))
  mov WC.hCursor, $invoke(LoadCursor, 0, IDC_ARROW)
  m2z WC.hIconSm

  invoke RegisterClassEx, addr WC
MethodEnd
