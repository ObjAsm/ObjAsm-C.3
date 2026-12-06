; ==================================================================================================
; Title:      WordHost.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Purpose:    ObjAsm supports of Word Host objects.
; Notes:      Version C.1.0, October 2017
;               - Initial release.
;             Version C.1.1, December 2026
;               - NULL checks: methods return E_FAIL when no Word Application is available.
;               - Init returns an HRESULT.
;               - Close releases the Document interface.
;               - VT_BOOL values and put_Visible use VARIANT_TRUE (-1).
;               - Application IID renamed to IID_WordApplication (clash with ExcelHost).
; ==================================================================================================


; ==================================================================================================
;     Object definitions
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Object:     WordHost
; Purpose:    Implement a Host object for Word automation.

Object WordHost,, Primer
  RedefineMethod    Init,         POINTER
  StaticMethod      Close,        POINTER
  RedefineMethod    Done
  StaticMethod      Open,         BSTR, DWORD, DWORD
  StaticMethod      SaveAs,       POINTER, BSTR, DWORD
  StaticMethod      SetVisible,   DWORD
  StaticMethod      Quit

  DefineVariable    pIWordApp,    POINTER,  NULL
ObjectEnd


% include &OA_PATH&Projects\X\Office\Office.inc
% include &OA_PATH&Projects\X\Office\Officec.inc
% include &OA_PATH&Projects\X\Office\WordHost\Word.inc
% include &OA_PATH&Projects\X\Office\WordHost\Wordc.inc


if IMPLEMENT

; --------------------------------------------------------------------------------------------------
; Macro:      WDH_SetVarBool
; Purpose:    Set a VT_BOOL Variant from a BOOL value. Any non-zero value becomes VARIANT_TRUE (-1).
; Arguments:  Arg1: VARIANT.
;             Arg2: BOOL value.
; Note:       The whole lVal is written, so the bytes after boolVal are zeroed. eax is destroyed.

WDH_SetVarBool macro Var:req, Flag:req
  mov Var.vt, VT_BOOL
  xor eax, eax
  .if Flag != FALSE
    mov eax, 0000FFFFh                                  ;VARIANT_TRUE in boolVal
  .endif
  mov Var.lVal, eax
endm

.const

IID_WordApplication GUID {000020970h,00000h,00000h,{0C0h,000h,000h,000h,000h,000h,000h,046h}}

.code

; --------------------------------------------------------------------------------------------------
; Method:     WordHost.Done
; Purpose:    Finalize the WordHost object.
; Arguments:  None.
; Return:     Nothing.

Method WordHost.Done, uses xsi
  SetObject xsi
  .if [xsi].pIWordApp != NULL
    ICall [xsi].pIWordApp::_Application.Release
    m2z [xsi].pIWordApp
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     WordHost.Close
; Purpose:    Close a specified document without saving changes and release its interface.
; Arguments:  Arg1: -> Document Interface. It is invalid after this call.
; Return:     eax = HRESULT.
; Link:       http://msdn2.microsoft.com/en-us/library/aa171848(office.11).aspx

Method WordHost.Close, uses xbx, pDocument:POINTER
  local vArg01:VARIANT, vArg02:VARIANT, vArg03:VARIANT

  mov eax, 080004005h                                   ;E_FAIL
  .if pDocument != NULL
    mov vArg01.vt, VT_I4                                ;SaveChanges
    mov vArg01.lVal, wdDoNotSaveChanges
    mov vArg02.vt, VT_I4                                ;OriginalFormat
    mov vArg02.lVal, wdOriginalDocumentFormat
    mov vArg03.vt, VT_BOOL                              ;RouteDocument
    m2z vArg03.lVal

    ICall pDocument::_Document.Close, addr vArg01, addr vArg02, addr vArg03
    mov ebx, eax
    .if FAILED(eax)
      DbgComError (eax)
    .endif
    ICall pDocument::_Document.Release
    mov eax, ebx
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     WordHost.Init
; Purpose:    Initialize the WordHost object and create a Word Application instance.
; Arguments:  Arg1: -> Owner object.
; Return:     eax = HRESULT.

Method WordHost.Init, uses xsi, pOwner:POINTER
  local ClsID:GUID

  SetObject xsi
  ACall xsi.Init, pOwner

  invoke CLSIDFromProgID, $OfsCStrW("Word.Application"), addr ClsID
  .if SUCCEEDED(eax)
    invoke CoCreateInstance, addr ClsID, 0, CLSCTX_SERVER, offset IID_WordApplication, \
                             addr [xsi].pIWordApp
  .endif
  .if FAILED(eax)
    DbgComError (eax)
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     WordHost.Open
; Purpose:    Open a document from a file.
; Arguments:  Arg1: -> Filename.
;             Arg2: Read only flag (TRUE or FALSE).
;             Arg3: Visibility flag (TRUE or FALSE).
; Return:     xax -> Document interface or NULL. Release it with WordHost.Close.
; Link:       http://msdn2.microsoft.com/en-us/library/aa220317(office.11).aspx

