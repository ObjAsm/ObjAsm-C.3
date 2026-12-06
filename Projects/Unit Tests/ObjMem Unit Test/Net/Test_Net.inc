; ==================================================================================================
; Title:      Test_Net.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - NetReadUrlToFile and NetDownloadFile.
; Version:    See ObjMemTest_xxx.asm
; Notes:      Character and bitness neutral code. The tests use a small HTTP server that runs in a
;             thread of the test program and listens on 127.0.0.1 only. No internet access is needed.
; ==================================================================================================


% include &IncPath&Windows\wininet.inc

% includelib &LibPath&Windows\ws2_32.lib
% includelib &LibPath&Windows\wininet.lib

NETT_SIZE     equ 100000                                ;Size of the test content

.data
NetT_Ok       db "HTTP/1.1 200 OK", 13, 10, "Content-Length: 100000", 13, 10
              db "Connection: close", 13, 10, 13, 10, 0
NetT_NoLength db "HTTP/1.1 200 OK", 13, 10, "Connection: close", 13, 10, 13, 10, 0
NetT_Empty    db "HTTP/1.1 200 OK", 13, 10, "Content-Length: 0", 13, 10
              db "Connection: close", 13, 10, 13, 10, 0
NetT_NotFound db "HTTP/1.1 404 Not Found", 13, 10, "Content-Length: 5", 13, 10
              db "Connection: close", 13, 10, 13, 10, "Error", 0
align @WordSize
NetT_hListen  POINTER 0
NetT_dPort    DWORD 0

.data?
align 16
NetT_Data     BYTE NETT_SIZE dup(?)                     ;Content delivered by the server
NetT_File     BYTE NETT_SIZE + 16 dup(?)                ;Content of the downloaded file
NetT_Request  BYTE 4096 dup(?)
NetT_WsaData  BYTE 1024 dup(?)
NetT_UrlA     CHRA 256 dup(?)
NetT_NameA    CHRA MAX_PATH dup(?)
align 4
NetT_UrlW     CHRW 256 dup(?)
NetT_NameW    CHRW MAX_PATH dup(?)

if TARGET_STR_TYPE eq STR_TYPE_WIDE
  NetT_Url  textequ <NetT_UrlW>
  NetT_Name textequ <NetT_NameW>
else
  NetT_Url  textequ <NetT_UrlA>
  NetT_Name textequ <NetT_NameA>
endif

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  NetT_SendAll
; Purpose:    Send a block of data.
; Arguments:  Arg1: Socket.  Arg2: -> Data.  Arg3: Size in BYTEs.

NetT_SendAll proc uses xbx xdi hSocket:POINTER, pData:POINTER, dSize:DWORD
  mov xbx, pData
  mov edi, dSize
  .while edi != 0
    invoke send, hSocket, xbx, edi, 0
    .break .if eax == SOCKET_ERROR || eax == 0
    sub edi, eax
    add xbx, xax
  .endw
  ret
NetT_SendAll endp

; --------------------------------------------------------------------------------------------------
; Procedure:  NetT_Server
; Purpose:    HTTP server thread. The first character of the path selects the answer:
;             o = ok, n = no Content-Length, e = empty, c = connection cut, others = status 404.
;             The thread ends when the listening socket is closed.

NetT_Server proc uses xbx xdi pParam:POINTER
  .while TRUE
    invoke accept, NetT_hListen, NULL, NULL
    .break .if xax == INVALID_SOCKET
    mov xbx, xax
    invoke recv, xbx, addr NetT_Request, sizeof(NetT_Request), 0
    movzx edi, NetT_Request[5]                          ;"GET /x"
    .if edi == "o" || edi == "c"
      invoke StrLengthA, addr NetT_Ok
      invoke NetT_SendAll, xbx, addr NetT_Ok, eax
      mov eax, NETT_SIZE
      .if edi == "c"
        mov eax, NETT_SIZE/2
      .endif
      invoke NetT_SendAll, xbx, addr NetT_Data, eax
    .elseif edi == "n"
      invoke StrLengthA, addr NetT_NoLength
      invoke NetT_SendAll, xbx, addr NetT_NoLength, eax
      invoke NetT_SendAll, xbx, addr NetT_Data, NETT_SIZE
    .elseif edi == "e"
      invoke StrLengthA, addr NetT_Empty
      invoke NetT_SendAll, xbx, addr NetT_Empty, eax
    .else
      invoke StrLengthA, addr NetT_NotFound
      invoke NetT_SendAll, xbx, addr NetT_NotFound, eax
    .endif
    invoke shutdown, xbx, 1                             ;SD_SEND
    .repeat                                             ;Wait until the client closes the connection
      invoke recv, xbx, addr NetT_Request, sizeof(NetT_Request), 0
    .until eax == 0 || eax == SOCKET_ERROR
    invoke closesocket, xbx
  .endw
  xor eax, eax
  ret
