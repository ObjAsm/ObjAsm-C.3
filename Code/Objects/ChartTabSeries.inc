; ==================================================================================================
; Title:      ChartTabSeries.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Purpose:    ObjAsm support of ChartTabSeries objects.
; Notes:      Version C.1.0, August 2021
;               - Initial release.
;             Version C.1.1, December 2026
;               - Restore also restores the flags (visible, marker, Y2) and no longer leaves
;                 disposed strings in the series.
; ==================================================================================================



; ==================================================================================================
;    ChartTabSeries implementation
; ==================================================================================================

;Series flags the setup tabs can change (Visible, Marker visible, Y2 Scale)
CHT_TAB_SERIES_FLAGS  equ   CHT_SERIES_SHOW_DEPICTION or CHT_SERIES_SHOW_MARKER or CHT_SERIES_USE_Y2


; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeries.Done
; Purpose:    Finalize the ChartTabSeries object.
; Arguments:  None.
; Return:     Nothing.

Method ChartTabSeries.Done, uses xsi
  SetObject xsi
  invoke StrDispose, [xsi].pLocalName
  invoke StrDispose, [xsi].pLocalDescription
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeries.Init
; Purpose:    Initialize the ChartTabSeries object.
; Arguments:  Arg1: -> Owner object.
; Return:     Nothing.

Method ChartTabSeries.Init, uses xbx xsi, pOwner:POINTER
  SetObject xsi
  ;Create local copies
  mov xbx, pOwner
  mov [xsi].pLocalName, $invoke(StrNew, [xbx].$Obj(ChartSeries).pName)
  mov [xsi].pLocalDescription, $invoke(StrNew, [xbx].$Obj(ChartSeries).pDescription)
  m2m [xsi].dLocalFlags, [xbx].$Obj(ChartSeries).dFlags, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeries.OnCtlColorDlg
; Purpose:    Event procedure for WM_CTLCOLORDLG message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Brush to paint the background.

Method ChartTabSeries.OnCtlColorDlg,, wParam:WPARAM, lParam:LPARAM
  local HC:HIGHCONTRAST
  
  mov HC.cbSize, sizeof HIGHCONTRAST
  invoke SystemParametersInfo, SPI_GETHIGHCONTRAST, sizeof(HIGHCONTRAST), addr HC, 0
  .ifBitSet HC.dwFlags, HCF_HIGHCONTRASTON
    xor eax, eax
  .else
    invoke GetStockObject, WHITE_BRUSH
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartTabSeries.Restore
; Purpose:    Restore original values.
; Arguments:  None.
; Return:     Nothing.

Method ChartTabSeries.Restore, uses xbx xsi
  SetObject xsi

  ;Restore from local copies
  mov xbx, [xsi].pOwner
  ;StrReplace hands the strings over without copying them => Done must not dispose them
  invoke StrReplace, addr [xbx].$Obj(ChartSeries).pName, [xsi].pLocalName
  m2z [xsi].pLocalName
  invoke StrReplace, addr [xbx].$Obj(ChartSeries).pDescription, [xsi].pLocalDescription
  m2z [xsi].pLocalDescription
  ;Restore only the flags the tabs can change. Helper flags (e.g. CHT_SERIES_X_SORTED) are kept.
  mov eax, [xbx].$Obj(ChartSeries).dFlags
  and eax, not CHT_TAB_SERIES_FLAGS
  mov ecx, [xsi].dLocalFlags
  and ecx, CHT_TAB_SERIES_FLAGS
  or eax, ecx
  mov [xbx].$Obj(ChartSeries).dFlags, eax
MethodEnd
