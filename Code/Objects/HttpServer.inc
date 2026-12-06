; ==================================================================================================
; Title:      HttpServer.inc
; Author:     G. Friedrich
; Version:    C.1.3
; Purpose:    ObjAsm support of HttpServer objects.
; Notes:      Version C.1.2, December 2020
;               - Initial release.
;             Version C.1.3, December 2026
;               - POST echo: HTTP_DATA_CHUNK local was misaligned (ERROR_INVALID_PARAMETER).
;               - A failed response no longer stops the server, RequestId reset per request.
;               - Done cancels the blocking receive instead of terminating the thread.
;               - GET body sent without ZTC, 501 for unsupported verbs, Init returns an error code.
;             https://docs.microsoft.com/en-us/windows/win32/http/http-api-start-page
;             https://docs.microsoft.com/en-us/windows/win32/http/urlprefix-strings
; Example:    https://docs.microsoft.com/en-us/windows/win32/http/http-server-sample-application
; URL:        https://myname:secret@www.example.com:8080/index.html?p1=A&p2=B#ressource
;             \___/   \____/ \____/ \_____________/ \__/ \________/ \_______/ \_______/
;               |       |      |           |         |       |          |         |
;             Schema   User Password      Host      Port    Path      Query    Fragment
; ==================================================================================================


;Server Commands
CMD_START     equ   0
CMD_STOP      equ   1
CMD_PAUSE     equ   2

