; ==================================================================================================
; Title:      SVC_Server_Main.inc
; Author:     G. Friedrich
; Notes:      See SVC_Server.asm
; ==================================================================================================


MAX_PIPE_INSTANCES equ 4
PIPE_BUFFER_SIZE   equ 512

PIPE_STATE_CONNECT equ 0                                ;Waiting for a client
PIPE_STATE_READ    equ 1                                ;Waiting for a command
PIPE_STATE_WRITE   equ 2                                ;Sending the response

PIPE_INSTANCE struct
  Ovl         OVERLAPPED  {}                            ;Async I/O, one operation at a time
  hPipe       HANDLE      ?
  dState      DWORD       ?                             ;PIPE_STATE_xxx
  dCommand    DWORD       ?                             ;Received command, then the response
PIPE_INSTANCE ends


; --------------------------------------------------------------------------------------------------
; Objects:    Derived Services
; Purpose:    Define two test services derived from the base Service object
;             - Setup pName, pDisp, and pDesc on Startup
;             - Handle concurrent client communication via asynchronous named pipes(Service1)
;             - Log activity for Service2
; Notes:      - Supports multiple concurrent clients using a single worker thread(Run)
;             - Each pipe instance uses OVERLAPPED structures for async I/O
;             - WaitForMultipleObjects monitors stop events and pipe connections
;             - DisconnectNamedPipe+ConnectNamedPipe allows pipe reuse

Object Service1,, Service                     ;Service1 derives from base Service
  StaticMethod    Startup                     ;Static initializer: pName, pDisp, pDesc, pPipeName
  RedefineMethod  Run                         ;Main worker thread: handles async pipe communication
  StaticMethod    PipeListen, POINTER         ;Wait for the next client of a pipe instance
  StaticMethod    PipeStart,  POINTER, DWORD  ;Start reading or writing on a pipe instance

  DefineVariable  pPipeName,  PSTRING,  NULL  ;Name of the pipe used for communication
ObjectEnd

Object Service2,, Service                     ;Service2 derives from base Service
  StaticMethod    Startup                     ;Static initializer: sets pName, pDisp, pDesc
  RedefineMethod  Run                         ;Main worker thread: logs messages
ObjectEnd


; ==================================================================================================
; Service1 Implementation
; ==================================================================================================

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  ServiceSendUserNotification
; Purpose:    Display a message box to the active user session without waiting for an answer.
;             Intended for use by a service to notify the currently logged-on interactive user.
; Arguments:  Arg1: -> Message text.
;             Arg2: -> Title text.
; Return:     eax = 0 on failure.
; Notes:      This function uses WTSSendMessage to communicate from a service context to a
;             user session. The call is non-blocking and returns immediately.
; --------------------------------------------------------------------------------------------------

ServiceSendUserNotification proc uses xbx xdi, pText:PSTRING, pTitle:PSTRING
  local dSessionId:DWORD, dResponse:DWORD
  local dTextSize:DWORD, dTitleSize:DWORD

  ;Retrieve the session ID of the active console session
  ;This corresponds to the user currently logged on at the physical console
  invoke WTSGetActiveConsoleSessionId

  ;Validate the returned session ID
  ;A value of 0FFFFFFFFh indicates that no active session was found
  .if eax != 0FFFFFFFFh
    mov dSessionId, eax

    ;Determine the size of the message and title strings in bytes
    mov dTextSize,  $32($invoke(StrSize, pText))
    mov dTitleSize, $32($invoke(StrSize, pTitle))

    ;Send a message box to the specified user session
    invoke WTSSendMessage, \
           0, \                                         ;WTS_CURRENT_SERVER_HANDLE
           dSessionId, \                                ;Target session ID
           pTitle, \                                    ;Message box title
           dTitleSize, \                                ;Title length in bytes
           pText, \                                     ;Message text
           dTextSize, \                                 ;Text length in bytes
           MB_OK or MB_ICONINFORMATION, \               ;Message box style
           0, \                                         ;Timeout in seconds (non-blocking)
           addr dResponse, \                            ;Receives user response, if any
           FALSE                                        ;Do not wait for user input
  .endif

  ret                                                   ;Return to caller
ServiceSendUserNotification endp

; --------------------------------------------------------------------------------------------------
; Method:     Service1.PipeListen
; Purpose:    Disconnect the current client of a pipe instance, if any, and wait asynchronously for
;             the next one.
; Arguments:  Arg1: -> PIPE_INSTANCE.
; Return:     Nothing.

