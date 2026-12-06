; ==================================================================================================
; Title:      WordHost.asm
; Author:     G. Friedrich
; Version:    1.0.1
; Purpose:    ObjAsm Word Host Application.
; Notes:      Version 1.0.0, October 2017
;               - Initial release.
;             Version 1.0.1, December 2026
;               - CoInitialize and WordHost.Init results checked.
;               - Error messages name the failing step.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, NUI64, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND)           ;Load OOP files and OS related objects

% include &MacPath&BStrings.inc                         ;BSTR support
% include &COMPath&COM.inc                              ;COM basic support
% include &COMPath&COM_Dispatch.inc                     ;Dispatch definitions and macros
% include &COMPath&OAIDL.inc
% include &IncPath&Windows\Ole2.inc
% include &IncPath&Windows\sGUID.inc

% includelib &LibPath&Windows\ole32.lib
% includelib &LibPath&Windows\OleAut32.lib

.code
% include &COMPath&COM_Dispatch.asm                     ;Dispatch procedures

MsoScreenSize typedef SDWORD
MsoEncoding typedef SDWORD

MakeObjects Primer, WordHost

.const                                                  ;Global GUIDs
DefGUID IID_NULL, %sGUID_NULL
DefGUID IID_IUnknown, %sIID_IUnknown

CBStr SourceFile, "&OA_PATH&Projects\X\Office\WordHost\hello.doc"
CBStr NewFile,    "&OA_PATH&Projects\X\Office\WordHost\MyDocument.doc"


.data
pMyDocument   POINTER   NULL

.code
start proc
  ;***** ObjAsm initialization *****
  SysInit
  ;***** OLE / COM initialization *****
  invoke CoInitialize, 0
  .if FAILED(eax)
    invoke MessageBox, 0, $OfsCStr("COM initialization failed."), offset szError, MB_OK or MB_ICONERROR
  .else
    OCall $ObjTmpl(WordHost)::WordHost.Init, NULL
    .if FAILED(eax)
      invoke MessageBox, 0, $OfsCStr("Microsoft Word could not be started."), offset szError, \
                         MB_OK or MB_ICONERROR
    .else
      OCall $ObjTmpl(WordHost)::WordHost.SetVisible, TRUE
      OCall $ObjTmpl(WordHost)::WordHost.Open, offset SourceFile, FALSE, TRUE
      .if xax != NULL
        mov pMyDocument, xax
        OCall $ObjTmpl(WordHost)::WordHost.SaveAs, pMyDocument, offset NewFile, wdFormatDocument
        .if FAILED(eax)
          invoke MessageBox, 0, $OfsCStr("The document could not be saved."), offset szError, \
                             MB_OK or MB_ICONERROR
        .else
          invoke MessageBox, 0, $OfsCStr("Work done."), $OfsCStr("Notification"), MB_OK
        .endif
        OCall $ObjTmpl(WordHost)::WordHost.Close, pMyDocument   ;Also releases the interface
        m2z pMyDocument
      .else
        invoke MessageBox, 0, $OfsCStr("The source document could not be opened."), \
                           offset szError, MB_OK or MB_ICONERROR
      .endif
      OCall $ObjTmpl(WordHost)::WordHost.Quit
    .endif
    OCall $ObjTmpl(WordHost)::WordHost.Done

    ;***** OLE / COM cleanup *****
    invoke CoUninitialize
  .endif
  ;***** ObjAsm cleanup *****
  SysDone
  invoke ExitProcess, 0
start endp

end start
