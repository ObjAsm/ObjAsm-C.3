; ==================================================================================================
; Title:      Test_Debug.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - Debug support.
; Version:    See ObjMemTest.asm
; Notes:      Smoke tests. All output goes to the debug device opened by the running test session
;             (DEBUG(LOG) or DEBUG(WND)). Procs that open, close or change the debug device are
;             not called.
; ==================================================================================================


.const
;IID_IUnknown {00000000-0000-0000-C000-000000000046}
Dbg_IID_IUnknown    GUID  {000000000h, 00000h, 00000h, {0C0h, 000h, 000h, 000h, 000h, 000h, 000h, 046h}}
;CLSID_ShellLink {00021401-0000-0000-C000-000000000046}
Dbg_CLSID_ShellLink GUID  {000021401h, 00000h, 00000h, {0C0h, 000h, 000h, 000h, 000h, 000h, 000h, 046h}}
;Unregistered GUID
Dbg_GUID_Unknown    GUID  {012345678h, 09ABCh, 0DEF0h, {011h, 022h, 033h, 044h, 055h, 066h, 077h, 088h}}
Dbg_MemData         BYTE  "ObjMem DbgOutMem test data", 0, 1, 2, 3, 0FFh, 80h, 7Fh, 10h

DBG_TEST_DEST_SIZE  equ   10                            ;StrSizeW("Test")

.code
TestDebugFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local dSize:DWORD, pPayload:POINTER, qTicks:QWORD, hBmp:HBITMAP, dVal:DWORD
  local hDC:HDC, hPrvBmp:HBITMAP

  DbgText "Test group: Debug support"
  DbgLine

; ==================================================================================================
; DbgOutTextA / DbgOutTextW  (string to the debug device, eax = TRUE if succeeded)
; ==================================================================================================
  CheckProc <invoke DbgOutTextA, $OfsCStrA("DbgOutTextA test output"), DbgColorForeground, \
                     DbgColorBackground, DBG_EFFECT_NEWLINE, offset szDbgSrc>, <DbgOutTextA>
  TestAssert <eax == TRUE>, <DbgOutTextA test 1>
  ;NULL => "NULL pointer" output
  CheckProc <invoke DbgOutTextA, NULL, DbgColorForeground, \
                     DbgColorBackground, DBG_EFFECT_NEWLINE, offset szDbgSrc>, <DbgOutTextA>
  TestAssert <eax == TRUE>, <DbgOutTextA test 2>
  CheckProc <invoke DbgOutTextW, $OfsCStrW("DbgOutTextW test output"), DbgColorForeground, \
                     DbgColorBackground, DBG_EFFECT_NEWLINE, offset szDbgSrc>, <DbgOutTextW>
  TestAssert <eax == TRUE>, <DbgOutTextW test 1>
  CheckProc <invoke DbgOutTextW, offset szEmpty, DbgColorForeground, \
                     DbgColorBackground, DBG_EFFECT_NEWLINE, offset szDbgSrc>, <DbgOutTextW>
  TestAssert <eax == TRUE>, <DbgOutTextW test 2>

  DbgLine

; ==================================================================================================
; DbgOutTextCA / DbgOutTextCW  (counted string, no return value)
; ==================================================================================================
  CheckProc <invoke DbgOutTextCA, $OfsCStrA("DbgOutTextCA: shown|NOT SHOWN"), 19, DbgColorForeground, \
                     DbgColorBackground, DBG_EFFECT_NEWLINE, offset szDbgSrc>, <DbgOutTextCA>
  TestPass "DbgOutTextCA test 1: Pass"
  CheckProc <invoke DbgOutTextCA, $OfsCStrA("DbgOutTextCA: short"), 100, DbgColorForeground, \
                     DbgColorBackground, DBG_EFFECT_NEWLINE, offset szDbgSrc>, <DbgOutTextCA>
  TestPass "DbgOutTextCA test 2: Pass"
  ;NULL and zero size => error text
  CheckProc <invoke DbgOutTextCA, NULL, 10, DbgColorForeground, \
                     DbgColorBackground, DBG_EFFECT_NEWLINE, offset szDbgSrc>, <DbgOutTextCA>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutTextCA test 3: Pass"
  CheckProc <invoke DbgOutTextCA, $OfsCStrA("abc"), 0, DbgColorForeground, \
                     DbgColorBackground, DBG_EFFECT_NEWLINE, offset szDbgSrc>, <DbgOutTextCA>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutTextCA test 4: Pass"
  CheckProc <invoke DbgOutTextCW, $OfsCStrW("DbgOutTextCW: shown|NOT SHOWN"), 19, DbgColorForeground, \
                     DbgColorBackground, DBG_EFFECT_NEWLINE, offset szDbgSrc>, <DbgOutTextCW>
  TestPass "DbgOutTextCW test 1: Pass"
  CheckProc <invoke DbgOutTextCW, $OfsCStrW("DbgOutTextCW: short"), 100, DbgColorForeground, \
                     DbgColorBackground, DBG_EFFECT_NEWLINE, offset szDbgSrc>, <DbgOutTextCW>
  TestPass "DbgOutTextCW test 2: Pass"

  DbgLine