Method Service1.PipeListen, uses xdi, pInstance:POINTER
  mov xdi, pInstance
  mov [xdi].PIPE_INSTANCE.dState, PIPE_STATE_CONNECT
  .repeat
    invoke DisconnectNamedPipe, [xdi].PIPE_INSTANCE.hPipe
    invoke ConnectNamedPipe, [xdi].PIPE_INSTANCE.hPipe, addr [xdi].PIPE_INSTANCE.Ovl
    .break .if eax != FALSE
    invoke GetLastError
    .if eax == ERROR_PIPE_CONNECTED                     ;The client was faster
      invoke SetEvent, [xdi].PIPE_INSTANCE.Ovl.hEvent   ;Handle it in the main loop
      .break
    .endif
  .until eax != ERROR_NO_DATA                           ;Client already gone => try again
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Service1.PipeStart
; Purpose:    Start an asynchronous read or write operation on a pipe instance. Its completion is
;             always signaled through the event, even if the operation completes immediately.
; Arguments:  Arg1: -> PIPE_INSTANCE.
;             Arg2: PIPE_STATE_READ or PIPE_STATE_WRITE.
; Return:     Nothing.

Method Service1.PipeStart, uses xdi xsi, pInstance:POINTER, dState:DWORD
  SetObject xsi
  mov xdi, pInstance
  mrm [xdi].PIPE_INSTANCE.dState, dState, eax
  .if eax == PIPE_STATE_READ
    invoke ReadFile, [xdi].PIPE_INSTANCE.hPipe, addr [xdi].PIPE_INSTANCE.dCommand, sizeof DWORD, \
                     NULL, addr [xdi].PIPE_INSTANCE.Ovl
  .else
    invoke WriteFile, [xdi].PIPE_INSTANCE.hPipe, addr [xdi].PIPE_INSTANCE.dCommand, sizeof DWORD, \
                      NULL, addr [xdi].PIPE_INSTANCE.Ovl
  .endif
  .if eax == FALSE
    invoke GetLastError
    .if eax != ERROR_IO_PENDING                         ;Client gone or message too long
      OCall xsi.PipeListen, xdi
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Service1.Run
; Purpose:    Main worker thread of Service1
;             - Creates multiple asynchronous named pipes for concurrent clients
;             - Monitors pipe events and the service stop event
;             - Handles client commands(PING, STOP, QUERYSTATE, NOTIFICATION) asynchronously
;             - Sends responses to clients and re-arms pipes for new connections
;             - Updates service status to the Service Control Manager(SCM)
; Arguments:  None.
; Return:     Nothing.
; Notes:      Each pipe instance goes through the states CONNECT => READ => WRITE => READ ...
;             The thread only waits in the main loop, so an idle client does not block the others.
;             A pipe is disconnected after the client has closed its side, because
;             DisconnectNamedPipe discards a response that has not been read yet.

