; ==================================================================================================
; Title:      WebCamDS_Main.inc
; Author:     G. Friedrich
; Version:    See WebCamDS.asm
; Purpose:    ObjAsm WebCam Application using DirectShow.
; ==================================================================================================


CLSSTYLE equ CS_BYTEALIGNCLIENT or CS_VREDRAW or CS_HREDRAW

CStr szAppClassName, "OAC_WebCamDSApp"                  ;Creates szAppClassName string in .const

TARGET_SIZE_X   equ   640
TARGET_SIZE_Y   equ   480


Object Application, ApplicationID, SdiApp               ;Single Document Interface App.
  RedefineMethod    Init                                ;Init method redefinition
  RedefineMethod    Done
  RedefineMethod    OnSize,           WPARAM, LPARAM
  StaticMethod      Startup

  VirtualMethod     FitToCamera
  VirtualMethod     MakeFileName,     PSTRINGW, PSTRINGW, PSTRINGW
  VirtualMethod     SetFormat,        DWORD
  VirtualMethod     ShowError,        PSTRING, DWORD    ;-> Text, HRESULT
  VirtualMethod     ToggleRecording
  VirtualMethod     UpdateTitle

  VirtualEvent      OnClose,          WM_CLOSE
  VirtualEvent      OnCommand,        WM_COMMAND
  VirtualEvent      OnDestroy,        WM_DESTROY
  VirtualEvent      OnDisplayChange,  WM_DISPLAYCHANGE
  VirtualEvent      OnEraseBkgnd,     WM_ERASEBKGND
  VirtualEvent      OnGraphNotify,    WM_GRAPHNOTIFY
  VirtualEvent      OnInitMenuPopup,  WM_INITMENUPOPUP
  VirtualEvent      OnPaint,          WM_PAINT

  DefineVariable    pCamera,          POINTER,  NULL    ;-> Camera object
ObjectEnd                                               ;Ends object definition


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

  mov [xsi].pCamera, $New(Camera)
  invoke CreateWindowEx, WS_EX_LEFT or WS_EX_APPWINDOW, \
                         offset szAppClassName, offset szAppTitle, \
                         WS_OVERLAPPEDWINDOW, \
                         dWndPosX, dWndPosY, TARGET_SIZE_X, TARGET_SIZE_Y, \
                         NULL, NULL, hInstance, pSelf
  .if xax != 0
    OCall [xsi].pCamera::Camera.Init, xsi, [xsi].hWnd
    invoke SetClientSize, [xsi].hWnd, TARGET_SIZE_X, TARGET_SIZE_Y
    invoke ShowWindow, [xsi].hWnd, SW_SHOWNORMAL        ;Show the window
    invoke UpdateWindow, [xsi].hWnd                     ;Update if necessary

    OCall [xsi].pCamera::Camera.Refresh                 ;Connect the first camera
    mov xcx, [xsi].pCamera
    .if [xcx].$Obj(Camera).dCameraCount != 0
      invoke PostMessage, [xsi].hWnd, WM_COMMAND, IDM_CAMERA_FIRST, 0
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Done
; Purpose:    Finalize the SDI application object.
; Arguments:  None.
; Return:     Nothing.

Method Application.Done, uses xsi
  SetObject xsi
  .if [xsi].pCamera != NULL
    Destroy [xsi].pCamera
    mov [xsi].pCamera, NULL
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ShowError
; Purpose:    Show an error message.
; Arguments:  Arg1: -> Text.
;             Arg2: HRESULT.
; Return:     Nothing.

Method Application.ShowError, uses xsi, pText:PSTRING, dResult:DWORD
  local cBuffer[512]:CHR, cReason[256]:CHRW

  SetObject xsi
  mov cReason[0], 0
  invoke AMGetErrorTextW, dResult, addr cReason, lengthof(cReason)
  invoke wsprintf, addr cBuffer, $OfsCStr("%s", 13, 10, 13, 10, "%s", 13, 10, "(%08X)"), \
                   pText, addr cReason, dResult
  invoke MessageBox, [xsi].hWnd, addr cBuffer, offset szAppTitle, MB_ICONEXCLAMATION or MB_OK
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.UpdateTitle
; Purpose:    Show the camera, its resolution and the recording state in the window title.
; Arguments:  None.
; Return:     Nothing.

