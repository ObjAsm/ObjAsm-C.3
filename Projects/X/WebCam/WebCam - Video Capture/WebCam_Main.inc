; ==================================================================================================
; Title:      WebCam_Main.inc
; Author:     G. Friedrich
; Version:    See WebCam.asm
; Purpose:    ObjAsm WebCam Application.
; ==================================================================================================


CLSSTYLE equ CS_BYTEALIGNWINDOW or CS_BYTEALIGNCLIENT or CS_VREDRAW or CS_HREDRAW;or CS_DROPSHADOW

CStr szAppClassName, "OAC_WebCamApp"                    ;Creates szAppClassName string in .const

TARGET_SIZE_X   equ   320
TARGET_SIZE_Y   equ   240


Object Application, ApplicationID, SdiApp               ;Single Document Interface App.
  RedefineMethod    Init                                ;Init method redefinition
  StaticMethod      Startup
  VirtualMethod     Connect
  VirtualMethod     FixDriver
  VirtualMethod     FitToCamera

  VirtualEvent      OnCommand,  WM_COMMAND
  VirtualEvent      OnCreate,   WM_CREATE
  VirtualEvent      OnClose,    WM_CLOSE
;  VirtualEvent      OnPaint,    WM_PAINT

  DefineVariable    hWebCamWnd,     HWND,   0
  DefineVariable    dCaptureIndex,  DWORD,  0

ObjectEnd                                               ;Ends object definition


.data
pCalloc   POINTER   NULL                              ;-> msvcrt.calloc, used by ZeroAlloc

.code
; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.Init
; Purpose:    Initialize the SDI application object.
; Arguments:  None.
; Return:     Nothing.

Method Application.Init, uses xsi
  local dWndPosX:DWORD, dWndPosY:DWORD

  SetObject xsi
  ACall xsi.Init
  invoke CenterForm, TARGET_SIZE_X, $32($invoke(GetSystemMetrics, SM_CXSCREEN))
  mov dWndPosX, eax
  invoke CenterForm, TARGET_SIZE_Y, $32($invoke(GetSystemMetrics, SM_CYSCREEN))
  mov dWndPosY, eax

  invoke CreateWindowEx, WS_EX_LEFT or WS_EX_APPWINDOW, \
                         offset szAppClassName, offset szAppTitle, \
                         WS_OVERLAPPED or WS_MINIMIZEBOX or WS_SYSMENU, \
                         dWndPosX, dWndPosY, TARGET_SIZE_X, TARGET_SIZE_Y, \
                         NULL, NULL, hInstance, pSelf

  invoke SetClientSize, [xsi].hWnd, TARGET_SIZE_X, TARGET_SIZE_Y

  invoke ShowWindow, [xsi].hWnd, SW_SHOWNORMAL          ;Show the window
  invoke UpdateWindow, [xsi].hWnd                       ;Update if necessary

  OCall xsi.FixDriver

  ; Connect when the window is visible: the driver may show its camera selection dialog.
  invoke PostMessage, [xsi].hWnd, WM_COMMAND, IDM_WEBCAM_CONNECT, 0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Procedure:  ZeroAlloc
; Purpose:    Replacement for msvcrt.malloc that returns zeroed memory (C calling convention).
; Arguments:  Arg1: Memory size in BYTEs.
; Return:     xax -> Memory block or NULL.

align 16
ZeroAlloc label near
if TARGET_BITNESS eq 64
  mov rdx, rcx
  mov ecx, 1
  jmp pCalloc                                           ;calloc(1, Size)
else
  push DWORD ptr [esp + 4]
  push 1
  call pCalloc                                          ;calloc(1, Size)
  add esp, 8
  ret
endif

