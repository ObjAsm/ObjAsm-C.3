; ==================================================================================================
; Title:      NetReadUrlToFile_X.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;               - Bitness neutral code.
;               - Requires WinInet.lib.
; Links:      https://learn.microsoft.com/en-us/windows/win32/api/wininet/nf-wininet-internetreadfile
; ==================================================================================================


% include &IncPath&Windows\wininet.inc

NET_READ_BUFFER_SIZE equ 16*1024

; --------------------------------------------------------------------------------------------------
; Procedure:  NetReadUrlToFile
; Purpose:    Read all data of an open URL and write it to an open file.
; Arguments:  Arg1: URL HANDLE returned by InternetOpenUrl, FtpOpenFile or HttpOpenRequest.
;             Arg2: File HANDLE opened with GENERIC_WRITE access.
;             Arg3: Expected number of BYTEs (low DWORD). Use 0 if it is unknown.
; Return:     eax = TRUE if all data was transferred, otherwise FALSE.
; Note:       The caller owns both HANDLEs. If the procedure fails, the file may contain partial data.

.code
align ALIGN_CODE
NetReadUrlToFile proc uses xbx xdi xsi hUrl:HANDLE, hFile:HANDLE, dExpectedSize:DWORD
  local dBytesRead:DWORD, dBytesWritten:DWORD

  xor edi, edi                                          ;edi = return value = FALSE
  MemAlloc NET_READ_BUFFER_SIZE
  .if xax != NULL
    mov xbx, xax                                        ;xbx -> Buffer
    xor esi, esi                                        ;esi = total number of BYTEs
    .repeat
      mov dBytesRead, 0
      invoke InternetReadFile, hUrl, xbx, NET_READ_BUFFER_SIZE, addr dBytesRead
      .break .if eax == FALSE                           ;Read failure
      .if dBytesRead == 0                               ;TRUE and 0 BYTEs => end of data
        mov eax, dExpectedSize
        .if eax == 0 || eax == esi
          inc edi                                       ;Return value = TRUE
        .endif
        .break
      .endif
      mov dBytesWritten, 0
      invoke WriteFile, hFile, xbx, dBytesRead, addr dBytesWritten, NULL
      .break .if eax == FALSE                           ;Write failure
      mov eax, dBytesRead
      .break .if eax != dBytesWritten
      add esi, eax
    .until FALSE
    MemFree xbx
  .endif
  mov eax, edi
  ret
NetReadUrlToFile endp