; ==================================================================================================
; DbgOutMem  (memory dump in several representations)
; ==================================================================================================
  CheckProc <invoke DbgOutMem, offset Dbg_MemData, sizeof(Dbg_MemData), DBG_MEM_STRA, \
                     DbgColorMemory, DbgColorString, DbgColorBackground, offset szDbgSrc>, <DbgOutMem>
  TestPass "DbgOutMem test 1: Pass"
  CheckProc <invoke DbgOutMem, offset Dbg_MemData, sizeof(Dbg_MemData), DBG_MEM_H8, \
                     DbgColorMemory, DbgColorString, DbgColorBackground, offset szDbgSrc>, <DbgOutMem>
  TestPass "DbgOutMem test 2: Pass"
  CheckProc <invoke DbgOutMem, offset Dbg_MemData, 16, DBG_MEM_UI32, \
                     DbgColorMemory, DbgColorString, DbgColorBackground, offset szDbgSrc>, <DbgOutMem>
  TestPass "DbgOutMem test 3: Pass"
  CheckProc <invoke DbgOutMem, offset Dbg_MemData, 16, DBG_MEM_H64, \
                     DbgColorMemory, DbgColorString, DbgColorBackground, offset szDbgSrc>, <DbgOutMem>
  TestPass "DbgOutMem test 4: Pass"
  CheckProc <invoke DbgOutMem, offset Dbg_MemData, 5, DBG_MEM_NONE, \
                     DbgColorMemory, DbgColorString, DbgColorBackground, offset szDbgSrc>, <DbgOutMem>
  TestPass "DbgOutMem test 5: Pass"
  ;NULL pointer and zero size => error text
  CheckProc <invoke DbgOutMem, NULL, 16, DBG_MEM_H8, \
                     DbgColorMemory, DbgColorString, DbgColorBackground, offset szDbgSrc>, <DbgOutMem>
  TestPass "DbgOutMem test 6: Pass"
  CheckProc <invoke DbgOutMem, offset Dbg_MemData, 0, DBG_MEM_H8, \
                     DbgColorMemory, DbgColorString, DbgColorBackground, offset szDbgSrc>, <DbgOutMem>
  TestPass "DbgOutMem test 7: Pass"

  DbgLine

; ==================================================================================================
; DbgOutFPU  (FPU state; note: the proc uses fsave, so the FPU is reinitialized afterwards)
; ==================================================================================================
  finit
  fld1
  fldpi
  CheckProc <invoke DbgOutFPU, offset szDbgSrc, DbgColorFPU, DbgColorBackground>, <DbgOutFPU>
  TestPass "DbgOutFPU test 1: Pass"
  finit

  DbgLine

