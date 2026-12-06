; ==================================================================================================
; Title:      WndPosMgr_Main.inc
; Author:     G. Friedrich
; Version:    See WndPosMgr.asm
; ==================================================================================================


;WndPosMgr flags
WPM_TERMINATE   equ   BIT31
WPM_SHOW_USAGE  equ   BIT30
WPM_CAPTURE     equ   BIT29
WPM_DELETE      equ   BIT28

;Window show state, stored in the JSON property "Flags"
WPM_WND_NORMAL    equ 0
WPM_WND_MINIMIZED equ 1
WPM_WND_MAXIMIZED equ 2

MAX_USED_WNDS   equ   256                               ;Max. number of windows tracked by Apply

Object Application, ApplicationID, ConsoleApp
  StaticMethod      Apply
  StaticMethod      Capture
  StaticMethod      Delete
  RedefineMethod    Done
  RedefineMethod    Init
  StaticMethod      LoadProfiles
  RedefineMethod    Run

  StaticMethod      SaveProfiles
  StaticMethod      ShowError,        PSTRING
  StaticMethod      ShowUsage

  DefineVariable    pProfileName,   PSTRING,  NULL
  DefineVariable    pArgList,       POINTER,  NULL
  
  Embed   Data,     Json
ObjectEnd


.code
; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.Apply
; Purpose:    Get a profile and apply this information to exiting windows.
; Arguments:  None.
; Return:     Nothing.