Method Service1.Run, uses xbx xdi xsi
  local dSize:DWORD, dError:DWORD
  local pSecDesc:PSECURITY_DESCRIPTOR, SecAttr:SECURITY_ATTRIBUTES ;Security descriptor for pipes
  local Instances[MAX_PIPE_INSTANCES]:PIPE_INSTANCE
  local EventHandleArray[1 + MAX_PIPE_INSTANCES]:HANDLE ;Array of events(pipes+stop)

  DbgText "Service1.Run"                                ;Debug trace
  SetObject xsi                                         ;Set the object context
  mov dError, NO_ERROR
  invoke MemZero, addr Instances, sizeof Instances
  invoke MemZero, addr EventHandleArray, sizeof EventHandleArray

  ;Convert SDDL string to security descriptor for pipe access
  mov pSecDesc, NULL
  invoke ConvertStringSecurityDescriptorToSecurityDescriptor, addr cSDDL, SDDL_REVISION_1, \
                                                              addr pSecDesc, 0
  .if eax == FALSE
    mov dError, $32($invoke(GetLastError))
  .endif
  mov SecAttr.nLength, sizeof SecAttr                   ;Set size of SECURITY_ATTRIBUTES
  m2m SecAttr.lpSecurityDescriptor, pSecDesc, xax       ;Assign security descriptor
  mov SecAttr.bInheritHandle, FALSE                     ;Pipe handles are not inheritable

  ;Loop: create MAX_PIPE_INSTANCES named pipes
  xor ebx, ebx                                          ;Pipe instance counter
  lea xdi, Instances                                    ;xdi -> PIPE_INSTANCE
  .while ebx < MAX_PIPE_INSTANCES && dError == NO_ERROR
    invoke CreateNamedPipe, [xsi].pPipeName, \
                            PIPE_ACCESS_DUPLEX or FILE_FLAG_OVERLAPPED, \
                            PIPE_TYPE_MESSAGE or PIPE_READMODE_MESSAGE, \
                            MAX_PIPE_INSTANCES, PIPE_BUFFER_SIZE, PIPE_BUFFER_SIZE, \
                            0, addr SecAttr
    .if xax != INVALID_HANDLE_VALUE
      mov [xdi].PIPE_INSTANCE.hPipe, xax                ;Save pipe handle
      invoke CreateEvent, NULL, TRUE, FALSE, NULL       ;Create manual-reset event
      mov [xdi].PIPE_INSTANCE.Ovl.hEvent, xax
      mov EventHandleArray[xbx*sizeof(HANDLE)], xax     ;Save event handle
    .else
      xor eax, eax
    .endif
    .if xax != 0
      OCall xsi.PipeListen, xdi                         ;Wait for the first client
    .else
      mov dError, $32($invoke(GetLastError))
    .endif
    add xdi, sizeof(PIPE_INSTANCE)
    inc ebx                                             ;Next pipe instance
  .endw

  invoke LocalFree, pSecDesc                            ;Free security descriptor

  .if dError == NO_ERROR
    ;Add stop event as the last event in array
    m2m EventHandleArray[MAX_PIPE_INSTANCES*sizeof(HANDLE)], [xsi].hStopEvent, xax

    ;Set service status: running and accepting stop/shutdown
    mov [xsi].Status.dwControlsAccepted, SERVICE_ACCEPT_STOP or SERVICE_ACCEPT_SHUTDOWN
    mov [xsi].Status.dwCurrentState, SERVICE_RUNNING
    invoke SetServiceStatus, [xsi].hServiceStatus, addr [xsi].Status

    ;Main loop: wait for stop event or pipe activity
    .while TRUE
      invoke WaitForMultipleObjects, MAX_PIPE_INSTANCES + 1, addr EventHandleArray, FALSE, INFINITE
      .if eax == WAIT_FAILED                            ;Exit on wait failure
        mov dError, $32($invoke(GetLastError))
        .break
      .endif
      .break .if eax == WAIT_OBJECT_0 + MAX_PIPE_INSTANCES  ;Stop event triggered

      ;Get the pipe instance that completed its pending operation
      mov ecx, sizeof(PIPE_INSTANCE)
      mul ecx
      lea xdi, Instances
      add xdi, xax
      invoke GetOverlappedResult, [xdi].PIPE_INSTANCE.hPipe, addr [xdi].PIPE_INSTANCE.Ovl, \
                                  addr dSize, FALSE
      mov ebx, eax                                      ;ebx = FALSE if the operation failed
      invoke ResetEvent, [xdi].PIPE_INSTANCE.Ovl.hEvent

      mov eax, [xdi].PIPE_INSTANCE.dState
      .if ebx == FALSE
        OCall xsi.PipeListen, xdi                       ;Client gone, wait for the next one
      .elseif eax != PIPE_STATE_READ
        OCall xsi.PipeStart, xdi, PIPE_STATE_READ       ;Connected or response sent
      .elseif dSize != sizeof DWORD
        OCall xsi.PipeListen, xdi                       ;Malformed message
      .else
        ;Process command received via pipe
        mov eax, [xdi].PIPE_INSTANCE.dCommand
        .if eax == CMD_PING
          mov ebx, 100                                  ;PING response
        .elseif eax == CMD_STOP
          mov ebx, 200                                  ;STOP response
        .elseif eax == CMD_QUERYSTATE
          mov ebx, [xsi].Status.dwCurrentState          ;Return current state
        .elseif eax == CMD_NOTIFICATION
          invoke ServiceSendUserNotification, $OfsCStr("Service received a CMD_NOTIFICATION"), \
                                              $OfsCStr("ObjAsm Service - 1")
          mov ebx, 400                                  ;NOTIFICATION response
        .else
          xor ebx, ebx
        .endif
        m2m dSize, [xdi].PIPE_INSTANCE.dCommand, eax    ;Remember the command
        mov [xdi].PIPE_INSTANCE.dCommand, ebx
        OCall xsi.PipeStart, xdi, PIPE_STATE_WRITE      ;Send response
        .if dSize == CMD_STOP
          invoke SetEvent, [xsi].hStopEvent             ;Signal stop, the response is on its way
        .endif
      .endif
    .endw
  .endif

  ;Loop: cancel pending operations and close all handles
  ;The OVERLAPPED structures are on the stack, so no operation may be pending on exit.
  ;The pipes are not disconnected, so that a client can still read its last response.
  xor ebx, ebx
  lea xdi, Instances
  .while ebx < MAX_PIPE_INSTANCES
    .if [xdi].PIPE_INSTANCE.hPipe != 0
      .if [xdi].PIPE_INSTANCE.Ovl.hEvent != 0
        invoke CancelIoEx, [xdi].PIPE_INSTANCE.hPipe, NULL
        invoke GetOverlappedResult, [xdi].PIPE_INSTANCE.hPipe, addr [xdi].PIPE_INSTANCE.Ovl, \
                                    addr dSize, TRUE
        invoke CloseHandle, [xdi].PIPE_INSTANCE.Ovl.hEvent  ;Close Event
      .endif
      invoke CloseHandle, [xdi].PIPE_INSTANCE.hPipe     ;Close pipe
    .endif
    add xdi, sizeof(PIPE_INSTANCE)
    inc ebx
  .endw

  OCall xsi.Done                                        ;Signal service completion

  ;Set service status to stopped
  m2m [xsi].Status.dwWin32ExitCode, dError, eax
  mov [xsi].Status.dwControlsAccepted, 0
  mov [xsi].Status.dwCurrentState, SERVICE_STOPPED
  invoke SetServiceStatus, [xsi].hServiceStatus, addr [xsi].Status
  DbgText "Service1.Run Exit"                           ;Debug trace
