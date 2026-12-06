; ==================================================================================================
; Title:      DbgOpenWnd_X.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Notes:      Version C.1.1, November 2026
;               - Registry key opened with read access only (KEY_QUERY_VALUE), the result of
;                 RegOpenKeyExW is checked and the key is closed again.
;               - After the start, the main window is awaited up to 5 s: the process can get
;                 idle (WaitForInputIdle) before its main window exists.
;               - Started inside the job of the caller if leaving it is not allowed.
;               - The result of CreateProcessW is checked, the process handles are closed.
;             Version C.1.0, October 2017
;               - Initial release.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  DbgOpenWnd
; Purpose:    Open a "Debug Center" instance.
; Arguments:  None.
; Return:     eax = TRUE if it was opened, otherwise FALSE.

.code
align ALIGN_CODE
DbgOpenWnd proc uses xbx
  local StartupInfo:STARTUPINFO, ProcessInforamtion:PROCESS_INFORMATION
  local WP:WINDOWPLACEMENT, hKey:HKEY, dValueType:DWORD
  local dBufSize:DWORD, cBuffer[MAX_PATH]:CHRW, dResult:DWORD, hDbgWnd:HWND

  .if hDbgDev == INVALID_HANDLE_VALUE                   ;Error condition?
    xor eax, eax
  .else
    ;On Win9x systems, IsWindow doesn't return TRUE, it returns something different from zero!
    invoke IsWindow, hDbgDev                            ;Is it a valid window HANDLE?
    .if eax == FALSE
      invoke FindWindowW, offset szDbgCtrCls, NULL      ;Search for an open DbgWnd instance
      .if xax == 0
        lea xbx, cBuffer
        invoke RegOpenKeyExW, HKEY_CURRENT_USER, offset szDbgRegKey, 0, KEY_QUERY_VALUE, addr hKey
        .if eax == ERROR_SUCCESS
          mov dBufSize, sizeof(cBuffer) - sizeof(CHRW)  ;Room for a terminating zero
          invoke RegQueryValueExW, hKey, $OfsCStrW("Path"), NULL, addr dValueType, xbx, addr dBufSize
          mov dResult, eax
          invoke RegCloseKey, hKey
          .if dResult == ERROR_SUCCESS
            mov ecx, dBufSize                           ;The value may lack the terminating zero
            shr ecx, 1
            mov CHRW ptr [xbx + sizeof(CHRW)*xcx], 0
          .endif
          mov eax, dResult
        .endif
        .if eax == ERROR_SUCCESS
          .if $invoke(FileExistW, xbx)
            mov StartupInfo.cb, sizeof(StartupInfo)
            m2z StartupInfo.lpReserved
            m2z StartupInfo.lpDesktop
            m2z StartupInfo.lpTitle
            m2z StartupInfo.dwFlags
            m2z StartupInfo.cbReserved2
            m2z StartupInfo.lpReserved2
            invoke CreateProcessW, xbx, NULL, NULL, NULL, FALSE, \
                                   CREATE_BREAKAWAY_FROM_JOB or CREATE_DEFAULT_ERROR_MODE or \
                                   NORMAL_PRIORITY_CLASS, \
                                   NULL, NULL, addr StartupInfo, addr ProcessInforamtion
            .if eax == FALSE
              ;Not allowed to leave the job of this process: start it inside the job
              invoke CreateProcessW, xbx, NULL, NULL, NULL, FALSE, \
                                     CREATE_DEFAULT_ERROR_MODE or NORMAL_PRIORITY_CLASS, \
                                     NULL, NULL, addr StartupInfo, addr ProcessInforamtion
            .endif
            .if eax == FALSE
              xor eax, eax                              ;=> "Debug Center can not be opened"
            .else
              invoke WaitForInputIdle, ProcessInforamtion.hProcess, 4000
              .if eax == STATUS_TIMEOUT     ;= WAIT_TIMEOUT
                invoke CloseHandle, ProcessInforamtion.hThread
                invoke CloseHandle, ProcessInforamtion.hProcess
                invoke MessageBoxW, 0, $OfsCStrW($Esc("Debug Center is not responding\:")), \
                                    offset szDbgErr, MB_OK or MB_ICONERROR
                mov hDbgDev, INVALID_HANDLE_VALUE
                xor eax, eax                            ;Return FALSE
                jmp @@Exit
              .endif
              ;The process can get idle before its main window exists (e.g. a library that
              ;  processes messages during the initialization): wait up to 5 s for the window.
              mov dResult, 100                          ;100 x 50 ms
              .while TRUE
                invoke FindWindowW, offset szDbgCtrCls, NULL
                .break .if xax != 0 || dResult == 0
                invoke Sleep, 50
                dec dResult
              .endw
              mov hDbgWnd, xax
              invoke CloseHandle, ProcessInforamtion.hThread
              invoke CloseHandle, ProcessInforamtion.hProcess
              mov xax, hDbgWnd                          ;Window HANDLE or 0
            .endif
          .else
            invoke MessageBoxW, 0, $OfsCStrW($Esc("Debug Center not found\:")), \
                                offset szDbgErr, MB_OK or MB_ICONERROR
            mov hDbgDev, INVALID_HANDLE_VALUE
            xor eax, eax                                ;Return FALSE
            jmp @@Exit
          .endif
        .else
          invoke MessageBoxW, 0, \
                   $OfsCStrW($Esc("Registration error\:\nStart DebugCenter manually...")), \
                   offset szDbgErr, MB_OK or MB_ICONERROR
          mov hDbgDev, INVALID_HANDLE_VALUE
          xor eax, eax                                  ;Return FALSE
          jmp @@Exit
        .endif
      .endif

      .if xax != 0
        mov hDbgDev, xax                                ;Store the window HANDLE
        mov WP.length_, sizeof(WINDOWPLACEMENT)
        invoke GetWindowPlacement, hDbgDev, addr WP
        .if WP.showCmd == SW_SHOWMINIMIZED
          invoke SendMessageW, hDbgDev, WM_COMMAND, IDM_DEBUG_CENTER_RESTORE, 0
        .endif
        mov eax, TRUE                                   ;Return value
      .else
        invoke MessageBoxW, 0, $OfsCStrW($Esc("Debug Center can not be opened\:")), \
                            offset szDbgErr, MB_OK or MB_ICONERROR
        mov hDbgDev, INVALID_HANDLE_VALUE               ;Return FALSE
        xor eax, eax
      .endif
    .else
      mov WP.length_, sizeof(WINDOWPLACEMENT)
      invoke GetWindowPlacement, hDbgDev, addr WP
      .if WP.showCmd == SW_SHOWMINIMIZED
        invoke SendMessageW, hDbgDev, WM_COMMAND, IDM_DEBUG_CENTER_RESTORE, 0
      .endif
      mov eax, TRUE                                     ;Fix Win9x bug
    .endif
  .endif

@@Exit:
  ret
DbgOpenWnd endp

end