Method Application.Apply, uses xdi xsi
  local pProfiles:PJSON_PROPERTY, pProfile:PJSON_PROPERTY
  local pWindows:PJSON_PROPERTY, pWindow:PJSON_PROPERTY
  local pCaption:PSTRING, pClsName:PSTRING
  local sdX:SDWORD, sdY:SDWORD, dWidth:SDWORD, dHeight:SDWORD, dFlags:DWORD
  local hAppWnd:HWND, hLastWnd:HWND, dUsedCount:DWORD, hUsedWnds[MAX_USED_WNDS]:HWND
  local Placement:WINDOWPLACEMENT, dFound:DWORD

  SetObject xsi
  mov dFound, FALSE
  OCall [xsi].Data::Json.GetProperty, addr [xsi].Data.RootProperty, offset szProfiles
  .if xax != NULL
    mov pProfiles, xax
    xor edi, edi                                        ;edi = Index
    .while TRUE
      OCall [xsi].Data::Json.GetArrayItem, pProfiles, edi
      .break .if xax == NULL
      mov pProfile, xax
      OCall [xsi].Data::Json.GetProperty, pProfile, offset szName
      .if [xsi].pProfileName == NULL
        xor eax, eax                                    ;Take the first profile
      .elseif xax == NULL
        inc eax                                         ;Profile without name => no match
      .else
        invoke StrComp, [xax].JSON_PROPERTY.pValue, [xsi].pProfileName
      .endif
      .if eax == 0
        mov dFound, TRUE
        mov hLastWnd, 0
        mov dUsedCount, 0
        OCall [xsi].Data::Json.GetProperty, pProfile, offset szWindows
        .if xax != NULL
          mov pWindows, xax
          xor edi, edi                                  ;edi = Index
          .while TRUE
            mov pCaption, NULL
            mov pClsName, NULL
          
            OCall [xsi].Data::Json.GetArrayItem, pWindows, edi
            .break .if xax == NULL
            mov pWindow, xax

            OCall [xsi].Data::Json.GetProperty, pWindow, offset szCaption
            test xax, xax
            jz @@NextApp
            m2m pCaption, [xax].JSON_PROPERTY.pValue, xcx

            OCall [xsi].Data::Json.GetProperty, pWindow, offset szClass
            .if xax != NULL
              m2m pClsName, [xax].JSON_PROPERTY.pValue, xcx
            .endif

            OCall [xsi].Data::Json.GetProperty, pWindow, offset szLeft
            test xax, xax
            jz @@NextApp
            mov sdX, $32($invoke(dec2dword, [xax].JSON_PROPERTY.pValue))

            OCall [xsi].Data::Json.GetProperty, pWindow, offset szTop
            test xax, xax
            jz @@NextApp
            mov sdY, $32($invoke(dec2dword, [xax].JSON_PROPERTY.pValue))

            OCall [xsi].Data::Json.GetProperty, pWindow, offset szWidth
            test xax, xax
            jz @@NextApp
            mov dWidth, $32($invoke(dec2dword, [xax].JSON_PROPERTY.pValue))

            OCall [xsi].Data::Json.GetProperty, pWindow, offset szHeight
            test xax, xax
            jz @@NextApp
            mov dHeight, $32($invoke(dec2dword, [xax].JSON_PROPERTY.pValue))

            OCall [xsi].Data::Json.GetProperty, pWindow, offset szFlags
            test xax, xax
            jz @@NextApp
            mov dFlags, $32($invoke(dec2dword, [xax].JSON_PROPERTY.pValue))
            
            ;Older versions captured the parking position of minimized windows => ignore it
            .if dFlags == WPM_WND_NORMAL && sdX == -32000 && sdY == -32000
              jmp @@NextApp
            .endif

            ;Find the next window that was not used yet. Several windows can have the same caption
            mov hAppWnd, 0
            .while TRUE
              invoke FindWindowEx, 0, hAppWnd, pClsName, pCaption
              mov hAppWnd, xax
              .break .if xax == 0
              lea xdx, hUsedWnds
              mov ecx, dUsedCount
              .while ecx != 0
                .break .if xax == [xdx]
                add xdx, sizeof(HWND)
                dec ecx
              .endw
              .break .if ecx == 0                       ;Not used
            .endw

            .if hAppWnd != 0
              mov ecx, dUsedCount
              .if ecx < MAX_USED_WNDS
                lea xdx, hUsedWnds
                mov xax, hAppWnd
                mov [xdx + sizeof(HWND)*xcx], xax
                inc dUsedCount
              .endif

              ;Bring minimized and maximized windows to the normal state first
              mov Placement.length_, sizeof(WINDOWPLACEMENT)
              invoke GetWindowPlacement, hAppWnd, addr Placement
              .if eax != FALSE && (Placement.showCmd == SW_SHOWMINIMIZED || \
                                   Placement.showCmd == SW_SHOWMAXIMIZED)
                mov Placement.flags, 0
                mov Placement.showCmd, SW_SHOWNOACTIVATE
                invoke SetWindowPlacement, hAppWnd, addr Placement
              .endif

              invoke SetWindowPos, hAppWnd, 0, sdX, sdY, dWidth, dHeight, \
                                   SWP_SHOWWINDOW or SWP_NOACTIVATE or SWP_NOZORDER
              .if dFlags == WPM_WND_MINIMIZED
                invoke ShowWindow, hAppWnd, SW_SHOWMINNOACTIVE
              .else
                .if dFlags == WPM_WND_MAXIMIZED
                  invoke ShowWindow, hAppWnd, SW_SHOWMAXIMIZED
                .endif

                ;Restore the Z-order. Topmost windows are left out, since a normal window that is
                ;inserted after a topmost window can become topmost too
                invoke GetWindowLongPtr, hAppWnd, GWL_EXSTYLE
                .ifBitClr eax, WS_EX_TOPMOST
                  invoke SetWindowPos, hAppWnd, hLastWnd, 0, 0, 0, 0, \
                                       SWP_NOMOVE or SWP_NOSIZE or SWP_NOACTIVATE
                  m2m hLastWnd, hAppWnd, xcx
                .endif
              .endif
            .endif

    @@NextApp:
            inc edi
          .endw
        .endif
        .break
      .else
        inc edi
      .endif
    .endw
  .endif

  .if dFound == FALSE
    OCall xsi.ShowError, offset szErrNotFound
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Capture
; Purpose:    Capture the data from visible windows and write it to a profile.
; Arguments:  None.
; Return:     Nothing.

EnumInfo struct
  pJson     POINTER         ?
  pWindows  PJSON_PROPERTY  ?
EnumInfo ends