Method Application.UpdateTitle, uses xdi xsi
  local cBuffer[256]:CHR, pState:PSTRING

  SetObject xsi
  mov xdi, [xsi].pCamera
  .if [xdi].$Obj(Camera).pWindowless == NULL
    invoke SetWindowText, [xsi].hWnd, offset szAppTitle
  .else
    c2m pState, $OfsCStr(" "), xax
    .if [xdi].$Obj(Camera).pMux != NULL
      .if [xdi].$Obj(Camera).dSoundActive != FALSE
        c2m pState, $OfsCStr(" - Recording with sound"), xax
      .else
        c2m pState, $OfsCStr(" - Recording without sound"), xax
      .endif
    .endif
    invoke wsprintf, addr cBuffer, $OfsCStr("%s - %s - %u x %u%s"), offset szAppTitle, \
                     addr [xdi].$Obj(Camera).cName, [xdi].$Obj(Camera).dWidth, \
                     [xdi].$Obj(Camera).dHeight, pState
    invoke SetWindowText, [xsi].hWnd, addr cBuffer
  .endif
  invoke InvalidateRect, [xsi].hWnd, NULL, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.MakeFileName
; Purpose:    Create a file name in the folder of the application using the current time.
; Arguments:  Arg1: -> Destination buffer (MAX_PATH characters).
;             Arg2: -> Prefix.
;             Arg3: -> Extension.
; Return:     Nothing.

Method Application.MakeFileName, uses xbx xdi, pBuffer:PSTRINGW, pPrefix:PSTRINGW, pExtension:PSTRINGW
  local Time:SYSTEMTIME, dYear:DWORD, dMonth:DWORD, dDay:DWORD, dHour:DWORD, dMinute:DWORD, dSecond:DWORD

  invoke GetModuleFileNameW, 0, pBuffer, MAX_PATH - 40  ;Reserve room for the name
  mov xdi, pBuffer
  lea xbx, [xdi + sizeof(CHRW)*xax]
  .while xbx > xdi && CHRW ptr [xbx - sizeof(CHRW)] != "\"
    sub xbx, sizeof(CHRW)
  .endw
  invoke GetLocalTime, addr Time
  for Field, <Year, Month, Day, Hour, Minute, Second>
    movzx eax, Time.w&Field
    mov d&Field, eax
  endm
  invoke wsprintfW, xbx, $OfsCStrW("%s_%04u%02u%02u_%02u%02u%02u.%s"), pPrefix, \
                    dYear, dMonth, dDay, dHour, dMinute, dSecond, pExtension
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.FitToCamera
; Purpose:    Scale the main window to the resolution of the connected camera.
; Arguments:  None.
; Return:     Nothing.
; Note:       If the picture does not fit in the work area of the monitor, it is reduced keeping its
;             aspect ratio. The center of the window is kept if possible.