NetT_Server endp

; --------------------------------------------------------------------------------------------------
; Procedure:  NetT_SetUrl
; Purpose:    Build the URL strings.
; Arguments:  Arg1: Path character.

NetT_SetUrl proc dPath:DWORD
  invoke wsprintfA, addr NetT_UrlA, $OfsCStrA("http://127.0.0.1:%u/%c"), NetT_dPort, dPath
  invoke wsprintfW, addr NetT_UrlW, $OfsCStrW("http://127.0.0.1:%u/%c"), NetT_dPort, dPath
  ret
NetT_SetUrl endp

; --------------------------------------------------------------------------------------------------
; Procedure:  NetT_ReadFile
; Purpose:    Read the test file into NetT_File.
; Return:     eax = File size or -1 if the file does not exist.

NetT_ReadFile proc uses xbx
  local dRead:DWORD

  mov dRead, -1
  invoke CreateFileW, addr NetT_NameW, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, 0
  .if xax != INVALID_HANDLE_VALUE
    mov xbx, xax
    invoke ReadFile, xbx, addr NetT_File, sizeof(NetT_File), addr dRead, NULL
    invoke CloseHandle, xbx
  .endif
  mov eax, dRead
  ret
NetT_ReadFile endp

; --------------------------------------------------------------------------------------------------
; Procedure:  NetT_CheckFile
; Purpose:    Compare the test file with the delivered content and delete it.
; Return:     eax = TRUE if both are equal.

NetT_CheckFile proc uses xbx xdi xsi
  xor ebx, ebx
  invoke NetT_ReadFile
  .if eax == NETT_SIZE
    lea xsi, NetT_File
    lea xdi, NetT_Data
    mov ecx, NETT_SIZE
    repe cmpsb
    .if ZERO?
      inc ebx
    .endif
  .endif
  invoke DeleteFileW, addr NetT_NameW
  mov eax, ebx
  ret
NetT_CheckFile endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestNetFunctions
; Purpose:    Run all tests of this file.