; --------------------------------------------------------------------------------------------------
; Method:     Application.FixDriver
; Purpose:    Load the VfW driver and redirect its malloc import to ZeroAlloc.
; Arguments:  None.
; Return:     Nothing.
; Note:       Workaround for a bug in vfwwdm32.dll (10.0.19041.1). The driver object contains a flag
;             that is tested but never initialized. If the memory returned by malloc is not zero at
;             this place, the driver does not show its camera selection dialog and
;             WM_CAP_DRIVER_CONNECT fails immediately.
;             Only the import table of the DLL in this process is changed. The DLL remains loaded,
;             so that the change is kept when the capture window disconnects.

Method Application.FixDriver, uses xbx xdi xsi
  local pMalloc:POINTER, dProtect:DWORD

  invoke LoadLibrary, $OfsCStr("vfwwdm32.dll")
  .if xax != 0
    mov xbx, xax
    invoke GetModuleHandle, $OfsCStr("msvcrt.dll")      ;Loaded by vfwwdm32.dll
    .if xax != 0
      mov xsi, xax
      mov pMalloc, $invoke(GetProcAddress, xsi, $OfsCStrA("malloc"))
      mov pCalloc, $invoke(GetProcAddress, xsi, $OfsCStrA("calloc"))
      .if pMalloc != NULL && pCalloc != NULL
        mov eax, [xbx + 3Ch]                            ;IMAGE_DOS_HEADER.e_lfanew
        if TARGET_BITNESS eq 64
          mov edi, [xbx + xax + 90h]                    ;RVA of the import directory (PE32+)
        else
          mov edi, [xbx + xax + 80h]                    ;RVA of the import directory (PE32)
        endif
        .if edi != 0
          add xdi, xbx
          .while DWORD ptr [xdi + 16] != 0              ;IMAGE_IMPORT_DESCRIPTOR.FirstThunk
            mov esi, [xdi + 16]
            add xsi, xbx
            .while POINTER ptr [xsi] != NULL
              mov xax, [xsi]
              .if xax == pMalloc
                invoke VirtualProtect, xsi, sizeof(POINTER), PAGE_READWRITE, addr dProtect
                .if eax != FALSE
                  lea xax, ZeroAlloc
                  mov [xsi], xax
                  invoke VirtualProtect, xsi, sizeof(POINTER), dProtect, addr dProtect
                .endif
              .endif
              add xsi, sizeof(POINTER)
            .endw
            add xdi, 20                                 ;sizeof(IMAGE_IMPORT_DESCRIPTOR)
          .endw
        .endif
      .endif
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Connect
; Purpose:    Connect the capture window to a camera and start the preview.
; Arguments:  None.
; Return:     eax = TRUE if connected, otherwise FALSE.
; Note:       If more than one camera is installed, the VfW driver (vfwwdm32.dll) shows a dialog to
;             choose one. Nothing is preselected. Connecting fails if no camera is chosen. The driver
;             stores the choice in HKLM, where a standard user can not write, and asks again when the
;             application is restarted.

Method Application.Connect, uses xsi
  SetObject xsi
  .if [xsi].hWebCamWnd == 0
    invoke MessageBox, [xsi].hWnd, $OfsCStr("The capture window could not be created."), \
                       offset szAppTitle, MB_ICONEXCLAMATION or MB_OK
    xor eax, eax
    ExitMethod
  .endif

  .repeat
    invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_DRIVER_CONNECT, [xsi].dCaptureIndex, 0
    .if eax != FALSE
      invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_SET_SCALE, TRUE, 0
      invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_SET_PREVIEWRATE, 66, 0
      invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_SET_PREVIEW, TRUE, 0
      OCall xsi.FitToCamera
      mov eax, TRUE
      ExitMethod
    .endif
    invoke MessageBox, [xsi].hWnd, \
                       $OfsCStr("No camera connected.", 13, 10, 13, 10, \
                                "If a list of cameras is shown, select one before pressing OK.", \
                                13, 10, \
                                "Check also that the camera is not used by another application."), \
                       offset szAppTitle, MB_ICONEXCLAMATION or MB_RETRYCANCEL
  .until eax != IDRETRY
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.FitToCamera
; Purpose:    Scale the main window to the resolution of the connected camera.
; Arguments:  None.
; Return:     Nothing.
; Note:       If the picture does not fit in the work area of the monitor, it is reduced keeping its
;             aspect ratio. The center of the window is kept if possible.