Method WordHost.Open,, pFileName:BSTR, dReadOnly:DWORD, dIsVisible:DWORD
  local pDocuments:POINTER, pDocument:POINTER
  local vArg01:VARIANT, vArg02:VARIANT, vArg03:VARIANT, vArg04:VARIANT
  local vArg05:VARIANT, vArg06:VARIANT, vArg07:VARIANT, vArg08:VARIANT
  local vArg09:VARIANT, vArg10:VARIANT, vArg11:VARIANT, vArg12:VARIANT

  SetObject xcx
  m2z pDocument
  .if [xcx].pIWordApp != NULL
    ICall [xcx].pIWordApp::_Application.get_Documents, addr pDocuments
    .if SUCCEEDED(eax)
      mov vArg01.vt, VT_BSTR                            ;File name
      mov xax, pFileName
      mov vArg01.bstrVal, xax
      WDH_SetVarBool vArg03, dReadOnly                  ;Read only
      WDH_SetVarBool vArg12, dIsVisible                 ;Is Visible
      TypeMissing vArg02, vArg04, vArg05, vArg06, vArg07, vArg08, vArg09, vArg10, vArg11

      ICall pDocuments::Documents.Open, addr vArg01, addr vArg02, addr vArg03, addr vArg04, \
                                        addr vArg05, addr vArg06, addr vArg07, addr vArg08, \
                                        addr vArg09, addr vArg10, addr vArg11, addr vArg12, \
                                        addr pDocument
      .if SUCCEEDED(eax)
        ICall pDocument::_Document.Activate
      .else
        DbgComError eax
        m2z pDocument
      .endif
      ICall pDocuments::Documents.Release
    .else
      DbgComError eax
    .endif
  .endif
  mov xax, pDocument
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     WordHost.SaveAs
; Purpose:    Save a specified document under a new name.
; Arguments:  Arg1: -> Document Interface.
;             Arg2: -> New file name.
;             Arg3: New document format.
; Return:     eax = HRESULT.
; Link:       http://msdn2.microsoft.com/en-us/library/aa220734(office.11).aspx

Method WordHost.SaveAs,, pDocument:POINTER, pNewFileName:BSTR, dFormat:DWORD
  local vArg01:VARIANT, vArg02:VARIANT, vArg03:VARIANT, vArg04:VARIANT
  local vArg05:VARIANT, vArg06:VARIANT, vArg07:VARIANT, vArg08:VARIANT
  local vArg09:VARIANT, vArg10:VARIANT, vArg11:VARIANT

  mov eax, 080004005h                                   ;E_FAIL
  .if pDocument != NULL
    mov vArg01.vt, VT_BSTR                              ;FileName
    m2m vArg01.bstrVal, pNewFileName, xax
    mov vArg02.vt, VT_I4                                ;FileFormat
    m2m vArg02.lVal, dFormat, eax
    TypeMissing vArg03, vArg04, vArg05, vArg06, vArg07, vArg08, vArg09, vArg10, vArg11

    ICall pDocument::_Document.SaveAs, addr vArg01, addr vArg02, addr vArg03, addr vArg04, \
                                       addr vArg05, addr vArg06, addr vArg07, addr vArg08, \
                                       addr vArg09, addr vArg10, addr vArg11
    .if FAILED(eax)
      DbgComError (eax)
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     WordHost.SetVisible
; Purpose:    Toggle visibility of the Word Application.
; Arguments:  Arg1: TRUE/FALSE.
; Return:     eax = HRESULT.

Method WordHost.SetVisible,, dVisibility:DWORD
  local dVarBool:DWORD

  SetObject xcx
  mov eax, 080004005h                                   ;E_FAIL
  .if [xcx].pIWordApp != NULL
    xor eax, eax
    .if dVisibility != FALSE
      dec eax                                           ;VARIANT_TRUE
    .endif
    mov dVarBool, eax
    ICall [xcx].pIWordApp::_Application.put_Visible, dVarBool
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     WordHost.Quit
; Purpose:    Quit Word Application without saving open documents.
; Arguments:  None.
; Return:     eax = HRESULT.

Method WordHost.Quit
  local vArg01:VARIANT, vArg02:VARIANT, vArg03:VARIANT

  SetObject xcx
  mov eax, 080004005h                                   ;E_FAIL
  .if [xcx].pIWordApp != NULL
    mov vArg01.vt, VT_I4                                ;SaveChanges
    mov vArg01.lVal, wdDoNotSaveChanges
    mov vArg02.vt, VT_I4                                ;OriginalFormat
    mov vArg02.lVal, wdOriginalDocumentFormat
    mov vArg03.vt, VT_BOOL                              ;RouteDocument
    m2z vArg03.lVal
    ICall [xcx].pIWordApp::_Application.Quit, addr vArg01, addr vArg02, addr vArg03
  .endif
MethodEnd

endif