GetWndInfo proc uses xbx hWnd:HWND, pInfo:ptr EnumInfo
  local dLen:DWORD, pCaption:PSTRING, WRect:RECT, cBuffer[40]:CHR, pWindow:PJSON_PROPERTY
  local dCloaked:DWORD, dState:DWORD, Placement:WINDOWPLACEMENT, MonInfo:MONITORINFO
  local cClassName[256]:CHR       ;Class names are limited to 256 chars (including the ZTC)

  mov pCaption, NULL

  invoke IsWindowVisible, hWnd
  test eax, eax
  jz @@NextWindow

  ;Skip the desktop and windows hidden by DWM, like suspended apps or other virtual desktops
  invoke GetShellWindow
  cmp xax, hWnd
  je @@NextWindow
  mov dCloaked, 0
  invoke DwmGetWindowAttribute, hWnd, DWMWA_CLOAKED, addr dCloaked, sizeof(dCloaked)
  cmp dCloaked, 0
  jne @@NextWindow

  invoke GetWindowTextLength, hWnd
  test eax, eax
  jz @@NextWindow
  mov xbx, pInfo
  mov dLen, eax
  mov pCaption, $invoke(StrAlloc, eax)
  test xax, xax
  jz @@NextWindow
  mov eax, dLen
  inc eax
  invoke GetWindowText, hWnd, pCaption, eax
  test eax, eax
  jz @@NextWindow
  invoke GetWindowRect, hWnd, addr WRect

  ;Minimized and maximized windows: store the state and the position of the normal state
  mov dState, WPM_WND_NORMAL
  mov Placement.length_, sizeof(WINDOWPLACEMENT)
  invoke GetWindowPlacement, hWnd, addr Placement
  .if eax != FALSE
    .if Placement.showCmd == SW_SHOWMINIMIZED
      mov dState, WPM_WND_MINIMIZED
    .elseif Placement.showCmd == SW_SHOWMAXIMIZED
      mov dState, WPM_WND_MAXIMIZED
    .endif
    .if dState != WPM_WND_NORMAL
      invoke CopyRect, addr WRect, addr Placement.rcNormalPosition
      ;rcNormalPosition is relative to the work area => convert it to screen coordinates
      mov MonInfo.cbSize, sizeof(MONITORINFO)
      invoke MonitorFromWindow, hWnd, MONITOR_DEFAULTTONEAREST
      mov xcx, xax
      invoke GetMonitorInfo, xcx, addr MonInfo
      .if eax != FALSE
        mov edx, MonInfo.rcWork.left
        sub edx, MonInfo.rcMonitor.left
        mov eax, MonInfo.rcWork.top
        sub eax, MonInfo.rcMonitor.top
        invoke OffsetRect, addr WRect, edx, eax
      .endif
    .endif
  .endif

  mov eax, WRect.right
  sub eax, WRect.left
  .if ZERO?
    mov ecx, WRect.bottom
    sub ecx, WRect.top
    jz @@NextWindow
  .endif

  OCall [xbx].EnumInfo.pJson::Json.AddObject, [xbx].EnumInfo.pWindows, NULL
  mov pWindow, xax
  OCall [xbx].EnumInfo.pJson::Json.AddData, pWindow, offset szCaption, JSON_TYPE_STRING, pCaption
  invoke GetClassName, hWnd, addr cClassName, lengthof(cClassName)
  OCall [xbx].EnumInfo.pJson::Json.AddData, pWindow, offset szClass, JSON_TYPE_STRING, addr cClassName

  invoke sdword2dec, addr cBuffer, WRect.left
  OCall [xbx].EnumInfo.pJson::Json.AddData, pWindow, offset szLeft, JSON_TYPE_NUMBER, addr cBuffer

  invoke sdword2dec, addr cBuffer, WRect.top
  OCall [xbx].EnumInfo.pJson::Json.AddData, pWindow, offset szTop, JSON_TYPE_NUMBER, addr cBuffer

  mov edx, WRect.right
  sub edx, WRect.left
  invoke dword2dec, addr cBuffer, edx
  OCall [xbx].EnumInfo.pJson::Json.AddData, pWindow, offset szWidth, JSON_TYPE_NUMBER, addr cBuffer

  mov edx, WRect.bottom
  sub edx, WRect.top
  invoke dword2dec, addr cBuffer, edx
  OCall [xbx].EnumInfo.pJson::Json.AddData, pWindow, offset szHeight, JSON_TYPE_NUMBER, addr cBuffer

  invoke dword2dec, addr cBuffer, dState
  OCall [xbx].EnumInfo.pJson::Json.AddData, pWindow, offset szFlags, JSON_TYPE_NUMBER, addr cBuffer

@@NextWindow:
  invoke StrDispose, pCaption
  mov eax, TRUE
  ret
GetWndInfo endp

