; ==================================================================================================
; Title:      LuaHost.inc
; Author:     G. Friedrich
; Version:    C.1.2
; Purpose:    ObjAsm support of Lua Host objects.
; Notes:      Version C.1.0, November 2023
;               - Initial release.
;             Version C.1.1 June 2025
;               - Caller has to dispose the script string.
;               - Run/Execute changed.
;             Version C.1.2 December 2026
;               - The Lua state is closed after execution.
;               - The thread handle is owned by the caller thread (Start/Done), not by the worker.
;               - Done stops a running script and keeps processing sent messages while waiting.
;               - Start returns TRUE/FALSE.
;               - The error message of a failed script is kept in pErrorMsg.
;               - -> LuaHost is stored in the Lua extra space instead of the global "pLuaHost".
;               - LHF_SCRIPT_RUNNING flag.
; ==================================================================================================


;Lua Host Messages we use to communicate with the main application
LHM_SCRIPT_FINISHED equ WM_USER + 10

;Lua Host Flags
LHF_SCRIPT_STOP     equ BIT00                           ;Set by Stop, checked by the line hook
LHF_SCRIPT_RUNNING  equ BIT01                           ;Set by Start, cleared by the worker

; --------------------------------------------------------------------------------------------------
; Macro:      LuaHost_FromState
; Purpose:    Load the -> LuaHost that owns a lua_State (stored in the Lua extra space).
; Arguments:  Arg1: Destination register.
;             Arg2: -> lua_State (register or memory).
; Notes:      - LUA_EXTRASPACE = sizeof(void*) (default luaconf.h). Coroutines receive a copy.

LuaHost_FromState macro RegDst:req, pState:req
  mov RegDst, pState
  mov RegDst, [RegDst - sizeof POINTER]
endm

; --------------------------------------------------------------------------------------------------
; Object:     LuaHost
; Purpose:    Implement a host container object for the Lua engine.
; Links:      https://www.lua.org/
; Notes:      - The Lua engine runs in its own thread, which is started with the Start method.
;               This allows the engine to be used without freezing the GUI.
;             - When the script has finished, LHM_SCRIPT_FINISHED is posted to the owner window
;               with wParam = Lua result code and lParam = pScript. The error message, if any,
;               is in pErrorMsg (UTF8) until the next Start/Run or Done.

Object LuaHost, LuaHostID, Streamable
  RedefineMethod    Done
  VirtualMethod     Execute
  VirtualMethod     Run,              PSTRINGA
  VirtualMethod     Start,            PSTRINGA
  VirtualMethod     Stop
  DynamicMethod     ScriptInit,       Plua_State

  DefineVariable    hThread,          HANDLE,       0
  DefineVariable    dFlags,           DWORD,        0
  DefineVariable    pScript,          PSTRINGA,     NULL
  DefineVariable    pErrorMsg,        PSTRINGA,     NULL  ;UTF8 error message of the last run
ObjectEnd



; ==================================================================================================

if IMPLEMENT

; ==================================================================================================
;    LuaHost implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     lua_HookProc
; Purpose:    Control Lua instruction flow to implement a "Stop" function.
; Arguments:  Arg1: -> lua_State
;             Arg2: -> lua_Debug
; Return:     Nothing.

lua_HookProc proc pLuaState:ptr lua_State, plua_Debug:ptr lua_Debug
  LuaHost_FromState xax, pLuaState                      ;-> LuaHost
  .if xax != NULL
    .ifBitSet [xax].$Obj(LuaHost).dFlags, LHF_SCRIPT_STOP
      invoke lua_pushstring, pLuaState, $OfsCStrA("STOP")
      invoke lua_error, pLuaState
    .endif
  .endif
  xor eax, eax
  ret
lua_HookProc endp

; --------------------------------------------------------------------------------------------------
; Method:     LuaHost.Done
; Purpose:    Finalize the Script engine object.
; Arguments:  None.
; Return:     Nothing.

Method LuaHost.Done, uses xbx xsi
  local dTimeLeft:DWORD, Msg:MSG

;  DbgText "LuaHost.Done"
  SetObject xsi
  .if [xsi].hThread != 0
    lock or [xsi].dFlags, LHF_SCRIPT_STOP               ;Ask a running script to stop
    invoke GetTickCount
    lea ebx, [eax + 4000]                               ;Wait max 4 secs
    .repeat
      invoke GetTickCount
      mov ecx, ebx
      sub ecx, eax
      .if SDWORD ptr ecx <= 0
        mov eax, WAIT_TIMEOUT
        .break
      .endif
      mov dTimeLeft, ecx
      ;The worker may be blocked in a SendMessage to this thread: process sent messages
      lea xdx, [xsi].hThread
      invoke MsgWaitForMultipleObjectsEx, 1, xdx, dTimeLeft, QS_SENDMESSAGE, MWMO_INPUTAVAILABLE
      .break .if eax != WAIT_OBJECT_0 + 1
      invoke PeekMessage, addr Msg, 0, 0, 0, PM_NOREMOVE ;Dispatches pending sent messages
    .until FALSE
    .if eax == WAIT_TIMEOUT
      DbgWarning "Script thread was forced to terminate; some resources may not be released."
      invoke TerminateThread, [xsi].hThread, -1
    .endif
    invoke CloseHandle, [xsi].hThread
    mov [xsi].hThread, 0
  .endif
  .if [xsi].pErrorMsg != NULL
    invoke StrDispose, [xsi].pErrorMsg
    mov [xsi].pErrorMsg, NULL
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     LuaHost.Execute
; Purpose:    Script worker (sync/async).
; Arguments:  None.
; Return:     eax = return value (Lua error code).

