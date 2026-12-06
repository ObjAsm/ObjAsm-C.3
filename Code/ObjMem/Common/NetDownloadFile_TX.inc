; ==================================================================================================
; Title:      NetDownloadFile_TX.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;               - Character and bitness neutral code.
;               - Requires WinInet.lib.
; ==================================================================================================


% include &IncPath&Windows\wininet.inc

; --------------------------------------------------------------------------------------------------
; Procedure:  NetDownloadFileA / NetDownloadFileW
; Purpose:    Download the content of an URL into a local file. An existing file is overwritten.
; Arguments:  Arg1: -> URL (http, https or ftp).
;             Arg2: -> File name.
; Return:     eax = TRUE if succeeded, otherwise FALSE. The local file is only created if the server
;             delivers the content (HTTP status 200). No file remains in case of a transfer failure.
; Note:       The procedure blocks until the transfer is finished. The server certificates are
;             checked by WinInet. No dialogs are shown.

.code
align ALIGN_CODE
ProcName proc uses xbx xdi xsi pUrl:POINTER, pFileName:POINTER
  local hInternet:HANDLE, dStatus:DWORD, dExpectedSize:DWORD, dSize:DWORD

  xor edi, edi                                          ;edi = return value = FALSE
  invoke InternetOpen, $OfsCStr("ObjAsm"), INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0
  .if xax != NULL
    mov hInternet, xax
    invoke InternetOpenUrl, hInternet, pUrl, NULL, 0, \
                            INTERNET_FLAG_RELOAD or INTERNET_FLAG_NO_CACHE_WRITE or \
                            INTERNET_FLAG_NO_UI, 0
    .if xax != NULL
      mov xbx, xax                                      ;xbx = hUrl

      ;HttpQueryInfo fails if the protocol is not HTTP(S) => use the default values
      mov dStatus, HTTP_STATUS_OK
      mov dSize, sizeof(dStatus)
      invoke HttpQueryInfo, xbx, HTTP_QUERY_STATUS_CODE or HTTP_QUERY_FLAG_NUMBER, \
                            addr dStatus, addr dSize, NULL
      .if dStatus == HTTP_STATUS_OK
        mov dExpectedSize, 0                            ;0 => unknown
        mov dSize, sizeof(dExpectedSize)
        invoke HttpQueryInfo, xbx, HTTP_QUERY_CONTENT_LENGTH or HTTP_QUERY_FLAG_NUMBER, \
                              addr dExpectedSize, addr dSize, NULL
        .if eax == FALSE
          mov dExpectedSize, 0
        .endif

        invoke CreateFile, pFileName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, \
                           FILE_ATTRIBUTE_NORMAL, 0
        .if xax != INVALID_HANDLE_VALUE
          mov xsi, xax                                  ;xsi = hFile
          invoke NetReadUrlToFile, xbx, xsi, dExpectedSize
          mov edi, eax
          invoke CloseHandle, xsi
          .if edi == FALSE
            invoke DeleteFile, pFileName                ;Remove the incomplete file
          .endif
        .endif
      .endif
      invoke InternetCloseHandle, xbx
    .endif
    invoke InternetCloseHandle, hInternet
  .endif
  mov eax, edi
  ret
ProcName endp