; ==================================================================================================
; DbgOutApiErr / DbgOutComErr / DbgOutMsg  (code => text)
; ==================================================================================================
  CheckProc <invoke DbgOutApiErr, ERROR_FILE_NOT_FOUND, DbgColorError, DbgColorBackground, \
                     offset szDbgSrc>, <DbgOutApiErr>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutApiErr test 1: Pass"
  ;Unknown code => "DbgOutApiErr failed"
  CheckProc <invoke DbgOutApiErr, 0DEADBEEFh, DbgColorError, DbgColorBackground, \
                     offset szDbgSrc>, <DbgOutApiErr>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutApiErr test 2: Pass"
  CheckProc <invoke DbgOutComErr, E_NOINTERFACE, DbgColorError, DbgColorBackground, \
                     offset szDbgSrc>, <DbgOutComErr>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutComErr test 1: Pass"
  CheckProc <invoke DbgOutComErr, 0DEADBEEFh, DbgColorError, DbgColorBackground, \
                     offset szDbgSrc>, <DbgOutComErr>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutComErr test 2: Pass"
  ;Known, WM_USER, WM_APP, registered and reserved ranges
  CheckProc <invoke DbgOutMsg, WM_PAINT, DbgColorMessage, DbgColorBackground, offset szDbgSrc>, <DbgOutMsg>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutMsg test 1: Pass"
  CheckProc <invoke DbgOutMsg, WM_USER + 5, DbgColorMessage, DbgColorBackground, offset szDbgSrc>, <DbgOutMsg>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutMsg test 2: Pass"
  CheckProc <invoke DbgOutMsg, WM_APP + 1, DbgColorMessage, DbgColorBackground, offset szDbgSrc>, <DbgOutMsg>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutMsg test 3: Pass"
  CheckProc <invoke DbgOutMsg, 0C123h, DbgColorMessage, DbgColorBackground, offset szDbgSrc>, <DbgOutMsg>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutMsg test 4: Pass"
  CheckProc <invoke DbgOutMsg, 12345678h, DbgColorMessage, DbgColorBackground, offset szDbgSrc>, <DbgOutMsg>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutMsg test 5: Pass"
  CheckProc <invoke DbgOutMsg, 03FFh, DbgColorMessage, DbgColorBackground, offset szDbgSrc>, <DbgOutMsg>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutMsg test 6: Pass"

  DbgLine

; ==================================================================================================
; DbgShowObjectHeader / DbgShowTraceMethod
; ==================================================================================================
  CheckProc <invoke DbgShowObjectHeader, $OfsCStrA("TestObject"), offset Dbg_MemData, \
                     DbgColorObject, DbgColorBackground, offset szDbgSrc>, <DbgShowObjectHeader>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgShowObjectHeader test 1: Pass"
  TestSetQ qTicks, 123456789ABCh
  CheckProc <invoke DbgShowTraceMethod, $OfsCStrA("TestMethod"), 3, addr qTicks, \
                     DbgColorForeground, DbgColorBackground, offset szDbgSrc>, <DbgShowTraceMethod>
  TestPass "DbgShowTraceMethod test 1: Pass"
  ;Count 0 => no ticks
  CheckProc <invoke DbgShowTraceMethod, $OfsCStrA("TestMethod"), 0, NULL, \
                     DbgColorForeground, DbgColorBackground, offset szDbgSrc>, <DbgShowTraceMethod>
  TestPass "DbgShowTraceMethod test 2: Pass"

  DbgLine

; ==================================================================================================
; DbgOutInterface / DbgOutInterfaceName / DbgOutComponent / DbgOutComponentName
; ==================================================================================================
  CheckProc <invoke DbgOutInterface, offset Dbg_IID_IUnknown, DbgColorInterface, \
                     DbgColorBackground, offset szDbgSrc>, <DbgOutInterface>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutInterface test 1: Pass"
  CheckProc <invoke DbgOutInterface, NULL, DbgColorInterface, \
                     DbgColorBackground, offset szDbgSrc>, <DbgOutInterface>
  TestPass "DbgOutInterface test 2: Pass"
  CheckProc <invoke DbgOutInterfaceName, offset Dbg_IID_IUnknown, DbgColorInterface, \
                     DbgColorBackground, offset szDbgSrc>, <DbgOutInterfaceName>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutInterfaceName test 1: Pass"
  ;Not registered => only the GUID
  CheckProc <invoke DbgOutInterfaceName, offset Dbg_GUID_Unknown, DbgColorInterface, \
                     DbgColorBackground, offset szDbgSrc>, <DbgOutInterfaceName>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutInterfaceName test 2: Pass"
  CheckProc <invoke DbgOutComponent, offset Dbg_CLSID_ShellLink, DbgColorInterface, \
                     DbgColorBackground, offset szDbgSrc>, <DbgOutComponent>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutComponent test 1: Pass"
  CheckProc <invoke DbgOutComponentName, offset Dbg_CLSID_ShellLink, DbgColorInterface, \
                     DbgColorBackground, offset szDbgSrc>, <DbgOutComponentName>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutComponentName test 1: Pass"
  CheckProc <invoke DbgOutComponentName, offset Dbg_GUID_Unknown, DbgColorInterface, \
                     DbgColorBackground, offset szDbgSrc>, <DbgOutComponentName>
  DbgText " "                                          ;Terminate the output line
  TestPass "DbgOutComponentName test 2: Pass"

  DbgLine