TestNetFunctions proc TEST_PROC_USES
  local SockAddr:sockaddr_in, dLen:DWORD, hThread:HANDLE, hInternet:HANDLE, hUrl:HANDLE, hFile:HANDLE

  DbgLine2
  DbgText "NetReadUrlToFile and NetDownloadFile"
  invoke GetTempPathW, MAX_PATH, addr NetT_NameW
  invoke StrCatW, addr NetT_NameW, $OfsCStrW("ObjMemTest_Net.bin")
  invoke WideCharToMultiByte, CP_ACP, 0, addr NetT_NameW, -1, addr NetT_NameA, MAX_PATH, NULL, NULL
  invoke DeleteFileW, addr NetT_NameW

  ;Create the content
  lea xdi, NetT_Data
  xor ecx, ecx
  mov eax, 1234567
  .while ecx < NETT_SIZE
    imul eax, eax, 1103515245
    add eax, 12345
    mov edx, eax
    shr edx, 16
    mov [xdi + xcx], dl
    inc ecx
  .endw

  ;Start the server on a free port of the loopback interface
  invoke WSAStartup, 202h, addr NetT_WsaData
  mov NetT_hListen, $invoke(socket, 2, 1, 6)            ;AF_INET, SOCK_STREAM, IPPROTO_TCP
  invoke MemZero, addr SockAddr, sizeof(SockAddr)
  mov SockAddr.sin_family, 2
  mov DWORD ptr SockAddr.sin_addr, 0100007Fh            ;127.0.0.1
  invoke bind, NetT_hListen, addr SockAddr, sizeof(SockAddr)
  invoke listen, NetT_hListen, 5
  mov dLen, sizeof(SockAddr)
  invoke getsockname, NetT_hListen, addr SockAddr, addr dLen
  movzx eax, SockAddr.sin_port
  xchg al, ah
  mov NetT_dPort, eax
  mov hThread, $invoke(CreateThread, NULL, 0, offset NetT_Server, NULL, 0, NULL)

  ;NetDownloadFile
  invoke NetT_SetUrl, "o"
  CheckProc <invoke NetDownloadFileA, addr NetT_UrlA, addr NetT_NameA>, <NetDownloadFileA>
  TestAssert <eax == TRUE>, <NetDownloadFileA: TRUE>
  invoke NetT_CheckFile
  TestAssert <eax == TRUE>, <NetDownloadFileA: content>
  CheckProc <invoke NetDownloadFileW, addr NetT_UrlW, addr NetT_NameW>, <NetDownloadFileW>
  TestAssert <eax == TRUE>, <NetDownloadFileW: TRUE>
  invoke NetT_CheckFile
  TestAssert <eax == TRUE>, <NetDownloadFileW: content>
  invoke NetDownloadFile, addr NetT_Url, $OfsCStr("?:\Invalid\Name.bin")
  TestAssert <eax == FALSE>, <NetDownloadFile invalid file name: FALSE>

  invoke NetT_SetUrl, "n"
  invoke NetDownloadFile, addr NetT_Url, addr NetT_Name
  TestAssert <eax == TRUE>, <NetDownloadFile without Content-Length: TRUE>
  invoke NetT_CheckFile
  TestAssert <eax == TRUE>, <NetDownloadFile without Content-Length: content>

  invoke NetT_SetUrl, "e"
  invoke NetDownloadFile, addr NetT_Url, addr NetT_Name
  TestAssert <eax == TRUE>, <NetDownloadFile empty content: TRUE>
  invoke NetT_ReadFile
  TestAssert <eax == 0>, <NetDownloadFile empty content: empty file>
  invoke DeleteFileW, addr NetT_NameW

  invoke NetT_SetUrl, "c"
  invoke NetDownloadFile, addr NetT_Url, addr NetT_Name
  TestAssert <eax == FALSE>, <NetDownloadFile connection cut: FALSE>
  invoke NetT_ReadFile
  TestAssert <eax == -1>, <NetDownloadFile connection cut: no file>

  invoke NetT_SetUrl, "x"
  invoke NetDownloadFile, addr NetT_Url, addr NetT_Name
  TestAssert <eax == FALSE>, <NetDownloadFile status 404: FALSE>
  invoke NetT_ReadFile
  TestAssert <eax == -1>, <NetDownloadFile status 404: no file>

  ;NetReadUrlToFile
  mov hInternet, $invoke(InternetOpen, $OfsCStr("ObjMemTest"), INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0)
  invoke NetT_SetUrl, "n"

  mov hUrl, $invoke(InternetOpenUrl, hInternet, addr NetT_Url, NULL, 0, INTERNET_FLAG_RELOAD, 0)
  mov hFile, $invoke(CreateFileW, addr NetT_NameW, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, 0)
  CheckProc <invoke NetReadUrlToFile, hUrl, hFile, NETT_SIZE>, <NetReadUrlToFile>
  TestAssert <eax == TRUE>, <NetReadUrlToFile known size: TRUE>
  invoke CloseHandle, hFile
  invoke InternetCloseHandle, hUrl
  invoke NetT_CheckFile
  TestAssert <eax == TRUE>, <NetReadUrlToFile known size: content>

  mov hUrl, $invoke(InternetOpenUrl, hInternet, addr NetT_Url, NULL, 0, INTERNET_FLAG_RELOAD, 0)
  mov hFile, $invoke(CreateFileW, addr NetT_NameW, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, 0)
  invoke NetReadUrlToFile, hUrl, hFile, NETT_SIZE + 1
  TestAssert <eax == FALSE>, <NetReadUrlToFile wrong size: FALSE>
  invoke CloseHandle, hFile
  invoke InternetCloseHandle, hUrl

  mov hUrl, $invoke(InternetOpenUrl, hInternet, addr NetT_Url, NULL, 0, INTERNET_FLAG_RELOAD, 0)
  mov hFile, $invoke(CreateFileW, addr NetT_NameW, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, 0)
  invoke NetReadUrlToFile, hUrl, hFile, 0
  TestAssert <eax == FALSE>, <NetReadUrlToFile read only file HANDLE: FALSE>
  invoke NetReadUrlToFile, NULL, hFile, 0
  TestAssert <eax == FALSE>, <NetReadUrlToFile invalid URL HANDLE: FALSE>
  invoke CloseHandle, hFile
  invoke InternetCloseHandle, hUrl
  invoke InternetCloseHandle, hInternet
  invoke DeleteFileW, addr NetT_NameW

  ;Stop the server => a refused connection must fail too
  invoke closesocket, NetT_hListen
  invoke WaitForSingleObject, hThread, 5000
  TestAssert <eax == WAIT_OBJECT_0>, <Test server stopped>
  invoke CloseHandle, hThread
  invoke NetT_SetUrl, "o"
  invoke NetDownloadFile, addr NetT_Url, addr NetT_Name
  TestAssert <eax == FALSE>, <NetDownloadFile no server: FALSE>
  invoke NetT_ReadFile
  TestAssert <eax == -1>, <NetDownloadFile no server: no file>
  invoke WSACleanup
  ret
TestNetFunctions endp