;Http Status Code (RFC 2616 => https://www.ietf.org/rfc/rfc2616.txt)
HSC_CONTINUE                             equ  100
HSC_SWITCHING_PROTOCOLS                  equ  101
HSC_PROCESSING                           equ  102     ;WEBDAV
HSC_OK                                   equ  200
HSC_CREATED                              equ  201
HSC_ACCEPTED                             equ  202
HSC_NON_AUTHORITATIVE_INFORMATION        equ  203
HSC_NO_CONTENT                           equ  204
HSC_RESET_CONTENT                        equ  205
HSC_PARTIAL_CONTENT                      equ  206
HSC_MULTI_STATUS                         equ  207     ;WEBDAV
HSC_ALREADY_REPORTED                     equ  208     ;WEBDAV
HSC_IM_USED                              equ  226
HSC_MULTIPLE_CHOICES                     equ  300
HSC_MOVED_PERMANENTLY                    equ  301
HSC_FOUND                                equ  302
HSC_SEE_OTHER                            equ  303
HSC_NOT_MODIFIED                         equ  304
HSC_USE_PROXY                            equ  305
HSC_TEMPORARY_REDIRECT                   equ  307
HSC_PERMANENT_REDIRECT_EXPERIMENTAL      equ  308
HSC_BAD_REQUEST                          equ  400
HSC_UNAUTHORIZED                         equ  401
HSC_PAYMENT_REQUIRED                     equ  402
HSC_FORBIDDEN                            equ  403
HSC_NOT_FOUND                            equ  404
HSC_METHOD_NOT_ALLOWED                   equ  405
HSC_NOT_ACCEPTABLE                       equ  406
HSC_PROXY_AUTHENTICATION_REQUIRED        equ  407
HSC_REQUEST_TIMEOUT                      equ  408
HSC_CONFLICT                             equ  409
HSC_GONE                                 equ  410
HSC_LENGTH_REQUIRED                      equ  411
HSC_PRECONDITION_FAILED                  equ  412
HSC_REQUEST_ENTITY_TOO_LARGE             equ  413
HSC_REQUEST_URI_TOO_LONG                 equ  414
HSC_UNSUPPORTED_MEDIA_TYPE               equ  415
HSC_REQUESTED_RANGE_NOT_SATISFIABLE      equ  416
HSC_EXPECTATION_FAILED                   equ  417
HSC_I_M_A_TEAPOT                         equ  418     ;RFC 2324
HSC_ENHANCE_YOUR_CALM                    equ  420     ;TWITTER
HSC_UNPROCESSABLE_ENTITY                 equ  422     ;WEBDAV
HSC_LOCKED                               equ  423     ;WEBDAV
HSC_FAILED_DEPENDENCY                    equ  424     ;WEBDAV
HSC_RESERVED_FOR_WEBDAV                  equ  425     ;WEBDAV
HSC_UPGRADE_REQUIRED                     equ  426
HSC_PRECONDITION_REQUIRED                equ  428
HSC_TOO_MANY_REQUESTS                    equ  429
HSC_REQUEST_HEADER_FIELDS_TOO_LARGE      equ  431
HSC_NO_RESPONSE                          equ  444     ;NGINX
HSC_RETRY_WITH                           equ  449     ;MICROSOFT
HSC_BLOCKED_BY_WINDOWS_PARENTAL_CONTROLS equ  450     ;MICROSOFT
HSC_UNAVAILABLE_FOR_LEGAL_REASONS        equ  451
HSC_CLIENT_CLOSED_REQUEST                equ  499     ;NGINX
HSC_INTERNAL_SERVER_ERROR                equ  500
HSC_NOT_IMPLEMENTED                      equ  501
HSC_BAD_GATEWAY                          equ  502
HSC_SERVICE_UNAVAILABLE                  equ  503
HSC_GATEWAY_TIMEOUT                      equ  504
HSC_HTTP_VERSION_NOT_SUPPORTED           equ  505
HSC_VARIANT_ALSO_NEGOTIATES              equ  506     ;EXPERIMENTAL
HSC_INSUFFICIENT_STORAGE                 equ  507     ;WEBDAV
HSC_LOOP_DETECTED                        equ  508     ;WEBDAV
HSC_BANDWIDTH_LIMIT_EXCEEDED             equ  509     ;APACHE
HSC_NOT_EXTENDED                         equ  510
HSC_NETWORK_AUTHENTICATION_REQUIRED      equ  511
HSC_NETWORK_READ_TIMEOUT_ERROR           equ  598
HSC_NETWORK_CONNECT_TIMEOUT_ERROR        equ  599


; --------------------------------------------------------------------------------------------------
; Object:     HttpServer
; Purpose:    This object provides the functionality of an HTTP server.

Object HttpServer, HttpServerID, Streamable
  VirtualMethod     AddURL,           PSTRINGW
  RedefineMethod    Done
  RedefineMethod    Init,             POINTER
  VirtualMethod     ReceiveRequests
  VirtualMethod     Run
  VirtualMethod     SendResponse,     PHTTP_REQUEST, WORD, PSTRINGA, PSTRINGA
  VirtualMethod     SendPostResponse, PHTTP_REQUEST

  DefineVariable    HttpVersion,      HTTPAPI_VERSION,  HTTPAPI_VERSION_1
  DefineVariable    dCommand,         DWORD,      CMD_STOP
  DefineVariable    hThread,          HANDLE,     0
  DefineVariable    hReqQueue,        HANDLE,     0

  Embed   UrlColl,  XWCollection
ObjectEnd


; ==================================================================================================

if IMPLEMENT

MAX_ULONG_STR equ 16*sizeof(CHR)    ;sizeof("4294967295") + ZTC + 5 padding chars = 16

InitHttpResponse macro Response, StatusCode, pReason
  invoke MemZero, addr Response, sizeof(Response)
  m2m Response.StatusCode, StatusCode, ax
  m2m Response.pReason, pReason, xcx
  invoke StrSizeA, pReason                              ;Size in bytes including ZTC
  dec eax                                               ;Discard the ZTC
  mov Response.ReasonLength, ax
endm

AddKnownHeader macro Response, HeaderId, pRawValA
  m2m Response.Headers.KnownHeaders[HeaderId*sizeof(HTTP_KNOWN_HEADER)].pRawValue, pRawValA, xcx
  invoke StrSizeA, pRawValA                             ;Size in bytes including ZTC
  dec eax                                               ;Discard the ZTC
  mov Response.Headers.KnownHeaders[HeaderId*sizeof(HTTP_KNOWN_HEADER)].RawValueLength, ax
endm

; --------------------------------------------------------------------------------------------------
; Method:     HttpServer.AddURL
; Purpose:    Add a new URL that the server listens to.
; Arguments:  Arg1: -> URL (WIDE String). The string is not copied, it must remain valid until Done.
; Return:     eax = NO_ERROR indicates success, otherwise ERROR_XXX.

Method HttpServer.AddURL, uses xsi, pURL:PSTRINGW
  SetObject xsi
  invoke HttpAddUrl, [xsi].hReqQueue, pURL, NULL
  .if eax == NO_ERROR
    OCall [xsi].UrlColl::XWCollection.Insert, pURL
    mov eax, NO_ERROR
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     HttpServer.Done
; Purpose:    Finalize the server.
; Arguments:  Arg1: None.
; Return:     Nothing.

RemoveUrl proc pURL:PSTRINGW, hReqQueue:HANDLE, Arg:XWORD
  invoke HttpRemoveUrl, hReqQueue, pURL
  ret
RemoveUrl endp

Method HttpServer.Done, uses xsi
  SetObject xsi
  mov [xsi].dCommand, CMD_STOP
  .if [xsi].hReqQueue != 0
    OCall [xsi].UrlColl::XWCollection.ForEach, addr RemoveUrl, [xsi].hReqQueue, NULL
  .endif
  .if [xsi].hThread != 0
    ;The worker thread is blocked in a synchronous HttpReceiveHttpRequest call. Cancel it, so that
    ;the call returns ERROR_OPERATION_ABORTED and the thread can end by itself.
    .if [xsi].hReqQueue != 0
      invoke CancelIoEx, [xsi].hReqQueue, NULL
    .endif
    invoke WaitForSingleObject, [xsi].hThread, 5000
    .if eax == WAIT_TIMEOUT
      invoke TerminateThread, [xsi].hThread, 0
    .endif
    invoke CloseHandle, [xsi].hThread
    mov [xsi].hThread, 0
  .endif
  .if [xsi].hReqQueue != 0
    invoke CloseHandle, [xsi].hReqQueue
    mov [xsi].hReqQueue, 0
  .endif
  invoke HttpTerminate, HTTP_INITIALIZE_SERVER, NULL
  OCall [xsi].UrlColl::XWCollection.Done
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     HttpServer.Init
; Purpose:    Initialize the server.
; Arguments:  Arg1: -> Owner object.
; Return:     eax = NO_ERROR indicates success, otherwise ERROR_XXX.

Method HttpServer.Init, uses xbx xsi, pOwner:POINTER
  SetObject xsi
  ACall xsi.Init, pOwner
  OCall [xsi].UrlColl::XWCollection.Init, xsi, 10, 10, 0FFFFFFFFh
  invoke HttpInitialize, [xsi].HttpVersion, HTTP_INITIALIZE_SERVER, NULL
  mov ebx, eax
  .if eax == NO_ERROR
    invoke HttpCreateHttpHandle, addr [xsi].hReqQueue, 0
    mov ebx, eax
    .if eax != NO_ERROR
      mov [xsi].hReqQueue, 0
    .endif
  .endif
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     HttpServer.ReceiveRequests
; Purpose:    The function to receive a request. This function calls the corresponding function to
;             handle the response.
; Arguments:  Arg1: None.
; Return:     Nothing.

Method HttpServer.ReceiveRequests, uses xsi
  local dResult:DWORD, RequestId:QWORD, dBytesRead:DWORD
  local pRequest:PHTTP_REQUEST, dRequestSize:DWORD

  SetObject xsi
  DbgText "HttpServer.ReceiveRequests"
  ;Allocate a 2 KB buffer. This size should work for most requests.
  ;The buffer size can be increased if required. Space is also required for an HTTP_REQUEST struct.
  mov dRequestSize, sizeof(HTTP_REQUEST) + 2048;
  DbgDec dRequestSize
  MemAlloc dRequestSize
  .if xax != NULL
    mov pRequest, xax

    ;Wait for a new request. This is indicated by a NULL request ID.
    if TARGET_BITNESS eq 32
      mov DWORD ptr RequestId[0], HTTP_NULL_ID
      mov DWORD ptr RequestId[4], HTTP_NULL_ID
    else
      mov RequestId, HTTP_NULL_ID
    endif

    .while [xsi].dCommand == CMD_START
      invoke MemZero, pRequest, dRequestSize
      invoke HttpReceiveHttpRequest, [xsi].hReqQueue, RequestId, 0, pRequest, dRequestSize, \
                                     addr dBytesRead, NULL  ;Synch. call
      .if eax == NO_ERROR
        mov xcx, pRequest
        DbgDec [xcx].HTTP_REQUEST_V1.Verb
        .if [xcx].HTTP_REQUEST_V1.Verb == HttpVerbGET
          OCall xsi.SendResponse, pRequest, HSC_OK, \
                                  $OfsCStrA("OK"), $OfsCStrA("Hey, you hit the server.", 13, 10)

        .elseif [xcx].HTTP_REQUEST_V1.Verb == HttpVerbPOST
          OCall xsi.SendPostResponse, pRequest

        .else
          OCall xsi.SendResponse, pRequest, HSC_NOT_IMPLEMENTED, \
                                  $OfsCStrA("Not Implemented"), NULL
        .endif
        ;A failed response (e.g. the client closed the connection) must not stop the server.
        .if eax != NO_ERROR
          DbgWarning "HttpServer: sending the response failed"
          DbgDec eax
        .endif
        ;The request is done, wait for a new one.
        if TARGET_BITNESS eq 32
          mov DWORD ptr RequestId[0], HTTP_NULL_ID
          mov DWORD ptr RequestId[4], HTTP_NULL_ID
        else
          mov RequestId, HTTP_NULL_ID
        endif

      .elseif eax == ERROR_MORE_DATA
        ;The input buffer was too small to hold the request headers. Increase the buffer size and
        ;call theAPI again. When calling the API again, handle the request that failed by passing
        ;a RequestID. This RequestID is read from the old buffer.
        mov xcx, pRequest
        if TARGET_BITNESS eq 32
          m2m DWORD ptr RequestId[0], DWORD ptr [xcx].HTTP_REQUEST_V1.RequestId[0], eax
          m2m DWORD ptr RequestId[4], DWORD ptr [xcx].HTTP_REQUEST_V1.RequestId[4], ecx
        else
          m2m RequestId, [xcx].HTTP_REQUEST.RequestId, xax
        endif
        m2m dRequestSize, dBytesRead, ecx
        MemFree pRequest
        mov pRequest, NULL
        MemAlloc dRequestSize
        .break .if xax == NULL
        mov pRequest, xax

      if TARGET_BITNESS eq 32
      .elseif eax == ERROR_CONNECTION_INVALID && \
              ((DWORD ptr RequestId[0] != HTTP_NULL_ID) || \
               (DWORD ptr RequestId[4] != HTTP_NULL_ID))
        ;The TCP connection was corrupted by the peer when attempting to handle a request with
        ;more buffer. Continue to the next request.
        mov DWORD ptr RequestId[0], HTTP_NULL_ID
        mov DWORD ptr RequestId[4], HTTP_NULL_ID
      else
      .elseif eax == ERROR_CONNECTION_INVALID && RequestId != HTTP_NULL_ID
        ;The TCP connection was corrupted by the peer when attempting to handle a request with
        ;more buffer. Continue to the next request.
        mov RequestId, HTTP_NULL_ID
      endif
      .else
        .break

      .endif
    .endw
    .if pRequest != NULL
      MemFree pRequest
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     HttpServer.Run
; Purpose:    Run the server.
; Arguments:  None.
; Return:     Nothing.

Method HttpServer.Run, uses xsi
  SetObject xsi
  invoke CreateThread, NULL, 0, $MethodAddr(xsi::HttpServer.ReceiveRequests), \
                       xsi, CREATE_SUSPENDED, NULL
  mov [xsi].hThread, xax
  mov [xsi].dCommand, CMD_START
  invoke ResumeThread, xax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     HttpServer.SendResponse
; Purpose:    Send an HTTP response.
; Arguments:  Arg1: Request Queue HANDLE.
;             Arg2: -> HTTP_REQUEST.
;             Arg3: Status Code.
;             Arg4: -> Reason ANSI string.
;             Arg5: -> Entity ANSI string.
; Return:     Nothing.

Method HttpServer.SendResponse, uses xsi, pRequest:PHTTP_REQUEST, wStatusCode:WORD, \
                                          pReason:PSTRINGA, pEntityString:PSTRINGA
  local Response:HTTP_RESPONSE_V1, DataChunk:HTTP_DATA_CHUNK, dResult:DWORD, dBytesSent:DWORD

  SetObject xsi

  ;Initialize the HTTP response structure
  InitHttpResponse Response, wStatusCode, pReason

  ;Add a known header.
  AddKnownHeader Response, HttpHeaderContentType, $OfsCStrA("text/html")

  .if pEntityString != NULL
    mov DataChunk.DataChunkType, HttpDataChunkFromMemory
    m2m DataChunk.FromMemory.pBuffer, pEntityString, xcx
    invoke StrLengthA, pEntityString                    ;Without the ZTC
    mov DataChunk.FromMemory.BufferLength, eax
    mov Response.EntityChunkCount, 1
    lea xax, DataChunk
    mov Response.pEntityChunks, xax
  .endif

  ;Because the entity body is sent in one call, it is not required to specify the Content-Length.
  mov xdx, pRequest
  invoke HttpSendHttpResponse, [xsi].hReqQueue, [xdx].HTTP_REQUEST_V1.RequestId, 0, addr Response, \
                               NULL, addr dBytesSent, NULL, 0, NULL, NULL
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     HttpServer.SendPostResponse
; Purpose:    Send an HTTP Post response.
; Arguments:  Arg1: -> HTTP_REQUEST.
; Return:     Nothing.

Method HttpServer.SendPostResponse, uses xbx xsi, pRequest:PHTTP_REQUEST
  ;HTTP.sys rejects a misaligned HTTP_DATA_CHUNK with ERROR_INVALID_PARAMETER. Keep the structures
  ;first and the character buffers last, so that the buffers can't shift the structures.
  local Response:HTTP_RESPONSE_V1, DataChunk:HTTP_DATA_CHUNK
  local pEntityBuffer:PSTRING, hTempFile:HANDLE
  local dResult:DWORD, dBytesSent:DWORD
  local dEntityBufferLength:DWORD, dBytesRead:DWORD
  local dTempFileBytesWritten:DWORD, dTotalBytesRead:DWORD
  local szTempPath[MAX_PATH]:CHR
  local szTempName[MAX_PATH]:CHR
  local szContentLength[MAX_ULONG_STR]:CHRA

  SetObject xsi
  mov dBytesRead, 0
  mov dTotalBytesRead, 0
  mov hTempFile, INVALID_HANDLE_VALUE
  mov szTempName, 0

  ;Allocate space for an entity buffer. Buffer can be increased on demand.
  mov dEntityBufferLength, 2048
  MemAlloc dEntityBufferLength
  mov pEntityBuffer, xax
  .if xax == NULL
    mov eax, ERROR_NOT_ENOUGH_MEMORY
    jmp @@Done
  .endif

  ;Initialize the HTTP response structure.
  mov xbx, $OfsCStrA("OK")
  InitHttpResponse Response, 200, xbx

  ;For POST, echo back the entity from the client
  ;NOTE: If the HTTP_RECEIVE_REQUEST_FLAG_COPY_BODY flag had been passed with
  ;      HttpReceiveHttpRequest(), the entity would have been a part of HTTP_REQUEST
  ;      (using the pEntityChunks field). Because that flag was not passed, there
  ;      are no o entity bodies in HTTP_REQUEST.

  mov xbx, pRequest
  .ifBitSet [xbx].HTTP_REQUEST_V1.Flags, HTTP_REQUEST_FLAG_MORE_ENTITY_BODY_EXISTS
    ;The entity body is sent over multiple calls. Collect these in a file and
    ;send back. Create a temporary file.

    invoke GetTempPath, lengthof(szTempPath), addr szTempPath
    .if eax == 0 || eax > lengthof(szTempPath)
      invoke GetLastError
      jmp @@Done
    .endif
    invoke GetTempFileName, addr szTempPath, $OfsCStr("OAH"), 0, addr szTempName
    .if eax == 0
      mov szTempName, 0
      invoke GetLastError
      jmp @@Done
    .endif

    invoke CreateFile, addr szTempName, GENERIC_READ or GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, \
                       FILE_ATTRIBUTE_TEMPORARY or FILE_FLAG_DELETE_ON_CLOSE, NULL
    .if xax == INVALID_HANDLE_VALUE
      invoke DeleteFile, addr szTempName                ;GetTempFileName has created it
      invoke GetLastError
      jmp @@Done
    .endif
    mov hTempFile, xax

    .while TRUE
      ;Read the entity chunk from the request.
      mov dBytesRead, 0

      invoke HttpReceiveRequestEntityBody, [xsi].hReqQueue, [xbx].HTTP_REQUEST_V1.RequestId, 0, \
                                           pEntityBuffer, dEntityBufferLength, \
                                           addr dBytesRead, NULL
      .if eax == NO_ERROR
        .if dBytesRead != 0
          mov eax, dBytesRead
          add dTotalBytesRead, eax
          invoke WriteFile, hTempFile, pEntityBuffer, dBytesRead, \
                            addr dTempFileBytesWritten, NULL
        .endif

      .elseif eax == ERROR_HANDLE_EOF
        ;The last request entity body has been read. Send back a response.
        ;To illustrate entity sends via HttpSendResponseEntityBody, the response will be
        ;sent over multiple calls. To do this, pass the HTTP_SEND_RESPONSE_FLAG_MORE_DATA flag.

        .if dBytesRead != 0
          mov eax, dBytesRead
          add dTotalBytesRead, eax
          invoke WriteFile, hTempFile, pEntityBuffer, dBytesRead, \
                            addr dTempFileBytesWritten, NULL
        .endif
        ;Because the response is sent over multiple API calls, add a content-length.
        ;Alternatively, the response could have been sent using chunked transfer encoding, by
        ;passimg "Transfer-Encoding: Chunked".

        ;NOTE: Because the dTotalBytesread in a ULONG are accumulated, this will not work
        ;      for entity bodies larger than 4 GB.
        ;      For support of large entity bodies, use a ULONGLONG.

        invoke wsprintfA, addr szContentLength, $OfsCStrA("%lu"), dTotalBytesRead

        lea xdx, szContentLength
        AddKnownHeader Response, HttpHeaderContentLength, xdx

        invoke HttpSendHttpResponse, [xsi].hReqQueue, [xbx].HTTP_REQUEST_V1.RequestId, \
                                     HTTP_SEND_RESPONSE_FLAG_MORE_DATA, addr Response, NULL, \
                                     addr dBytesSent, NULL, 0, NULL, NULL
        test eax, eax
        jnz @@Done

        ;Send entity body from a file handle.
        mov DataChunk.DataChunkType, HttpDataChunkFromFileHandle
        if TARGET_BITNESS eq 32
          mov DataChunk.FromFileHandle.ByteRange.StartingOffset.LowPart, 0
          mov DataChunk.FromFileHandle.ByteRange.StartingOffset.HighPart, 0
          mov DataChunk.FromFileHandle.ByteRange.Length_.LowPart, HTTP_BYTE_RANGE_TO_EOF
          mov DataChunk.FromFileHandle.ByteRange.Length_.HighPart, HTTP_BYTE_RANGE_TO_EOF
        else
          mov DataChunk.FromFileHandle.ByteRange.StartingOffset.QuadPart, 0
          mov DataChunk.FromFileHandle.ByteRange.Length_.QuadPart, HTTP_BYTE_RANGE_TO_EOF
        endif
        m2m DataChunk.FromFileHandle.FileHandle, hTempFile, xax

        invoke HttpSendResponseEntityBody, [xsi].hReqQueue, [xbx].HTTP_REQUEST_V1.RequestId, 0, \
                                           1, addr DataChunk, \
                                           NULL, NULL, 0, NULL, NULL
        jmp @@Done

      .else
        jmp @@Done

      .endif
    .endw

  .else
    ;This request does not have an entity body.
    invoke HttpSendHttpResponse, [xsi].hReqQueue, [xbx].HTTP_REQUEST_V1.RequestId, 0, \
                                 addr Response, NULL, addr dBytesSent,
                                 NULL, 0, NULL, NULL
    test eax, eax
    jnz @@Done
  .endif

@@Done:
  mov dResult, eax
  .if pEntityBuffer != NULL
    MemFree pEntityBuffer
  .endif

  .if hTempFile != INVALID_HANDLE_VALUE
    invoke CloseHandle, hTempFile                       ;FILE_FLAG_DELETE_ON_CLOSE deletes it
  .endif
  mov eax, dResult
MethodEnd

endif