Method Application.FitToCamera, uses xbx xdi xsi
  local MonInfo:MONITORINFO, WndRect:RECT, CltRect:RECT
  local dMaxX:SDWORD, dMaxY:SDWORD, dCenterX:SDWORD, dCenterY:SDWORD

  SetObject xsi
  mov xdi, [xsi].pCamera
  ExitMethod .if [xdi].$Obj(Camera).dWidth == 0 || [xdi].$Obj(Camera).dHeight == 0
  invoke IsZoomed, [xsi].hWnd
  ExitMethod .if eax == TRUE
  invoke IsIconic, [xsi].hWnd
  ExitMethod .if eax == TRUE

  mov MonInfo.cbSize, sizeof MonInfo
  invoke MonitorFromWindow, [xsi].hWnd, MONITOR_DEFAULTTONEAREST
  mov xcx, xax
  invoke GetMonitorInfo, xcx, addr MonInfo
  ExitMethod .if eax == FALSE
  invoke GetWindowRect, [xsi].hWnd, addr WndRect
  invoke GetClientRect, [xsi].hWnd, addr CltRect

  ; Maximal picture size = work area - frame, caption and menu
  mov eax, MonInfo.rcWork.right
  sub eax, MonInfo.rcWork.left
  sub eax, WndRect.right
  add eax, WndRect.left
  add eax, CltRect.right
  mov dMaxX, eax
  mov eax, MonInfo.rcWork.bottom
  sub eax, MonInfo.rcWork.top
  sub eax, WndRect.bottom
  add eax, WndRect.top
  add eax, CltRect.bottom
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
  mov ebx, [xdi].$Obj(Camera).dWidth
  mov edi, [xdi].$Obj(Camera).dHeight
  .if SDWORD ptr ebx > dMaxX
    mov edi, $32($invoke(MulDiv, edi, dMaxX, ebx))
    mov ebx, dMaxX
  .endif
  .if SDWORD ptr edi > dMaxY
    mov ebx, $32($invoke(MulDiv, ebx, dMaxY, edi))
    mov edi, dMaxY
  .endif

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
; Method:     Application.SetFormat
; Purpose:    Change the format of the connected camera.
; Arguments:  Arg1: Format index.
; Return:     Nothing.

Method Application.SetFormat, uses xbx xdi xsi, dIndex:DWORD
  SetObject xsi
  mov xdi, [xsi].pCamera
  .if [xdi].$Obj(Camera).pMux == NULL
    mov eax, dIndex
    .if eax < [xdi].$Obj(Camera).dFormatCount
      mov ebx, [xdi].$Obj(Camera).dFormat
      OCall xdi::Camera.Open, dIndex, NULL
      .if FAILED(eax)
        OCall xsi.ShowError, $OfsCStr("This format can not be used."), eax
        OCall xdi::Camera.Open, ebx, NULL               ;Back to the previous format
      .endif
      OCall xsi.FitToCamera
      OCall xsi.UpdateTitle
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ToggleRecording
; Purpose:    Start or stop recording a video.
; Arguments:  None.
; Return:     Nothing.

