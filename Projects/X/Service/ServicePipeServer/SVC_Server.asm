; ==================================================================================================
; Title:      SVC_Server.asm
; Author:     G. Friedrich
; Version:    C.2.0
; Purpose:    ObjAsm application.
; Notes:      Version C.2.0
;               - Initial release.
;               - Implements a service host framework.
;               - Services can be managed via MMC (services.msc) with administrative privileges.
;               - In debug mode, start DebugCenter manually before the services launch.
;                 If not started, services may run noticeably slower.
;               - Instances of Service1 and Service2 are their own templates.
;               - To install the service (as admin):     SVC_Server install
;               - To uninstall the service (as admin):   SVC_Server uninstall
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Hint: If ObjAsmService.exe is running and blocking compilation, you can terminate it:
;       taskkill /F /IM ObjAsmService.exe
;         /F  => Forcefully terminates the process (even if it is busy or unresponsive)
;         /IM => Specifies the image name of the process to terminate
;       Use this command with care, as /F forcibly closes the process without saving state.
; --------------------------------------------------------------------------------------------------

WIN32_LEAN_AND_MEAN         equ 1                       ;Exclude rarely-used Windows headers
INTERNET_PROTOCOL_VERSION   equ 4                       ;Force IPv4 for WinInet

% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Load ObjAsm model + macros
;SysSetup OOP, WIN64, WIDE_STRING;, DEBUG(WND)           ;Alternative debug configuration
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU), DEBUG(NET, INFO, TRACE) ;Enable network / info / trace debugging
DBG_IP_ADDR textequ <"localhost">                       ;Debug target address
DBG_IP_PORT textequ <8080>                              ;Debug target port

% includelib &LibPath&Windows\shell32.lib               ;Shell API library
% includelib &LibPath&Windows\Wininet.lib               ;WinInet networking
% includelib &LibPath&Windows\Advapi32.lib
% includelib &LibPath&Windows\Wtsapi32.lib

;% include &MacPath&fMath.inc                            ;Floating-point math macros
% include &IncPath&Windows\ShellApi.inc                 ;Shell API declarations
% include &IncPath&Windows\wininet.inc                  ;WinInet declarations

;Load or build the following objects:
MakeObjects Primer, Stream, Service                     ;Include required ObjAsm objects

include SVC_Server_Globals.inc                          ;Global constants / data
include SVC_Server_Main.inc                             ;Services implementation


; ==================================================================================================
;    Service Host implementation
; ==================================================================================================

;SCM service entry:
;  SCM already parsed arguments. Do NOT call GetCommandLineW!
;  This thunk is only called when SCM starts the service.

align ALIGN_CODE
ServiceMainThunk proc uses xbx dArgC:DWORD, pArgV:POINTER
  mov xax, pArgV                                        ;Get argv array
  mov xbx, PSTRINGW ptr [xax]                           ;xbx -> argv[0]
  invoke StrCompW, xbx, $ObjTmpl(Service1).pName        ;Compare argv[0] with Service1 name
  .if eax == 0
    OCall $ObjTmpl(Service1)::Service1.Init, dArgC, pArgV   ;Initialize Service1 instance
  .else
    invoke StrCompW, xbx, $ObjTmpl(Service2).pName      ;Compare argv[0] with Service2 name
    .if eax == 0
      OCall $ObjTmpl(Service2)::Service2.Init, dArgC, pArgV ;Initialize Service2 instance
    .endif
  .endif
  ret                                                   ;Return to SCM
ServiceMainThunk endp                                   ;End service entry thunk


;Process entry point:

align ALIGN_CODE
start proc uses xbx
  local dArgCount:DWORD                                 ;Argument count

  SysInit                                               ;Initialize ObjAsm runtime
;  DbgClear "SVC_TEMPLATE"                               ;Clear debug output
  DbgText "Service called"                              ;Debug trace
  invoke OpenServiceLogFile, offset cLogFileName        ;Open Log-File for writing

  mov xbx, $invoke(GetCommandLineW)                     ;Get full command line
  invoke CommandLineToArgvW, xbx, addr dArgCount        ;Parse arguments into argv[]
  .if dArgCount < 2                                     ;No arguments => SCM start
    xor ebx, ebx                                        ;Assume success
    invoke StartServiceCtrlDispatcher, offset ServiceHostTable  ;Connect process to SCM
    .if eax == 0
      mov ebx, $32($invoke(GetLastError))               ;1063 if not started by SCM
    .endif
  .else
    add xax, sizeof(PSTRINGW)                           ;Skip executable name
    mov xbx, PSTRINGW ptr [xax]                         ;xbx -> first argument
    invoke StrCompW, xbx, offset cInstallCmd            ;Check for "install" command
    .if eax == 0
      OCall $ObjTmpl(Service1)::Service1.Install        ;Install Service1
      mov ebx, eax
      .if eax == 0 || eax == ERROR_SERVICE_EXISTS
        OCall $ObjTmpl(Service2)::Service2.Install      ;Install Service2
        .if eax != 0
          mov ebx, eax                                  ;Propagate result
        .endif
      .endif
    .else
      invoke StrCompW, xbx, offset cUninstallCmd        ;Check for "uninstall" command
      .if eax == 0
        OCall $ObjTmpl(Service1)::Service1.Uninstall    ;Remove Service1
        mov ebx, eax
        .if eax == 0 || eax == ERROR_SERVICE_DOES_NOT_EXIST
          OCall $ObjTmpl(Service2)::Service2.Uninstall  ;Remove Service2
          .if eax != 0
            mov ebx, eax                                ;Propagate result
          .endif
        .endif
      .else
        mov ebx, 2                                      ;Invalid argument
      .endif
    .endif
  .endif

  invoke CloseServiceLogFile                            ;Close Log-File
  SysDone                                               ;Finalize ObjAsm runtime
  invoke ExitProcess, ebx                               ;Exit process with return code
start endp                                              ;End entry point

end                                                     ;End module
