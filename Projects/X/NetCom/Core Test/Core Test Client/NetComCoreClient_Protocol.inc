; ==================================================================================================
; Title:      NetComCoreClient_Protocol.inc
; Author:     G. Friedrich
; Version:    See NetComCoreClient.asm
; Purpose:    NetCom Client Application.
; ==================================================================================================


Object NetComCoreClientProtocol,, NetComProtocol
  RedefineMethod  Init,               POINTER                     ;-> Owner object (Application)
  RedefineMethod  OnClosed,           $ObjPtr(NetComConnection)
  RedefineMethod  OnConnected,        $ObjPtr(NetComConnection)
  RedefineMethod  OnDisconnected,     $ObjPtr(NetComConnection), DWORD, DWORD
  RedefineMethod  OnError,            $ObjPtr(NetComConnection), PIOJOB, DWORD

  DefineVariable  ClientLocalAddr,    NETCOMADDR, {AF_INETX, 0}   ;Setup Server IP + Port
  DefineVariable  ServerRemoteAddr,   NETCOMADDR, {AF_INETX, DEFAULT_SERVER_LISTENING_PORT}
ObjectEnd


; ==================================================================================================

if IMPLEMENT

; ==================================================================================================
;    NetComCoreClientProtocol implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     NetComCoreClientProtocol.Init
; Purpose:    Initializes this object.
; Arguments:  Arg1: -> Owner object.
; Return:     Nothing.

Method NetComCoreClientProtocol.Init, uses xsi, pOwner:POINTER
  SetObject xsi
  ACall xsi.Init, pOwner                                ;Initializes the BlackList too
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     NetComCoreClientProtocol.OnClosed
; Purpose:    A client session has, for whatever reason, been terminated.
;             You can override this, perhaps to release extra per client/task resources.
; Arguments:  Arg1: -> NetComConnection.
; Return:     Nothing.

Method NetComCoreClientProtocol.OnClosed, uses xbx xsi, pConnection:$ObjPtr(NetComConnection)
;  DbgHex pConnection, "NetComCoreClientProtocol.OnClose", "&PROTOCOL_WND_NAME"
  SetObject xsi
  mov xbx, [xsi].pOwner
  mov xcx, pConnection
  .ifBitSet [xcx].$Obj(NetComConnection).dFlags, NCC_CONNECTED
    mov eax, -1
    lock xadd [xbx].$Obj(NetComCoreClient).SndDlg.dOpenConns, eax
    .if eax == 1                                        ;This was the last open connection
      mov xax, [xbx].$Obj(NetComCoreClient).SndDlg.hWnd
      .if xax != 0
        invoke PostMessage, xax, WM_COMMAND, IDC_CTLS_ENABLE, TRUE
      .endif
    .endif
  .endif
  ACall xsi.OnClosed, pConnection
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     NetComCoreClientProtocol.OnConnected
; Purpose:    An outbound connection attempt has completed. When you override this method in a
;             derived object, you should check the value of dError parameter to determine whether
;             the connection succeeded, and possibly queue the first send operation.
;             dError will contain NULL for success, or it will contain a socket error code.
; Arguments:  Arg1: -> NetComConnection.
; Return:     Nothing.

Method NetComCoreClientProtocol.OnConnected, uses xsi, pConnection:$ObjPtr(NetComConnection)
;  DbgHex pConnection, "NetComCoreClientProtocol.OnConnect", "&PROTOCOL_WND_NAME"
  SetObject xsi
  mov xax, [xsi].pOwner
  lock inc [xax].$Obj(NetComCoreClient).SndDlg.dOpenConns   ;Controls were disabled on Connect
  ACall xsi.OnConnected, pConnection
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     NetComCoreClientProtocol.OnDisconnected
; Purpose:    An established connection has been disconnected.
; Arguments:  Arg1: -> NetComConnection.
;             Arg2: Disconnect direction = SD_SEND/SD_RECEIVE/SD_BOTH
;             Arg3: Operation result.
; Return:     Nothing.

Method NetComCoreClientProtocol.OnDisconnected, uses xsi, pConnection:$ObjPtr(NetComConnection), \
                                                          dDirection:DWORD, dResult:DWORD
;  DbgHex pConnection, "NetComCoreClientProtocol.OnDisconnect", "&PROTOCOL_WND_NAME"
  SetObject xsi
  ACall xsi.OnDisconnected, pConnection, dDirection, dResult
  ;If the server has closed the connection, close it here too. The controls are enabled in
  ;OnClosed, when the last connection is closed.
  mov xcx, pConnection
  .ifBitSet [xcx].$Obj(NetComConnection).dFlags, NCC_SHUTDOWN_SND_REMOTE
    OCall xcx::NetComConnection.QueueDestroy
    OCall pConnection::NetComConnection.Close, FALSE
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     NetComCoreClientProtocol.OnError
; Purpose:    Error notification handler.
; Arguments:  Arg1: -> NetComConnection.
;             Arg2: -> IOSockJob.
;             Arg3: Error code.
; Return:     eax = Command.

Method NetComCoreClientProtocol.OnError, uses xbx xsi, pConnection:$ObjPtr(NetComConnection), \
                                                       pIOSockJob:PIOJOB, dError:DWORD
;  DbgHex pConnection, "NetComCoreClientProtocol.OnError", "&PROTOCOL_WND_NAME"
  SetObject xsi
  mov xbx, [xsi].pOwner
  .ifBitClr [xbx].$Obj(NetComCoreClient).SndDlg.dFlags, SDF_ERROR
    BitSet [xbx].$Obj(NetComCoreClient).SndDlg.dFlags, SDF_ERROR
    mov xax, [xbx].$Obj(NetComCoreClient).SndDlg.hWnd
    .if xax != 0
      invoke PostMessage, xax, WM_COMMAND, IDC_CTLS_ENABLE, TRUE
    .endif
  .endif
  ACall xsi.OnError, pConnection, pIOSockJob, dError
MethodEnd

endif