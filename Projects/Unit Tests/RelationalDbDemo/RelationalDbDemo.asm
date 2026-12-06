; ==================================================================================================
; Title:      RelationalDbDemo.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    Console demo of the relational layer of the ObjAsm Database cluster: DB_Database
;             (catalog, keys, relations, front door, transactions), DB_Join and DB_Query.StartRange.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;             - Everything is created in %TEMP%\RelationalDbDemo, which is emptied at start. The
;               output is also written to %TEMP%\RelationalDbDemo\demo_output.txt.
;             - The exit code is the number of results that differ from the expected ones (0 = OK).
;             - MakeObjects compiles the Database cluster from its sources. Use it instead of
;               LoadObjects as long as Database.lib does not contain the relational layer.
;             - Add DEBUG(WND) to SysSetup to see the error reports of the library objects in the
;               DebugCenter. The refused operations of this demo are reported there too.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, CON64, WIDE_STRING, CPU(SSE2, FPU)        ;Load OOP files and OS related objects

% include &MacPath&fMath.inc
% include &MacPath&ConstDiv.inc
% include &MacPath&QuadWord.inc
% include &IncPath&Windows\tlhelp32.inc
% include &IncPath&Windows\shlwapi.inc
% include &IncPath&Windows\CommCtrl.inc
% include &IncPath&Windows\richedit.inc

% includelib &LibPath&Windows\shell32.lib
% includelib &LibPath&Windows\shlwapi.lib

;Load or build the following objects
MakeObjects Primer, Stream, DiskStream, ConsoleApp
MakeObjects Collection, DataCollection, SortedCollection
MakeObjects WinPrimer, Window, Dialog, DialogModal, DialogProgress  ;Database.inc uses TaskStatus
MakeObjects Database                                    ;Database.inc + Closed Source\DB_*.inc

include RelationalDbDemo_Globals.inc                    ;Fields, strings, output macros
include RelationalDbDemo_Main.inc                       ;Application object: demo steps
include RelationalDbDemo_Tools.inc                      ;Record helpers and output methods

start proc                                              ;Program entry point
  local dExitCode:DWORD

  SysInit                                               ;Runtime initialization of OOP model
  DbgClearAll

  OCall $ObjTmpl(Application)::Application.Init, NULL   ;Initialize application
  OCall $ObjTmpl(Application)::Application.Run          ;Execute application
  mov dExitCode, eax                                    ;Done overwrites eax
  OCall $ObjTmpl(Application)::Application.Done         ;Finalize application

  SysDone                                               ;Runtime finalization of the OOP model
  invoke ExitProcess, dExitCode
start endp

end