; ==================================================================================================
; DbgBuildStrMsgA / DbgBuildStrMsgW  (message block: header + dest + DBG_STR_INFO + string)
; ==================================================================================================
  CheckProc <invoke DbgBuildStrMsgA, $OfsCStrA("abc"), 111h, 222h, DBG_EFFECT_BOLD, \
                     $OfsCStrW("Test")>, <DbgBuildStrMsgA>
  mov pTemp, xax
  mov dSize, ecx
  TestAssert <xax !!= NULL>, <DbgBuildStrMsgA test 1>
  .if pTemp != NULL
    TestAssert <dSize == sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE + sizeof(DBG_STR_INFO) + 4>, <DbgBuildStrMsgA test 2>
    mov xax, pTemp
    TestAssert <([xax].DBG_HEADER_INFO.bBlockID == DBG_MSG_HDR) && ([xax].DBG_HEADER_INFO.dBlockLen == sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE)>, <DbgBuildStrMsgA test 3>
    mov xax, pTemp
    add xax, sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE
    TestAssert <([xax].DBG_STR_INFO.bBlockID == DBG_MSG_STR) && ([xax].DBG_STR_INFO.dEffects == DBG_EFFECT_BOLD)>, <DbgBuildStrMsgA test 4>
    mov xax, pTemp
    add xax, sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE
    TestAssert <([xax].DBG_STR_INFO.dForeColor == 111h) && ([xax].DBG_STR_INFO.dBackColor == 222h)>, <DbgBuildStrMsgA test 5>
    mov xax, pTemp
    invoke StrCompA, addr [xax + sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE + sizeof(DBG_STR_INFO)], $OfsCStrA("abc")
    TestAssert <eax == 0>, <DbgBuildStrMsgA test 6>
    mov xax, pTemp
    invoke StrCompW, addr [xax + sizeof(DBG_HEADER_INFO)], $OfsCStrW("Test")
    TestAssert <eax == 0>, <DbgBuildStrMsgA test 7>
    MemFree pTemp
  .endif

  CheckProc <invoke DbgBuildStrMsgW, $OfsCStrW("abc"), 111h, 222h, DBG_EFFECT_ITALIC, \
                     $OfsCStrW("Test")>, <DbgBuildStrMsgW>
  mov pTemp, xax
  mov dSize, ecx
  TestAssert <xax !!= NULL>, <DbgBuildStrMsgW test 1>
  .if pTemp != NULL
    TestAssert <dSize == sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE + sizeof(DBG_STR_INFO) + 8>, <DbgBuildStrMsgW test 2>
    mov xax, pTemp
    add xax, sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE
    TestAssert <([xax].DBG_STR_INFO.bBlockID == DBG_MSG_STR) && ([xax].DBG_STR_INFO.dEffects == DBG_EFFECT_ITALIC or DBG_CHARTYPE_WIDE)>, <DbgBuildStrMsgW test 3>
    mov xax, pTemp
    invoke StrCompW, addr [xax + sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE + sizeof(DBG_STR_INFO)], $OfsCStrW("abc")
    TestAssert <eax == 0>, <DbgBuildStrMsgW test 4>
    MemFree pTemp
  .endif

  DbgLine