Method Application.FitToCamera, uses xbx xdi xsi
  local CapStatus:CAPSTATUS, MonInfo:MONITORINFO, WndRect:RECT, CltRect:RECT
  local dMaxX:SDWORD, dMaxY:SDWORD, dCenterX:SDWORD, dCenterY:SDWORD, dBorderX:DWORD, dBorderY:DWORD

  SetObject xsi
  mov CapStatus.uiImageWidth, 0
  mov CapStatus.uiImageHeight, 0
  invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_GET_STATUS, sizeof CapStatus, addr CapStatus
  ExitMethod .if eax == FALSE || CapStatus.uiImageWidth == 0 || CapStatus.uiImageHeight == 0

  mov MonInfo.cbSize, sizeof MonInfo
  invoke MonitorFromWindow, [xsi].hWnd, MONITOR_DEFAULTTONEAREST
  mov xcx, xax
  invoke GetMonitorInfo, xcx, addr MonInfo
  ExitMethod .if eax == FALSE
  invoke GetWindowRect, [xsi].hWnd, addr WndRect
  invoke GetClientRect, [xsi].hWnd, addr CltRect

  ; Border of the capture window (WS_BORDER)
  invoke GetSystemMetrics, SM_CXBORDER
  add eax, eax
  mov dBorderX, eax
  invoke GetSystemMetrics, SM_CYBORDER
  add eax, eax
  mov dBorderY, eax

  ; Maximal picture size = work area - frame, caption and menu - border
  mov eax, MonInfo.rcWork.right
  sub eax, MonInfo.rcWork.left
  sub eax, WndRect.right
  add eax, WndRect.left
  add eax, CltRect.right
  sub eax, dBorderX
  mov dMaxX, eax
  mov eax, MonInfo.rcWork.bottom
  sub eax, MonInfo.rcWork.top
  sub eax, WndRect.bottom
  add eax, WndRect.top
  add eax, CltRect.bottom
  sub eax, dBorderY
  mov dMaxY, eax

  mov eax, WndRect.left
  add eax, WndRect.right
  sar eax, 1
  mov dCenterX, eax
  mov eax, WndRect.top
  add eax, WndRect.bottom
  sar eax, 1
  mov dCenterY, eax

  ; ebx = picture width, edi = picture height
  mov ebx, CapStatus.uiImageWidth
  mov edi, CapStatus.uiImageHeight
  .if SDWORD ptr ebx > dMaxX
    mov edi, $32($invoke(MulDiv, edi, dMaxX, ebx))
    mov ebx, dMaxX
  .endif
  .if SDWORD ptr edi > dMaxY
    mov ebx, $32($invoke(MulDiv, ebx, dMaxY, edi))
    mov edi, dMaxY
  .endif

  add ebx, dBorderX
  add edi, dBorderY
  invoke SetWindowPos, [xsi].hWebCamWnd, 0, 0, 0, ebx, edi, SWP_NOZORDER or SWP_NOACTIVATE
  invoke SetClientSize, [xsi].hWnd, ebx, edi

  ; Keep the center, but do not leave the work area
  invoke GetWindowRect, [xsi].hWnd, addr WndRect
  mov ebx, WndRect.right
  sub ebx, WndRect.left                                 ;ebx = window width
  mov edi, WndRect.bottom
  sub edi, WndRect.top                                  ;edi = window height

  mov eax, ebx
  shr eax, 1
  mov ecx, dCenterX
  sub ecx, eax
  mov eax, MonInfo.rcWork.right
  sub eax, ebx
  cmp ecx, eax
  cmovg ecx, eax
  cmp ecx, MonInfo.rcWork.left
  cmovl ecx, MonInfo.rcWork.left
  mov dCenterX, ecx                                     ;New left position

  mov eax, edi
  shr eax, 1
  mov ecx, dCenterY
  sub ecx, eax
  mov eax, MonInfo.rcWork.bottom
  sub eax, edi
  cmp ecx, eax
  cmovg ecx, eax
  cmp ecx, MonInfo.rcWork.top
  cmovl ecx, MonInfo.rcWork.top
  mov dCenterY, ecx                                     ;New top position

  invoke SetWindowPos, [xsi].hWnd, 0, dCenterX, dCenterY, 0, 0, \
                       SWP_NOSIZE or SWP_NOZORDER or SWP_NOACTIVATE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnCommand
; Purpose:    Event procedure for WM_COMMAND message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnCommand, uses xsi, wParam:WPARAM, lParam:LPARAM
  local cBuffer[MAX_PATH]:CHR, Dlg:$Obj(DialogAbout)
  local CapDrvCaps:CAPDRIVERCAPS, CaptureParms:CAPTUREPARMS, hIcon:HICON

  SetObject xsi
  mov xax, wParam
  .if ax == IDM_FILE_EXIT
    invoke SendMessage, [xsi].hWnd, WM_SYSCOMMAND, SC_CLOSE, NULL
    xor eax, eax

  .elseif ax == IDM_WEBCAM_CONNECT
    ; Connect the webcam
    OCall xsi.Connect
    xor eax, eax

  .elseif ax == IDM_WEBCAM_DISCONNECT
    ; Disconnect the webcam
    invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_DRIVER_DISCONNECT, 0, 0

  .elseif ax == IDM_WEBCAM_CAPTURE_BMP
    ; Copy the current webcam frame to a DIB file named "CapturedImage.bmp".
    invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_FILE_SAVEDIB, 0, $OfsCStr("CapturedImage.bmp")

  .elseif ax == IDM_WEBCAM_CAPTURE_AVI
    ; Tell our capture window what AVI filename we want our stream saved as.
    invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_FILE_SET_CAPTURE_FILE, 0, $OfsCStr("WebCamVideo.avi")
    ; Retrieve the current settings of the streaming webcam capture parameters.
    invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_GET_SEQUENCE_SETUP, sizeof CaptureParms, addr CaptureParms
    ; Setting fCaptureAudio to FALSE turns audio off and makes a smaller file.
    ; But I wanted to save audio as well as video so I set fCaptureAudio to TRUE.
    mov CaptureParms.fCaptureAudio, TRUE
    ; Set fLimitEnabled to TRUE then place 10 into wTimeLimit for a 10 second recording.
    ; If you panic and decide you want to abort recording press your keyboard [Esc] key.
    mov CaptureParms.fLimitEnabled, TRUE
    mov CaptureParms.wTimeLimit, 10
    ; Set the modified webcam capture parameters we will use for our streaming capture.
    invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_SET_SEQUENCE_SETUP, sizeof CaptureParms, addr CaptureParms
    ; Begin streaming our video and audio capture to the pre-set AVI filename.
    invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_SEQUENCE, 0, 0

  .elseif ax == IDM_WEBCAM_DLG_FORMAT
    ; Open up the webcam video format settings dialog.
    invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_DRIVER_GET_CAPS, sizeof CapDrvCaps, addr CapDrvCaps
    .if eax != FALSE && CapDrvCaps.fHasDlgVideoFormat != FALSE
      invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_DLG_VIDEOFORMAT, 0, 0
      OCall xsi.FitToCamera
    .endif

  .elseif ax == IDM_WEBCAM_DLG_SOURCE
    ; Open up the webcam video source settings dialog.
    invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_DRIVER_GET_CAPS, sizeof CapDrvCaps, addr CapDrvCaps
    .if eax != FALSE && CapDrvCaps.fHasDlgVideoSource != FALSE
      invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_DLG_VIDEOSOURCE, 0, 0
      OCall xsi.FitToCamera
    .endif


  .elseif ax == IDM_HELP_HELP
    invoke ExpandEnvironmentStrings, $OfsCStr("%OBJASM_PATH%\Help\ObjAsm_Reference_Volume-I.pdf"), \
                                     addr cBuffer, lengthof(cBuffer)
    invoke PdfView, [xsi].hWnd, addr cBuffer, $OfsCStr("Introduction")
    xor eax, eax

  .elseif ax == IDM_HELP_ABOUT
    New Dlg::DialogAbout
    mov hIcon, $invoke(LoadIcon, hInstance, offset szIcoName)
    OCall Dlg::DialogAbout.Init, xsi, [xsi].hWnd, hIcon, offset szAboutText
    OCall Dlg::DialogAbout.Show
    OCall Dlg::DialogAbout.Done
    invoke DestroyIcon, hIcon
    xor eax, eax

  .else
    invoke DefWindowProc, [xsi].hWnd, WM_COMMAND, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnCreate
; Purpose:    Event procedure for WM_CREATE message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnCreate, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi

  invoke capCreateCaptureWindow, $OfsCStr("WebCamOut"), WS_VISIBLE or WS_CHILD or WS_BORDER,
                                 0, 0, TARGET_SIZE_X, TARGET_SIZE_Y,
                                 [xsi].hWnd, 0
  mov [xsi].hWebCamWnd, xax
  xor eax, eax                                          ;Continue with the window creation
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
    .if [xsi].hWebCamWnd != 0
      invoke SendMessage, [xsi].hWebCamWnd, WM_CAP_DRIVER_DISCONNECT, 0, 0
    .endif
    invoke DefWindowProc, [xsi].hWnd, WM_CLOSE, wParam, lParam
  .endif
MethodEnd

;; --------------------------------------------------------------------------------------------------
;; Method:     Application.OnPaint
;; Purpose:    Event procedure for WM_PAINT message.
;; Arguments:  Arg1: First message parameter.
;;             Arg2: Second message parameter.
;; Return:     eax = Zero if handled.
;
;Method Application.OnPaint, uses xsi, wParam:WPARAM, lParam:LPARAM
;  local PS:PAINTSTRUCT, hDC:HDC, Rct:RECT
;
;  SetObject xsi
;  mov hDC, $invoke(BeginPaint, [xsi].hWnd, addr PS)
;
;  invoke GetClientRect, [xsi].hWnd, addr Rct
;  invoke DrawEdge, hDC, addr Rct, EDGE_SUNKEN, BF_RECT
;
;  invoke EndPaint, [xsi].hWnd, addr PS
;  mov eax, TRUE
;MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Startup
; Purpose:    Register the Application window class with the operating system.
; Arguments:  None.
; Return:     Nothing.

Method Application.Startup
  local WC:WNDCLASSEX

  mov WC.cbSize, sizeof(WNDCLASSEX)
  mov WC.style, CLSSTYLE
  m2m WC.lpfnWndProc, $MethodAddr(Application.WndProc), xax
  m2z WC.cbClsExtra
  m2z WC.cbWndExtra
  m2m WC.hInstance, hInstance, xax
  invoke LoadBitmap, hInstance, $OfsCStr("BMP_BACKGROUND")
  mov WC.hbrBackground, $invoke(CreatePatternBrush, xax)
  c2m WC.lpszMenuName, $OfsCStr("MENU_APP"), xax
  c2m WC.lpszClassName, offset szAppClassName, xax
  mov WC.hIcon, $invoke(LoadIcon, hInstance, offset szIcoName)
  mov WC.hCursor, $invoke(LoadCursor, 0, IDC_ARROW)
  m2z WC.hIconSm

  invoke RegisterClassEx, addr WC
MethodEnd
