; ==================================================================================================
; Title:      ExcelHost.asm
; Author:     G. Friedrich
; Version:    1.0.1
; Purpose:    ObjAsm ExcelHost Application.
; Notes:      Version 1.0.0, October 2017
;               - Initial release.
;             Version 1.0.1, December 2026
;               - Interface leaks, NULL interface releases and BSTR lengths fixed.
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

.const                                                  ;Global GUIDs
DefGUID IID_NULL, %sGUID_NULL
DefGUID IID_IUnknown, %sIID_IUnknown

MakeObjects Primer, ExcelHost

; --------------------------------------------------------------------------------------------------
; Macro:      XlRelease
; Purpose:    Release an interface if it is not NULL.
; Arguments:  Arg1: Interface pointer (register or memory).

XlRelease macro pInterface:req
  .if pInterface != NULL
    ICall pInterface::IUnknown.Release
  .endif
endm

MyBStr struct
  dByteSize DWORD ?
  cBuffer   CHR 20 dup(?)  
MyBStr ends

.code
start proc uses xbx xdi
  local pIBook:POINTER, pISheet:POINTER, pIRange:POINTER, pIChart:POINTER
  local vString:VARIANT, vArray1:VARIANT, vArray2:VARIANT, BStrBuffer:MyBStr
  local hWnd:HANDLE, dWndPosX:DWORD, dWndPosY:DWORD, dWndWidth:DWORD, dWndHeight:DWORD

  ;***** ObjAsm initialization *****
  SysInit

  ;***** OLE / COM initialization *****
  invoke OleInitialize, 0

  ;***** ExcelHost initialization *****
  OCall $ObjTmpl(ExcelHost)::ExcelHost.Init, NULL
  .if $ObjTmpl(ExcelHost).dErrorCode == OBJ_OK
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetVisible, TRUE

    m2z hWnd                                            ;get_Hwnd only writes 32 bits
    ICall $ObjTmpl(ExcelHost).pIExcelApp::_Application.get_Hwnd, addr hWnd
    mov dWndWidth, 1500
    mov dWndHeight, 900
    mov dWndPosX, $32($invoke(CenterForm, dWndWidth,  $32($invoke(GetSystemMetrics, SM_CXSCREEN))))
    mov dWndPosY, $32($invoke(CenterForm, dWndHeight, $32($invoke(GetSystemMetrics, SM_CYSCREEN))))
    invoke SetWindowPos, hWnd, HWND_TOPMOST, dWndPosX, dWndPosY, dWndWidth, dWndHeight, SWP_SHOWWINDOW
    invoke SetWindowPos, hWnd, HWND_NOTOPMOST, dWndPosX, dWndPosY, dWndWidth, dWndHeight, SWP_SHOWWINDOW

    ;***** Create a new WorkBook and a new WorkSheet *****
    mov pIBook, $OCall($ObjTmpl(ExcelHost)::ExcelHost.NewBook)
    mov pISheet, $OCall($ObjTmpl(ExcelHost)::ExcelHost.NewSheet, pIBook, $OfsCBStr("My Worksheet"))

    ;***** Get a Range and format it *****
    mov pIRange, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetRange, pISheet, $OfsCBStr("C3:E5"))
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetCell, pIRange, 2, 2, $OfsCBStr("Hello Excel")
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetRangeAlignHor, pIRange, xlHAlignCenter
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetRangeAlignVer, pIRange, xlVAlignCenter

    ;***** Make a Border arround the Range *****
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetRangeBorder, pIRange, xlEdgeTop)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetBorderAttr, xbx, xlDouble, xlThick, $RGB(255,0,0)
    XlRelease xbx
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetRangeBorder, pIRange, xlEdgeRight)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetBorderAttr, xbx, xlDouble, xlThick, $RGB(255,0,0)
    XlRelease xbx
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetRangeBorder, pIRange, xlEdgeBottom)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetBorderAttr, xbx, xlDouble, xlThick, $RGB(255,0,0)
    XlRelease xbx
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetRangeBorder, pIRange, xlEdgeLeft)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetBorderAttr, xbx, xlDouble, xlThick, $RGB(255,0,0)
    XlRelease xbx

    ;***** Set the Range Interior *****
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetInterior, pIRange)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetInteriorAttr, xbx, $RGB(250,128,128), xlPatternLightDown, $RGB(0,0,255)
    XlRelease xbx

    ;***** Set the Range Font *****
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetFont, pIRange)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetFontAttr, xbx, $OfsCBStr("Arial"), XlFontStyleItalic or XlFontStyleBold, 20, $RGB(255,0,0), xlUnderlineStyleSingle
    XlRelease xbx

    XlRelease pIRange

    ;***** Format Rows and Columns *****
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetColumnWidth, pISheet, $OfsCBStr("C:E"), 20.0
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetRowHeight, pISheet, $OfsCBStr("3:5"), 40.0

    ;******************************
    ;***** Create a new Chart *****
    ;******************************
    mov pIChart, $OCall($ObjTmpl(ExcelHost)::ExcelHost.NewChart, xlXYScatterLinesNoMarkers, xlLocationAsObject, $OfsCBStr("My Worksheet"))

    ;***** Fill the Chart data range *****
    mov pIRange, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetRange, pISheet, $OfsCBStr("A7:B36"))
    mov ebx, 1
    lea xdi, BStrBuffer.cBuffer
    .while ebx <= 30
      invoke dword2dec, xdi, ebx
      sub eax, sizeof CHR                               ;dword2dec counts the ZTC, the BSTR length does not
      mov BStrBuffer.dByteSize, eax                     ;Set BStr size
      OCall $ObjTmpl(ExcelHost)::ExcelHost.SetCell, pIRange, ebx, 1, xdi
      lea eax, [2*ebx]
      invoke dword2dec, xdi, eax
      sub eax, sizeof CHR                               ;dword2dec counts the ZTC, the BSTR length does not
      mov BStrBuffer.dByteSize, eax                     ;Set BStr size
      OCall $ObjTmpl(ExcelHost)::ExcelHost.SetCell, pIRange, ebx, 2, xdi
      inc ebx
    .endw

    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartData, pIChart, pIRange, xlColumns
    XlRelease pIRange

    ;***** Set Chart Title *****
    OCall $ObjTmpl(ExcelHost)::ExcelHost.HasChartTitle, pIChart, TRUE
    mov xdi, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetChartTitle, pIChart)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartTitleText, xdi, $OfsCBStr("My Chart")

    ;***** Format Chart Title *****
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetFont, xdi)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetFontAttr, xbx, $OfsCBStr("Arial"), 0, 14, $RGB(127,127,127), xlUnderlineStyleSingle
    XlRelease xbx
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetInterior, xdi)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetInteriorAttr, xbx, $RGB(210,210,210), xlPatternSolid, $RGB(0,0,0)
    XlRelease xbx
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetBorder, xdi)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetBorderAttr, xbx, xlNone, xlThin, $RGB(127,127,127)
    XlRelease xbx
    XlRelease xdi

    ;***** Format Chart Area *****
    mov xdi, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetChartArea, pIChart)
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetInterior, xdi)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetInteriorAttr, xbx, $RGB(200,200,200), xlPatternSolid, $RGB(0,0,0)
    XlRelease xbx
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetBorder, xdi)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetBorderAttr, xbx, xlContinuous, xlThin, $RGB(127,127,127)
    XlRelease xbx
    XlRelease xdi

    ;***** Format Chart Plot Area *****
    mov xdi, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetChartPlotArea, pIChart)
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetInterior, xdi)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetInteriorAttr, xbx, $RGB(255,255,255), xlPatternSolid, $RGB(0,0,0)
    XlRelease xbx
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetBorder, xdi)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetBorderAttr, xbx, xlContinuous, xlNormal, $RGB(127,127,127)
    XlRelease xbx
    XlRelease xdi

    ;***** Format Chart X-Axis *****
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetChartAxis, pIChart, xlCategory, xlPrimary)
    mov xdi, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetBorder, xbx)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetBorderAttr, xdi, xlContinuous, xlThin, $RGB(0,0,255)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartAxisValues, xbx, FALSE, $CReal8(0.0), FALSE, $CReal8(10.0)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartAxisAttr, xbx, xlLinear, xlNone, FALSE, xlLow
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartAxisTicks, xbx, xlOutside, FALSE, $CReal8(2.0), xlOutside, FALSE, $CReal8(5.0)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartAxisGridlines, xbx, xlMajorGridlines, TRUE, xlContinuous, xlThick, $RGB(0,255,0)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartAxisGridlines, xbx, xlMinorGridlines, TRUE, xlDot, xlThin, $RGB(128,128,128)
    XlRelease xdi
    XlRelease xbx

    ;***** Format Chart Y-Axis *****
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetChartAxis, pIChart, xlValue, xlPrimary)
    mov xdi, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetBorder, xbx)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetBorderAttr, xdi, xlContinuous, xlThin, $RGB(0,0,255)
    XlRelease xdi
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartAxisValues, xbx, FALSE, $CReal8(0.0), FALSE, $CReal8(15.0)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartAxisAttr, xbx, xlLinear, xlNone, FALSE, xlRight
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartAxisTicks, xbx, xlOutside, FALSE, $CReal8(1.0), xlOutside, FALSE, $CReal8(5.0)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartAxisGridlines, xbx, xlMajorGridlines, TRUE, xlContinuous, xlThick, $RGB(0,255,0)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartAxisGridlines, xbx, xlMinorGridlines, TRUE, xlDot, xlThin, $RGB(128,128,128)
    XlRelease xbx

    ;***** Format Chart Legend *****
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetChartLegend, pIChart)
    mov xdi, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetInterior, xbx)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetInteriorAttr, xdi, $RGB(255,255,255), xlPatternSolid, $RGB(0,0,0)
    XlRelease xdi
    mov xdi, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetFont, xbx)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetFontAttr, xdi, $OfsCBStr("Arial"), 0, 10, $RGB(128,128,128), xlUnderlineStyleNone
    XlRelease xdi
    XlRelease xbx

    ;***** Format Chart Series *****
    mov xbx, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetChartSeries, pIChart, 1)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartSeriesAttr, xbx, xlDiamond, 7, $RGB(0,127,0), $RGB(0,255,0), TRUE, FALSE
    mov xdi, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetBorder, xbx)
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetBorderAttr, xdi, xlContinuous, xlNormal, $RGB(0,127,0)
    XlRelease xdi

    ;***** Set new Chart Series *****
    mov pIRange, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetRange, pISheet, $OfsCBStr("A7:A36"))
    invoke VariantInit, addr vArray1
    OCall $ObjTmpl(ExcelHost)::ExcelHost.GetRangeArray, pIRange, addr vArray1
    XlRelease pIRange
    mov pIRange, $OCall($ObjTmpl(ExcelHost)::ExcelHost.GetRange, pISheet, $OfsCBStr("B7:B36"))
    invoke VariantInit, addr vArray2
    OCall $ObjTmpl(ExcelHost)::ExcelHost.GetRangeArray, pIRange, addr vArray2
    XlRelease pIRange
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetChartSeriesData, xbx, $OfsCBStr('="My Series"'), addr vArray1, addr vArray2
    invoke VariantClear, addr vArray1
    invoke VariantClear, addr vArray2
    XlRelease xbx

    ;***** Chart Cleanup *****
    XlRelease pIChart

    ;***** Set Saved flag ******
;      OCall $ObjTmpl(ExcelHost)::ExcelHost.SaveAs, pIBook, $OfsCBStr("TestBook.xls")
    OCall $ObjTmpl(ExcelHost)::ExcelHost.SetSavedFlag, pIBook, TRUE

    invoke MessageBox, 0, $OfsCStr("Press OK to close Excel"), $OfsCStr("Pause"), MB_OK
    ;***** Cleanup *****
    XlRelease pISheet
    XlRelease pIBook

    ;***** Quit Excel application *****
    OCall $ObjTmpl(ExcelHost)::ExcelHost.Quit

    ;***** Terminate ExcelHost object *****
    OCall $ObjTmpl(ExcelHost)::ExcelHost.Done
  .else
    invoke MessageBox, 0, $OfsCStr("Failed to open Excel"), offset szError, MB_OK
  .endif

  ;***** OLE / COM cleanup *****
  invoke OleUninitialize

  ;***** ObjAsm cleanup *****
  SysDone

  invoke ExitProcess, 0
start endp

end