; ==================================================================================================
; DbgBuildCmdMsg  (message block: header + dest + DBG_CMD_INFO + payload; xdx -> payload)
; ==================================================================================================
  CheckProc <invoke DbgBuildCmdMsg, DBG_CMD_SINGLE_LINE, 11, 22, offset Dbg_MemData, 4, \
                     $OfsCStrW("Test")>, <DbgBuildCmdMsg>
  mov pTemp, xax
  mov dSize, ecx
  mov pPayload, xdx
  TestAssert <xax !!= NULL>, <DbgBuildCmdMsg test 1>
  .if pTemp != NULL
    TestAssert <dSize == sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE + sizeof(DBG_CMD_INFO) + 4>, <DbgBuildCmdMsg test 2>
    mov xax, pTemp
    add xax, sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE + sizeof(DBG_CMD_INFO)
    TestAssert <xax == pPayload>, <DbgBuildCmdMsg test 3>
    invoke MemComp, pPayload, offset Dbg_MemData, 4
    TestAssert <eax == 0>, <DbgBuildCmdMsg test 4>
    mov xax, pTemp
    add xax, sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE
    TestAssert <([xax].DBG_CMD_INFO.bBlockID == DBG_MSG_CMD) && ([xax].DBG_CMD_INFO.bInfo == DBG_CMD_SINGLE_LINE)>, <DbgBuildCmdMsg test 5>
    mov xax, pTemp
    add xax, sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE
    TestAssert <([xax].DBG_CMD_INFO.dParam1 == 11) && ([xax].DBG_CMD_INFO.dParam2 == 22) && ([xax].DBG_CMD_INFO.dBlockLen == sizeof(DBG_CMD_INFO) + 4)>, <DbgBuildCmdMsg test 6>
    MemFree pTemp
  .endif
  ;No destination, payload space reserved only
  CheckProc <invoke DbgBuildCmdMsg, DBG_CMD_SINGLE_LINE, 0, 0, NULL, 8, NULL>, <DbgBuildCmdMsg>
  mov pTemp, xax
  mov dSize, ecx
  TestAssert <xax !!= NULL>, <DbgBuildCmdMsg test 7>
  .if pTemp != NULL
    TestAssert <dSize == sizeof(DBG_HEADER_INFO) + sizeof(DBG_CMD_INFO) + 8>, <DbgBuildCmdMsg test 8>
    MemFree pTemp
  .endif

  DbgLine

; ==================================================================================================
; DbgBuildChtMsg  (message block: header + dest + DBG_CHT_INFO + payload; xdx -> payload)
; ==================================================================================================
  CheckProc <invoke DbgBuildChtMsg, DBG_CHT_SCALEX_MIN, offset Dbg_MemData, 8, \
                     $OfsCStrW("Test")>, <DbgBuildChtMsg>
  mov pTemp, xax
  mov dSize, ecx
  mov pPayload, xdx
  TestAssert <xax !!= NULL>, <DbgBuildChtMsg test 1>
  .if pTemp != NULL
    TestAssert <dSize == sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE + sizeof(DBG_CHT_INFO) + 8>, <DbgBuildChtMsg test 2>
    mov xax, pTemp
    add xax, sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE + sizeof(DBG_CHT_INFO)
    TestAssert <xax == pPayload>, <DbgBuildChtMsg test 3>
    invoke MemComp, pPayload, offset Dbg_MemData, 8
    TestAssert <eax == 0>, <DbgBuildChtMsg test 4>
    mov xax, pTemp
    add xax, sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE
    TestAssert <([xax].DBG_CHT_INFO.bBlockID == DBG_MSG_CHT) && ([xax].DBG_CHT_INFO.bInfo == DBG_CHT_SCALEX_MIN)>, <DbgBuildChtMsg test 5>
    MemFree pTemp
  .endif

  DbgLine