Method Application.ToggleRecording, uses xbx xdi xsi
  local cFileName[MAX_PATH]:CHRW

  SetObject xsi
  mov xdi, [xsi].pCamera
  .if [xdi].$Obj(Camera).pWindowless != NULL
    mov ebx, [xdi].$Obj(Camera).dFormat
    .if [xdi].$Obj(Camera).pMux == NULL
      OCall xsi.MakeFileName, addr cFileName, $OfsCStrW("Video"), $OfsCStrW("avi")
      OCall xdi::Camera.Open, ebx, addr cFileName
      .if FAILED(eax)
        OCall xsi.ShowError, $OfsCStr("The video can not be recorded."), eax
        OCall xdi::Camera.Open, ebx, NULL
      .endif
    .else
      OCall xdi::Camera.Open, ebx, NULL                 ;Completes the file, preview only
      .if FAILED(eax)
        OCall xsi.ShowError, $OfsCStr("The camera can not be connected."), eax
      .endif
    .endif
    OCall xsi.UpdateTitle
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnCommand
; Purpose:    Event procedure for WM_COMMAND message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnCommand, uses xbx xdi xsi, wParam:WPARAM, lParam:LPARAM
  local cBuffer[MAX_PATH]:CHR, cFileName[MAX_PATH]:CHRW, Dlg:$Obj(DialogAbout)

  SetObject xsi
  mov xdi, [xsi].pCamera
  movzx eax, WORD ptr wParam
  .if eax == IDM_FILE_EXIT
    invoke SendMessage, [xsi].hWnd, WM_SYSCOMMAND, SC_CLOSE, NULL

  .elseif eax >= IDM_CAMERA_FIRST && eax < IDM_CAMERA_FIRST + MAX_CAMERAS
    .if [xdi].$Obj(Camera).pMux == NULL
      sub eax, IDM_CAMERA_FIRST
      OCall xdi::Camera.Select, eax
      mov ebx, eax
      .if SUCCEEDED(eax)
        OCall xsi.FitToCamera
      .endif
      OCall xsi.UpdateTitle
      .if FAILED(ebx)
        OCall xsi.ShowError, $OfsCStr("The camera can not be connected.", 13, 10,                                       "Check that it is not used by another application."), ebx
      .endif
    .endif

  .elseif eax >= IDM_FORMAT_FIRST && eax < IDM_FORMAT_FIRST + MAX_FORMATS
    sub eax, IDM_FORMAT_FIRST
    OCall xsi.SetFormat, eax

  .elseif eax == IDM_CAMERA_DISCONNECT
    OCall xdi::Camera.Close
    OCall xsi.UpdateTitle

  .elseif eax == IDM_CAMERA_PROPERTIES
    OCall xdi::Camera.ShowProperties

  .elseif eax == IDM_CAPTURE_BMP
    .if [xdi].$Obj(Camera).pWindowless != NULL
      OCall xsi.MakeFileName, addr cFileName, $OfsCStrW("Picture"), $OfsCStrW("bmp")
      OCall xdi::Camera.SavePicture, addr cFileName
      .if FAILED(eax)
        OCall xsi.ShowError, $OfsCStr("The picture can not be saved."), eax
      .endif
    .endif

  .elseif eax == IDM_CAPTURE_AVI
    OCall xsi.ToggleRecording

  .elseif eax == IDM_CAPTURE_SOUND
    xor [xdi].$Obj(Camera).dSound, TRUE

  .elseif eax == IDM_HELP_HELP
    invoke ExpandEnvironmentStrings, $OfsCStr("%OBJASM_PATH%\Help\ObjAsm_Reference_Volume-I.pdf"), \
                                     addr cBuffer, lengthof(cBuffer)
    invoke PdfView, [xsi].hWnd, addr cBuffer, $OfsCStr("Introduction")

  .elseif eax == IDM_HELP_ABOUT
    New Dlg::DialogAbout
    invoke LoadIcon, hInstance, offset szIcoName        ;Shared icon, must not be destroyed
    OCall Dlg::DialogAbout.Init, xsi, [xsi].hWnd, xax, offset szAboutText
    OCall Dlg::DialogAbout.Show
    OCall Dlg::DialogAbout.Done

  .else
    invoke DefWindowProc, [xsi].hWnd, WM_COMMAND, wParam, lParam
    ExitMethod
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnInitMenuPopup
; Purpose:    Event procedure for WM_INITMENUPOPUP message. The camera and resolution menus are filled
;             each time they are opened.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnInitMenuPopup, uses xbx xdi xsi, wParam:WPARAM, lParam:LPARAM
  local hMainMenu:HMENU, hMenu:HMENU, dCurrent:DWORD, dGrayed:DWORD, dBusy:DWORD, dFlags:DWORD
  local dRate:DWORD, dItemID:DWORD, pText:PSTRINGW, cBuffer[64]:CHR, cFourCC[8]:CHRW

  SetObject xsi
  mov xdi, [xsi].pCamera
  m2m hMenu, wParam, xax
  mov dGrayed, MF_GRAYED                                ;Commands that need a camera
  .if [xdi].$Obj(Camera).pWindowless != NULL
    mov dGrayed, MF_ENABLED
  .endif
  mov dBusy, MF_ENABLED                                 ;Commands not allowed while recording
  .if [xdi].$Obj(Camera).pMux != NULL
    mov dBusy, MF_GRAYED
  .endif

  mov hMainMenu, $invoke(GetMenu, [xsi].hWnd)
  assume xsi:NOTHING                                    ;Used for the list entries from here on
  invoke GetSubMenu, hMainMenu, 1
  .if xax == hMenu                                      ;Camera
    .repeat
      invoke DeleteMenu, hMenu, 0, MF_BYPOSITION
    .until eax == FALSE
    OCall xdi::Camera.Refresh
    OCall xdi::Camera.GetCurrent
    mov dCurrent, eax
    lea xsi, [xdi].$Obj(Camera).Cameras
    xor ebx, ebx
    .while ebx < [xdi].$Obj(Camera).dCameraCount
      mov eax, dBusy
      .if ebx == dCurrent
        or eax, MF_CHECKED
      .endif
      mov dFlags, eax
      lea eax, [ebx + IDM_CAMERA_FIRST]
      mov dItemID, eax
      lea xax, [xsi].CAMERA_INFO.cName
      mov pText, xax
      invoke AppendMenuW, hMenu, dFlags, dItemID, pText
      add xsi, sizeof(CAMERA_INFO)
      inc ebx
    .endw
    .if ebx == 0
      invoke AppendMenu, hMenu, MF_GRAYED, IDM_CAMERA_FIRST, $OfsCStr("(no camera found)")
    .endif
    invoke AppendMenu, hMenu, MF_SEPARATOR, 0, NULL
    invoke AppendMenu, hMenu, dGrayed, IDM_CAMERA_PROPERTIES, $OfsCStr("&Properties...")
    invoke AppendMenu, hMenu, dGrayed, IDM_CAMERA_DISCONNECT, $OfsCStr("&Disconnect")
    xor eax, eax
    ExitMethod
  .endif

  invoke GetSubMenu, hMainMenu, 2
  .if xax == hMenu                                      ;Resolution
    .repeat
      invoke DeleteMenu, hMenu, 0, MF_BYPOSITION
    .until eax == FALSE
    lea xsi, [xdi].$Obj(Camera).Formats
    xor ebx, ebx
    .while ebx < [xdi].$Obj(Camera).dFormatCount
      ;Frames per second, rounded
      mov dRate, 0
      mov ecx, [xsi].FORMAT_INFO.dInterval
      .if ecx != 0
        mov eax, ecx
        shr eax, 1
        add eax, 10000000
        xor edx, edx
        div ecx
        mov dRate, eax
      .endif

      ;Name of the format: FourCC or RGB
      mov eax, [xsi].FORMAT_INFO.dFourCC
      .if eax >= 0E436EB78h && eax <= 0E436EB7Eh        ;Data1 of MEDIASUBTYPE_RGBxxx
        mov eax, "BGR"
      .endif
      xor ecx, ecx
      .while ecx < 4
        movzx edx, al
        mov cFourCC[sizeof(CHRW)*xcx], dx
        shr eax, 8
        inc ecx
      .endw
      mov cFourCC[sizeof(CHRW)*4], 0
      invoke wsprintf, addr cBuffer, $OfsCStr("%u x %u", 9, "%u fps  %ls"), \
                       [xsi].FORMAT_INFO.dWidth, [xsi].FORMAT_INFO.dHeight, dRate, addr cFourCC

      mov ecx, dBusy
      .if ebx == [xdi].$Obj(Camera).dFormat
        or ecx, MF_CHECKED
      .endif
      .if ebx == 24 || ebx == 48 || ebx == 72           ;New column
        or ecx, MF_MENUBARBREAK
      .endif
      mov dFlags, ecx
      lea eax, [ebx + IDM_FORMAT_FIRST]
      mov dItemID, eax
      invoke AppendMenu, hMenu, dFlags, dItemID, addr cBuffer
      add xsi, sizeof(FORMAT_INFO)
      inc ebx
    .endw
    .if ebx == 0
      invoke AppendMenu, hMenu, MF_GRAYED, IDM_FORMAT_FIRST, $OfsCStr("(none)")
    .endif
    xor eax, eax
    ExitMethod
  .endif

  invoke GetSubMenu, hMainMenu, 3
  .if xax == hMenu                                      ;Capture
    invoke EnableMenuItem, hMenu, IDM_CAPTURE_BMP, dGrayed
    invoke EnableMenuItem, hMenu, IDM_CAPTURE_AVI, dGrayed
    invoke EnableMenuItem, hMenu, IDM_CAPTURE_SOUND, dBusy
    mov dFlags, MF_UNCHECKED
    .if [xdi].$Obj(Camera).pMux != NULL
      mov dFlags, MF_CHECKED
    .endif
    invoke CheckMenuItem, hMenu, IDM_CAPTURE_AVI, dFlags
    mov dFlags, MF_UNCHECKED
    .if [xdi].$Obj(Camera).dSound != FALSE
      mov dFlags, MF_CHECKED
    .endif
    invoke CheckMenuItem, hMenu, IDM_CAPTURE_SOUND, dFlags
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnGraphNotify
; Purpose:    Event procedure for WM_GRAPHNOTIFY message, sent by the filter graph.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnGraphNotify, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  OCall [xsi].pCamera::Camera.HandleEvents
  .if FAILED(eax)
    mov ebx, eax
    OCall [xsi].pCamera::Camera.Close
    OCall xsi.UpdateTitle
    OCall xsi.ShowError, $OfsCStr("The camera was disconnected."), ebx
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnPaint
; Purpose:    Event procedure for WM_PAINT message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnPaint, uses xdi xsi, wParam:WPARAM, lParam:LPARAM
  local PS:PAINTSTRUCT, hDC:HDC, Rct:RECT, hBrush:HBRUSH

  SetObject xsi
  mov xdi, [xsi].pCamera
  mov hDC, $invoke(BeginPaint, [xsi].hWnd, addr PS)
  .if [xdi].$Obj(Camera).pWindowless != NULL
    ICall [xdi].$Obj(Camera).pWindowless::IVMRWindowlessControl9.RepaintVideo, [xsi].hWnd, hDC
  .else
    invoke GetClientRect, [xsi].hWnd, addr Rct
    mov hBrush, $invoke(GetStockObject, BLACK_BRUSH)
    invoke FillRect, hDC, addr Rct, hBrush
    invoke SetBkMode, hDC, TRANSPARENT
    invoke SetTextColor, hDC, 00C0C0C0h
    invoke DrawText, hDC, $OfsCStr("No camera connected"), -1, addr Rct, \
                     DT_CENTER or DT_VCENTER or DT_SINGLELINE
  .endif
  invoke EndPaint, [xsi].hWnd, addr PS
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnEraseBkgnd
; Purpose:    Event procedure for WM_ERASEBKGND message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = TRUE, OnPaint draws the whole client area.

