; ==================================================================================================
; Title:      LuaHost.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm Lua Host Application.
; Notes:      Version C.1.0, November 2023
;               - Initial release.
;             Version C.1.1, December 2026
;               - Review fixes: Lua state closed, thread handling, UTF8 (RichEdit20W), Save,
;                 error messages, print redirected, os.exit removed.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc
SysSetup OOP, WIN32, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND);, RESGUARD)

% include &IncPath&Windows\Shlwapi.inc
% include &IncPath&Windows\Richedit.inc
% include &IncPath&Windows\CommCtrl.inc
% include &IncPath&Lua\luaconf551.inc
% include &IncPath&Lua\lua551.inc
% include &IncPath&Lua\lualib551.inc
% include &IncPath&Lua\lauxlib551.inc
% include &IncPath&Lua\LuaStatic551.inc           ;Static Lua library, no DLL needed

% includelib &LibPath&Windows\Comctl32.lib
% includelib &LibPath&Windows\Shell32.lib
% includelib &LibPath&Windows\Comdlg32.lib
% includelib &LibPath&Windows\Shlwapi.lib

;Load or build the following objects
MakeObjects Primer, Stream
MakeObjects WinPrimer, Window, Button, Hyperlink
MakeObjects Dialog, DialogModal, DialogAbout
MakeObjects WinControl, FlipBox, Splitter
MakeObjects LuaHost


.code
include LuaHost_Globals.inc
include LuaHost_Routines.inc
include LuaHost_Main.inc

start proc uses xbx
  SysInit

  DbgClearAll
  ResGuard_Start
  ResGuard_Version

  invoke InitCommonControls
  mov xbx, $invoke(LoadLibrary, $OfsCStr("RichEd20.dll"))

  OCall $ObjTmpl(Application)::Application.Init
  OCall $ObjTmpl(Application)::Application.Show
  OCall $ObjTmpl(Application)::Application.Done

  invoke FreeLibrary, xbx

  ResGuard_Show
  ResGuard_Stop

  SysDone
  invoke ExitProcess, 0
start endp

end