Method Application.Capture, uses xsi
  local pProfiles:PJSON_PROPERTY, pProfile:PJSON_PROPERTY
  local Info:EnumInfo

  SetObject xsi

  OCall [xsi].Data::Json.GetProperty, addr [xsi].Data.RootProperty, offset szProfiles
  .if xax == NULL
    OCall [xsi].Data::Json.AddArray, addr [xsi].Data.RootProperty, offset szProfiles
    mov pProfiles, xax
  .else
    mov pProfiles, xax
    ;Delete exiting profile with the same name
    OCall xsi.Delete
  .endif

  ;Create new profile
  OCall [xsi].Data::Json.AddObject, pProfiles, NULL
  mov pProfile, xax
  OCall [xsi].Data::Json.AddData, pProfile, offset szName, JSON_TYPE_STRING, [xsi].pProfileName

  ;Add windows information to this profile
  OCall [xsi].Data::Json.AddArray, pProfile, offset szWindows
  lea xcx, [xsi].Data
  mov Info.pJson, xcx
  mov Info.pWindows, xax
  invoke EnumWindows, addr GetWndInfo, addr Info
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Delete
; Purpose:    Delete a profile.
; Arguments:  None.
; Return:     eax = TRUE if the profile was deleted, otherwise FALSE.

Method Application.Delete, uses xdi xsi
  local pProfiles:PJSON_PROPERTY, pProfile:PJSON_PROPERTY, dResult:DWORD

  SetObject xsi
  mov dResult, FALSE
  .if [xsi].pProfileName != NULL
    OCall [xsi].Data::Json.GetProperty, addr [xsi].Data.RootProperty, offset szProfiles
    .if xax != NULL
      mov pProfiles, xax
      xor edi, edi                                        ;edi = Index
      .while TRUE
        OCall [xsi].Data::Json.GetArrayItem, pProfiles, edi
        .break .if xax == NULL                            ;No more profiles
        mov pProfile, xax
        OCall [xsi].Data::Json.GetProperty, xax, offset szName
        .if xax != NULL                                   ;Name found
          invoke StrComp, [xax].JSON_PROPERTY.pValue, [xsi].pProfileName
          .if eax == 0
            OCall [xsi].Data::Json.DelProperty, pProfile  ;Children are deleted recursively
            mov dResult, TRUE
            .break                                        ;Done
          .endif
        .endif
        inc edi
      .endw
    .endif
  .endif
  mov eax, dResult
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Done
; Purpose:    Finalize the application object.
; Arguments:  None.
; Return:     Nothing.

Method Application.Done, uses xsi
  SetObject xsi
  OCall [xsi].Data::Json.Done
  MemFree [xsi].pArgList
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Init
; Purpose:    Initialize the application object.
; Arguments:  None.
; Return:     Nothing.
; CommandLine options:

Method Application.Init, uses xbx xdi xsi
  local dArgCount:DWORD, pOption:PSTRING

  SetObject xsi
  ACall xsi.Init, NULL
  OCall [xsi].Data::Json.Init, xsi

  ;Get commandline arguments and analyse them
;  invoke ParseCmdLineArgs, $OfsDStrW('WndPosMgr.exe Profile1')
;  invoke ParseCmdLineArgs, $OfsDStrW('WndPosMgr.exe -c Profile1')
  invoke ParseCmdLineArgs, $invoke(GetCommandLine)

  .if xax != NULL
    mov [xsi].pArgList, xax                             ;List of PSTRINGW arguments
    mov dArgCount, ecx

    mov xdi, [xsi].pArgList
    add xdi, sizeof(PSTRING)                            ;Skip the application filespec
    mov ebx, 1
    .while ebx < dArgCount
      mov xcx, [xdi]
      movzx eax, CHR ptr [xcx]
      .if eax == '-' || eax == '/'                      ;Option
        add xcx, sizeof(CHR)
        mov pOption, xcx
        invoke StrIComp, pOption, $OfsCStr("c")
        .if eax == 0
          BitSet [xsi].dFlags, WPM_CAPTURE
        .else
          invoke StrIComp, pOption, $OfsCStr("d")
          .if eax == 0
            BitSet [xsi].dFlags, WPM_DELETE
          .else
            BitSet [xsi].dFlags, WPM_SHOW_USAGE         ;-h, -? and unknown options
            invoke StrIComp, pOption, $OfsCStr("h")
            .if eax != 0
              invoke StrComp, pOption, $OfsCStr("?")
              .if eax != 0
                BitSet [xsi].dFlags, WPM_TERMINATE      ;Unknown option
              .endif
            .endif
          .endif
        .endif
      .else
        m2m [xsi].pProfileName, PSTRING ptr [xdi], xax
      .endif
      inc ebx
      add xdi, sizeof(PSTRING)
    .endw
  .endif

  ;Capture and Delete need a profile name
  .ifBitSet [xsi].dFlags, WPM_CAPTURE or WPM_DELETE
    .if [xsi].pProfileName == NULL
      BitSet [xsi].dFlags, WPM_SHOW_USAGE or WPM_TERMINATE
    .endif
  .endif

  .ifBitClr [xsi].dFlags, WPM_SHOW_USAGE
    OCall xsi.LoadProfiles
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.LoadProfiles
; Purpose:    Read the profiles from the JSON file. A missing or empty file is a new document.
; Arguments:  None.
; Return:     Nothing. If the file can't be read, WPM_TERMINATE is set and the file is not changed.

