; ==================================================================================================
; Title:      DatabaseRelational.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm GUI example of the relational layer of the Database cluster: DB_Database
;             (catalog, keys, relations, front door, transactions) and DB_Join.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;             - The database lives in %TEMP%\DatabaseRelational\ShopDb. It is created with sample
;               data on the first start and opened again on the next starts. "Reset sample data"
;               creates it again.
;             - Customers -> Orders -> OrderItems <- Products. The orders of the selected customer
;               and the items of the selected order are the results of joins over the relations.
;             - Every change goes through the front door of DB_Database. Without an explicit
;               transaction, each change runs in its own transaction. A refused key check leaves an
;               explicit transaction open; a failure while a change is applied (e.g. a restricted
;               delete) rolls the whole transaction back.
;             - Add DEBUG(WND) to SysSetup to see the error reports of the library in the
;               DebugCenter.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU)        ;Load OOP files and OS related objects

% include &MacPath&fMath.inc
% include &MacPath&ConstDiv.inc
% include &MacPath&QuadWord.inc
% include &IncPath&Windows\CommCtrl.inc
% include &IncPath&Windows\shlwapi.inc
% include &IncPath&Windows\richedit.inc

% includelib &LibPath&Windows\Comctl32.lib
% includelib &LibPath&Windows\shell32.lib
% includelib &LibPath&Windows\shlwapi.lib

;Load or build the following objects
MakeObjects Primer, Stream, DiskStream
MakeObjects Collection, DataCollection, SortedCollection
MakeObjects WinPrimer, Window, Dialog, DialogModal, DialogProgress  ;Database.inc uses TaskStatus
MakeObjects WinApp, DlgApp
LoadObjects Database                                    ;Database.lib with the relational layer

include DatabaseRelational_Globals.inc                  ;Fields, IDs, strings
include DatabaseRelational_Tools.inc                    ;Record and control helpers
include DatabaseRelational_Main.inc                     ;Application object

.code
start proc                                              ;Program entry point
  SysInit                                               ;Runtime initialization of OOP model
  DbgClearAll
  invoke InitCommonControls

  OCall $ObjTmpl(Application)::Application.Init         ;Initialize application
  OCall $ObjTmpl(Application)::Application.Run          ;Execute application
  OCall $ObjTmpl(Application)::Application.Done         ;Finalize application

  SysDone                                               ;Runtime finalization of the OOP model
  invoke ExitProcess, 0                                 ;Exit program returning 0 to the OS
start endp

end