Method LuaHost.Execute, uses xbx xsi
  local dRetVal:DWORD

;  DbgText "LuaHost.Execute"
  SetObject xsi
  mov dRetVal, LUA_ERRMEM

  ;Initialize Lua & load libraries
  mov xbx, $invoke(luaL_newstate)                       ;Create a new interpreter instance
  .if xbx != NULL
    mov [xbx - sizeof POINTER], xsi                     ;Store -> LuaHost in the Lua extra space
    if LUA_VERSION_NUM ge 505                           ;Macro since Lua 5.5
      luaL_openlibs xbx                                 ;Load standard libraries
    else
      invoke luaL_openlibs, xbx                         ;Load standard libraries
    endif

    ;Set the call hook
    invoke lua_sethook, xbx, addr lua_HookProc, LUA_MASKLINE, 0  ;Call lua_HookProc on each line

    OCall xsi.ScriptInit, xbx                           ;Initialize the script environment
    .if eax == LUA_OK
      invoke luaL_loadstring, xbx, [xsi].pScript        ;Load the script chunk
      .if eax == LUA_OK
        invoke lua_pcallk, xbx, 0, LUA_MULTRET, 0, 0, NULL  ;Execute the script
      .endif
    .endif
    mov dRetVal, eax

    ;Keep the error message (on top of the stack) for the application
    .if eax != LUA_OK
      invoke lua_gettop, xbx
      .if SDWORD ptr eax > 0
        invoke lua_tolstring, xbx, -1, NULL
        .if xax != NULL
          mov [xsi].pErrorMsg, $invoke(StrNewA, xax)
        .endif
      .endif
    .endif

    invoke lua_close, xbx                               ;Release the interpreter
  .endif

  ;Inform the main Application that the script has finished and pass an result value
  lock and [xsi].dFlags, not LHF_SCRIPT_RUNNING
  mov xax, [xsi].pOwner
  invoke PostMessage, [xax].$Obj(WinPrimer).hWnd, LHM_SCRIPT_FINISHED, dRetVal, [xsi].pScript
  mov eax, dRetVal
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     LuaHost.Run
; Purpose:    Start synchronious script execution.
; Arguments:  Arg1: -> UTF8 stream containing the script to execute.
; Return:     eax = return value (Lua error code).

Method LuaHost.Run, uses xsi, pScript:PSTRINGA
;  DbgText "LuaHost.Run"
  SetObject xsi
  .if [xsi].pErrorMsg != NULL
    invoke StrDispose, [xsi].pErrorMsg
    mov [xsi].pErrorMsg, NULL
  .endif
  m2m [xsi].pScript, pScript, xax
  mov [xsi].dFlags, LHF_SCRIPT_RUNNING
  OCall xsi.Execute
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     LuaHost.ScriptInit
; Purpose:    Script custom initialization. Must be overwritten for customisation.
; Arguments:  Arg1: -> lua_State.
; Return:     eax = LUA_OK if succeeded, otherwise an error code.

Method LuaHost.ScriptInit,, plua_State:Plua_State
;  DbgText "LuaHost.ScriptInit"
  mov eax, LUA_OK
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     LuaHost.Start
; Purpose:    Start asynchronious script execution.
; Arguments:  Arg1: -> UTF8 stream containing the script to execute.
; Return:     eax = TRUE if the worker thread was started, otherwise FALSE.

Method LuaHost.Start, uses xsi, pScript:PSTRINGA
  DbgText "LuaHost.Start"
  SetObject xsi
  ;Release the handle of the previous run. Its worker only has to return after posting
  ;LHM_SCRIPT_FINISHED, so this wait is short.
  .if [xsi].hThread != 0
    invoke WaitForSingleObject, [xsi].hThread, 2000
    .if eax == WAIT_TIMEOUT
      DbgWarning "LuaHost.Start: the previous script is still running"
      xor eax, eax
      ExitMethod
    .endif
    invoke CloseHandle, [xsi].hThread
    mov [xsi].hThread, 0
  .endif
  .if [xsi].pErrorMsg != NULL
    invoke StrDispose, [xsi].pErrorMsg
    mov [xsi].pErrorMsg, NULL
  .endif

  m2m [xsi].pScript, pScript, xax
  mov [xsi].dFlags, LHF_SCRIPT_RUNNING                  ;Reset all other flags
  invoke CreateThread, NULL, 0, $MethodAddr(xsi::LuaHost.Execute), xsi, 0, NULL
  .if xax != 0
    mov [xsi].hThread, xax
    mov eax, TRUE
  .else
    mov [xsi].dFlags, 0
    mov [xsi].pScript, NULL                             ;The caller keeps ownership
    xor eax, eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     LuaHost.Stop
; Purpose:    Stop script execution.
; Arguments:  None.
; Return:     Nothing.
; Note:       A script blocked inside a C function (e.g. io.read) stops when it returns to Lua.

Method LuaHost.Stop
  DbgText "LuaHost.Stop"
  SetObject xcx
  lock or [xcx].dFlags, LHF_SCRIPT_STOP
MethodEnd

endif