Method Application.LoadProfiles, uses xsi
  local DskStream:$Obj(DiskStream), dResult:DWORD

  SetObject xsi
  mov [xsi].Data.RootProperty.dType, JSON_TYPE_OBJECT
  invoke GetFileAttributes, offset szFileName
  .if eax != INVALID_FILE_ATTRIBUTES
    mov dResult, FALSE
    New DskStream::DiskStream
    OCall DskStream::DiskStream.Init, NULL, offset szFileName, GENERIC_READ, \
                                      FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0
    .if DskStream.dErrorCode == OBJ_OK
      OCall DskStream::DiskStream.GetSize
      .if eax == 0
        mov dResult, TRUE                               ;Empty file
      .else
        OCall [xsi].Data::Json.Read, addr DskStream
        .if eax != FALSE && [xsi].Data.RootProperty.dType == JSON_TYPE_OBJECT
          mov dResult, TRUE
        .endif
      .endif
    .endif
    OCall DskStream::DiskStream.Done
    .if dResult == FALSE
      OCall xsi.ShowError, offset szErrRead
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Run
; Purpose:    Execute the application object.
; Arguments:  None.
; Return:     Nothing.

Method Application.Run, uses xsi
  SetObject xsi
  .ifBitSet [xsi].dFlags, WPM_SHOW_USAGE
    OCall xsi.ShowUsage
  .elseIfBitClr [xsi].dFlags, WPM_TERMINATE
    .ifBitSet [xsi].dFlags, WPM_CAPTURE
      OCall xsi.Capture
      OCall xsi.SaveProfiles
    .elseIfBitSet [xsi].dFlags, WPM_DELETE
      OCall xsi.Delete
      .if eax != FALSE
        OCall xsi.SaveProfiles
      .else
        OCall xsi.ShowError, offset szErrNotFound
      .endif
    .else
      OCall xsi.Apply
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.SaveProfiles
; Purpose:    Write all profiles to the JSON file.
; Arguments:  None.
; Return:     Nothing. WPM_TERMINATE is set if failed.

Method Application.SaveProfiles, uses xsi
  local DskStream:$Obj(DiskStream), dError:DWORD

  SetObject xsi
  New DskStream::DiskStream
  OCall DskStream::DiskStream.Init, NULL, offset szFileName, GENERIC_READ or GENERIC_WRITE, \
                                    0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0
  .if DskStream.dErrorCode == OBJ_OK
    OCall [xsi].Data::Json.Write, addr DskStream
  .endif
  m2m dError, DskStream.dErrorCode, eax
  OCall DskStream::DiskStream.Done
  .if dError != OBJ_OK
    OCall xsi.ShowError, offset szErrWrite
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ShowError
; Purpose:    Display an error message and set the exit code to failed.
; Arguments:  Arg1: -> Message.
; Return:     Nothing.

Method Application.ShowError, uses xsi, pMessage:PSTRING
  SetObject xsi
  BitSet [xsi].dFlags, WPM_TERMINATE
  OCall xsi.SetColor, COLOR_ERROR
  OCall xsi.Print, pMessage
  OCall xsi.SetColor, COLOR_REGULAR
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ShowUsage
; Purpose:    Display usage.
; Arguments:  None.
; Return:     Nothing.

Method Application.ShowUsage, uses xsi
  SetObject xsi
  OCall xsi.SetColor, COLOR_HEADER
  OCall xsi.Print, addr szUsageHeader
  OCall xsi.SetColor, COLOR_REGULAR
  OCall xsi.Print, addr szUsageText
MethodEnd