MethodEnd

;---------------------------------------------------------------------------------------------------
; Method:     Service1.Startup
; Purpose:    Initialize Service1 metadata
; Arguments:  None
; Return:     Nothing

Method Service1.Startup
  SetObject xcx                                         ;Load Service1 object pointer
  m2m [xcx].pName, offset cServiceName1, xax            ;Assign internal service name
  m2m [xcx].pDisp, offset cServiceDisp1, xdx            ;Assign display name
  m2m [xcx].pDesc, offset cServiceDesc1, xax            ;Assign description string
  m2m [xcx].pPipeName, offset cPipeName1, xax           ;Assign pipe name string
MethodEnd


; ==================================================================================================
; Service2 Implementation
; ==================================================================================================

;---------------------------------------------------------------------------------------------------
; Method:     Service2.Run
; Purpose:    Main worker thread of Service2
;             - Logs activity periodically.
;             - Monitors stop event and exits when triggered.
; Arguments:  None.
; Return:     Nothing.

Method Service2.Run, uses xbx xsi
  DbgText "Service2.Run"                                ;Debug trace
  SetObject xsi                                         ;Load object pointer
  mov [xsi].Status.dwControlsAccepted, SERVICE_ACCEPT_STOP or SERVICE_ACCEPT_PAUSE_CONTINUE or \
                                       SERVICE_ACCEPT_PRESHUTDOWN or SERVICE_ACCEPT_SHUTDOWN
                                                        ;Declare accepted controls
  mov [xsi].Status.dwCurrentState, SERVICE_RUNNING      ;Service running
  invoke SetServiceStatus, [xsi].hServiceStatus, addr [xsi].Status    ;Notify SCM

  .while TRUE
    invoke WaitForSingleObject, [xsi].hRunEvent, INFINITE ;Wait here while paused
    invoke WaitForSingleObject, [xsi].hStopEvent, 1000  ;Poll stop event
    mov ebx, eax
    invoke LogServiceMessage, $OfsCStrA("Service2.Run was here...")  ;Log message
    .continue .if ebx == WAIT_TIMEOUT                   ;Continue if timeout
    .break                                              ;Exit loop
  .endw

  OCall xsi.Done                                        ;Signal service completion

  mov [xsi].Status.dwControlsAccepted, SERVICE_ACCEPT_PRESHUTDOWN or SERVICE_ACCEPT_SHUTDOWN
                                                        ;Limit accepted controls
  mov [xsi].Status.dwCurrentState, SERVICE_STOPPED      ;Service stopped
  invoke SetServiceStatus, [xsi].hServiceStatus, addr [xsi].Status  ;Notify SCM
  DbgText "Service2.Run Exit"                           ;Debug trace
MethodEnd

;---------------------------------------------------------------------------------------------------
; Method:     Service2.Startup
; Purpose:    Initialize Service2 metadata.
; Arguments:  None.
; Return:     Nothing.

Method Service2.Startup
  SetObject xcx                                         ;Load Service2 object pointer
  m2m [xcx].pName, offset cServiceName2, xax            ;Assign internal service name
  m2m [xcx].pDisp, offset cServiceDisp2, xdx            ;Assign display name
  m2m [xcx].pDesc, offset cServiceDesc2, xax            ;Assign description string
MethodEnd
