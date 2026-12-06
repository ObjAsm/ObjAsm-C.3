; ==================================================================================================
; Title:      DatabaseTestRunner.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm Database library test application.
; Notes:      Version C.1.0, November 2026
;               - Initial release, modeled on ObjMemLibTestRunner.
;             - Results are written to the debug window (DEBUG(WND)). The summary is also shown in
;               the main window title.
;             - DB_FROM_SOURCE = TRUE compiles the Database cluster from its current sources
;               (Code\Objects\Database.inc + Closed Source\DB_*.inc), so the latest fixes are
;               tested without rebuilding Database.lib. Set it to FALSE to test the prebuilt
;               library instead.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU), DEBUG(WND) ;Load OOP files and OS related objects

% include &MacPath&fMath.inc
% include &MacPath&ConstDiv.inc
% include &MacPath&QuadWord.inc
% include &IncPath&Windows\shlwapi.inc
% include &IncPath&Windows\CommCtrl.inc
% include &IncPath&Windows\richedit.inc

% includelib &LibPath&Windows\shell32.lib
% includelib &LibPath&Windows\shlwapi.lib
% includelib &LibPath&Windows\Comctl32.lib

;Load or build the following objects
MakeObjects Primer, Stream, DiskStream
MakeObjects Collection, DataCollection, SortedCollection
MakeObjects WinPrimer, Button, Hyperlink
MakeObjects Window, Dialog, DialogModal, DialogAbout, DialogProgress
MakeObjects WinApp, SdiApp

MakeObjects Database                                    ;Database.inc + Closed Source\DB_*.inc

include TestFunctions.inc

include DatabaseTestRunner_Globals.inc                  ;Application globals
include DatabaseTestRunner_Main.inc                     ;Application object

start proc                                              ;Program entry point
  SysInit                                               ;Runtime initialization of OOP model
  DbgClearAll

  OCall $ObjTmpl(Application)::Application.Init         ;Initialize application
  OCall $ObjTmpl(Application)::Application.Run          ;Execute application
  OCall $ObjTmpl(Application)::Application.Done         ;Finalize application

  SysDone                                               ;Runtime finalization of the OOP model
  invoke ExitProcess, 0                                 ;Exit program returning 0 to the OS
start endp

end