; ==================================================================================================
; DbgBuildBmpMsg / DbgOutBitmap  (bitmap message)
; ==================================================================================================
  ;4x3 DDB, compatible with the screen
  invoke GetDC, 0
  mov hDC, xax
  invoke CreateCompatibleBitmap, hDC, 4, 3
  mov hBmp, xax
  invoke ReleaseDC, 0, hDC
  CheckProc <invoke DbgBuildBmpMsg, hBmp, 333h, $OfsCStrW("Test")>, <DbgBuildBmpMsg>
  mov pTemp, xax
  mov dSize, ecx
  TestAssert <xax !!= NULL>, <DbgBuildBmpMsg test 1>
  .if pTemp != NULL
    TestAssert <dSize == sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE + sizeof(DBG_BMP_INFO) + 4*3*4>, <DbgBuildBmpMsg test 2>
    mov xax, pTemp
    add xax, sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE
    TestAssert <([xax].DBG_BMP_INFO.bBlockID == DBG_MSG_BMP) && ([xax].DBG_BMP_INFO.dBackColor == 333h)>, <DbgBuildBmpMsg test 3>
    mov xax, pTemp
    add xax, sizeof(DBG_HEADER_INFO) + DBG_TEST_DEST_SIZE
    TestAssert <([xax].DBG_BMP_INFO.BmpHeader.biWidth == 4) && ([xax].DBG_BMP_INFO.BmpHeader.biBitCount == 32)>, <DbgBuildBmpMsg test 4>
    MemFree pTemp
  .endif
  ; Was LIBRARY BUG (fixed): for hBmp = 0 (and when GetDC fails) only ecx is cleared; xax is returned
  ;   uninitialized instead of NULL. DbgOutBitmap tests ".if xax" and would then send and
  ;   MemFree an arbitrary pointer.
  ;NULL bitmap => NULL, size 0
  CheckProc <invoke DbgBuildBmpMsg, 0, 333h, $OfsCStrW("Test")>, <DbgBuildBmpMsg>
  TestAssert <(xax == NULL) && (ecx == 0)>, <DbgBuildBmpMsg test 5>

  ;DbgOutBitmap: sent only to DebugCenter (WND) or NET, otherwise FALSE
  CheckProc <invoke DbgOutBitmap, hBmp, DbgColorBackground, offset szDbgSrc>, <DbgOutBitmap>
  mov dVal, eax
  .if dDbgDev == DBG_DEV_WIN_DC
    TestAssert <dVal == TRUE>, <DbgOutBitmap test 1>
  .else
    TestAssert <dVal == FALSE>, <DbgOutBitmap test 1>
  .endif
  invoke DeleteObject, hBmp

  DbgLine

; ==================================================================================================
; DbgOutCmd  (command to DebugCenter, eax = TRUE if succeeded)
; ==================================================================================================
  ;DBG_CMD_SINGLE_LINE is the command used by DbgLine
  ; Was LIBRARY BUG (fixed): the local dResult is never initialized to FALSE, so for the LOG / CON device
  ;   (and when SendMessageTimeout fails) the return value is undefined stack content.
  CheckProc <invoke DbgOutCmd, DBG_CMD_SINGLE_LINE, DbgColorLine, DbgColorBackground, \
                     offset szDbgSrc>, <DbgOutCmd>
  mov dVal, eax
  .if dDbgDev == DBG_DEV_WIN_DC
    TestAssert <dVal == TRUE>, <DbgOutCmd test 1>
  .else
    TestAssert <dVal == FALSE>, <DbgOutCmd test 1>
  .endif

  DbgLine

; ==================================================================================================
; DbgOutChartOption  (chart option to DebugCenter)
; ==================================================================================================
  .if dDbgDev == DBG_DEV_WIN_DC
    ; skipped in WND mode: it would create / modify a chart window in DebugCenter
    TestSkip "DbgOutChartOption: skipped - would create a chart window in DebugCenter"
  .else
    mov dVal, 0
    CheckProc <invoke DbgOutChartOption, DBG_CHT_SCALEX_MIN, addr dVal, sizeof(DWORD), \
                       offset szDbgSrc>, <DbgOutChartOption>
    TestAssert <eax == FALSE>, <DbgOutChartOption test 1>
  .endif

  DbgLine

; ==================================================================================================
; Skipped procedures
; ==================================================================================================
  ; skipped: they open, close or switch the debug device of the running test session
  TestSkip "DbgOpenCon: skipped - changes the active debug device"
  TestSkip "DbgOpenWnd: skipped - changes the active debug device"
  TestSkip "DbgOpenLog: skipped - changes the active debug device"
  TestSkip "DbgCloseDevice: skipped - changes the active debug device"
  ; skipped: network access
  TestSkip "DbgPostServer: skipped - network"
  ; skipped: UEFI variants, not callable on Windows
  TestSkip "DbgOutTextA_UEFI / DbgOutTextW_UEFI / DbgOutMem_UEFI / DbgOutFPU_UEFI / DbgShowObjectHeader_UEFI: skipped - UEFI only"

  DbgLine

  ret
TestDebugFunctions endp