Method Application.OnEraseBkgnd,, wParam:WPARAM, lParam:LPARAM
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnSize
; Purpose:    Event procedure for WM_SIZE message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnSize, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  OCall [xsi].pCamera::Camera.Resize
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnDisplayChange
; Purpose:    Event procedure for WM_DISPLAYCHANGE message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnDisplayChange, uses xdi xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xdi, [xsi].pCamera
  .if [xdi].$Obj(Camera).pWindowless != NULL
    ICall [xdi].$Obj(Camera).pWindowless::IVMRWindowlessControl9.DisplayModeChanged
  .endif
  xor eax, eax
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
; Purpose:    Event procedure for WM_DESTROY message. The renderer must be closed before the window.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnDestroy, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  OCall [xsi].pCamera::Camera.Close
  xor eax, eax
MethodEnd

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
  m2z WC.hbrBackground                                  ;See OnPaint
  c2m WC.lpszMenuName, $OfsCStr("MENU_APP"), xax
  c2m WC.lpszClassName, offset szAppClassName, xax
  mov WC.hIcon, $invoke(LoadIcon, hInstance, offset szIcoName)
  mov WC.hCursor, $invoke(LoadCursor, 0, IDC_ARROW)
  m2z WC.hIconSm

  invoke RegisterClassEx, addr WC
MethodEnd
