; ==================================================================================================
; Title:      Test_LineMarks.inc
; Author:     G. Friedrich
; Purpose:    ADE unit tests - Line marks of the output pane ("[OUT Line Marks]" of ADE.ini).
; Version:    See ADETest_LineMarks.asm
;
; Description:
;   Tested ADE procedures (extracted unchanged into ADE_Extract.inc by BUILD_PRE.cmd):
;     ADE_Helper.inc:           GetColorFromString, StrCCPos
;     ADE_EditorResources.inc:  ChangeColorEntry, LineMarksFree, LineMarkParse, LineMarkAtEnd,
;                               LineMarkFind
;   LineMarksLoad is not extracted (it needs IniReadMStr, WriteF and a DC); LoadIniMarks below
;   reads the same section ("LM0", "LM1", ... until the first missing key) and calls the original
;   LineMarkParse for every value.
;   The output line tests use the line marks of the real ADE.ini
;   (%OBJASM_PATH%\Projects\X\AsmDevEnv\ADE.ini), so they also check the configuration: a build
;   or project name like "ObjMemTest_Error" must not be marked, tool messages must be.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Minimal stand-ins of the ADE objects: shared by all ADE test groups.

include ..\Common\AdeStandIns.inc

.code
include ADE_Extract.inc                                 ;Generated from the ADE sources

.erre LINEMARK_MAX le 20, <LoadIniMarks: key names support up to "LM19">


.const
align 4
CStr szIniSection,    "OUT Line Marks"
CStr szIniRelPath,    "\Projects\X\AsmDevEnv\ADE.ini"
CStr szObjAsmEnv,     "OBJASM_PATH"

;Line mark texts of ADE.ini ("[OUT Line Marks]")
CStr szMkError,       ": error "
CStr szMkErrorC,      ": Error "
CStr szMkFatal,       ": fatal error"
CStr szMkStars,       "**** ERROR"
CStr szMkFailed,      "FAILED"
CStr szMkAborted,     "ABORTED"
CStr szMkWarning,     ": warning "
CStr szMkWarningC,    ": Warning "
CStr szMkSucceeded,   "succeeded"

;Output lines that must not be marked (lines of a real Make.log)
CStr szOutBuilding,   "Building ObjMemTest_Error project ..."
CStr szOutBuildingGt, 62, " Building ObjMemTest_Error project ..."   ;62 = ">"
CStr szOutAssembling, "Assembling ObjMemTest_Error.asm project ... (UASM v2.56)"
CStr szOutSummary,    "ObjMemTest_Error.asm : 1 warnings, 0 errors"
CStr szOutPath,       "D:\ObjAsm\Projects\Experimental\ObjMem\Error\ObjMemTest_Error.asm"
CStr szOutObj,        "ObjMemTest_Error.obj "
CStr szOutExe,        "/OUT:ObjMemTest_Error.exe "
CStr szOutWarnPrj,    "Building ObjMemTest_Warning project ..."
CStr szOutInherit,    "Inheritance path: OA_Primer,OA_Streamable,OA_WinPrimer"
CStr szOutBareErr,    "error A2008 without a file reference"
CStr szOutUpperErr,   "Test.asm(12) : ERROR A2008: the line marks are case sensitive"
CStr szOutResult,     "RESULT: FAILURES DETECTED"

;Output lines that must be marked
CStr szOutMlErr,      "D:\ObjAsm\Projects\X\Test.asm(12) : error A2008: syntax error : ,"
CStr szOutOaErr,      "D:\ObjAsm\Projects\X\Test.asm(123) : Error A2210: syntax error"
CStr szOutPrjErr,     "D:\Prj\ObjMemTest_Error\Test.asm(7) : error A2006: undefined symbol : x"
CStr szOutLnkErr,     "Test.obj : error LNK2001: unresolved external symbol StrCCPos"
CStr szOutLnkFatal,   "LINK : fatal error LNK1104: cannot open file 'Test.exe'"
CStr szOutStars,      " **************** ERROR **************** "
CStr szOutFailed,     "Build FAILED"
CStr szOutAborted,    "Build ABORTED"
CStr szOutMlWarn,     "Test.asm(5) : warning A4014: instructions and initialized data not supported"
CStr szOutUasmWarn,   "D:\ObjAsm\Code\OA_Setup64.inc(17) : Warning A4305: Stackbase automatically changed to RSP"
CStr szOutLnkWarn,    "LINK : warning LNK4075: ignoring '/INCREMENTAL'"
CStr szOutSucceeded,  "Build succeeded"
CStr szOutErrAtEnd,   "Test.asm(1) : error"

;LineMarkParse values (34 = quotation mark)
CStr szPvQuoted,      34, ": error ", 34, ",255:000:000,,72"
CStr szPvUnquoted,    "FAILED   ,000:200:000"
CStr szPvBlanks,      "   ABORTED,255:000:000,,10"
CStr szPvTextOnly,    34, "succeeded", 34
CStr szPvEmptyText,   34, 34, ",255:000:000"
CStr szPvStripeOnly,  34, "x", 34, ",,000:200:000"
CStr szPvOpacityMax,  "W,255:176:000,,999"
CStr szPvTooLong,     34, "0123456789012345678901234567890123456789", 34, ",255:000:000"
CStr szPvEndBlank,    34, "Error ", 34, ",255:000:000"
CStr szPvWarn,        "Warn,255:176:000"

;Expected texts of the parsed line marks
CStr szTxFailed,      "FAILED"
CStr szTxAborted,     "ABORTED"
CStr szTxTooLong,     "0123456789012345678901234567890"
CStr szTxEndBlank,    "Error "
CStr szTxWarn,        "Warn"

;Hand made lines for the line mark tests that do not depend on ADE.ini
CStr szLnEndError,    "Build ended with Error"
CStr szLnError,       "Error"
CStr szLnRror,        "rror"
CStr szLnErrors,      "Errors: 0"
CStr szLnWarn,        "Warning: x"

;StrCCPos
CStr szHello,         "Hello World"
CStr szNdWorld,       "World"
CStr szNdHello,       "Hello"
CStr szNdD,           "d"
CStr szNdWorldLC,     "world"
CStr szNdHelloEx,     "Hello World!"
CStr szNdLo,          "lo"
CStr szAaab,          "aaab"
CStr szNdAab,         "aab"


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  LoadIniMarks
; Purpose:    Load the line marks of a section like LineMarksLoad does ("LM0", "LM1", ... the
;             numbering must be continuous), without the DC resources.
; Arguments:  Arg1: -> EditorResources stand-in (pLineMarks must point to LINEMARK[LINEMARK_MAX]).
;             Arg2: -> Section name.
;             Arg3: -> INI file name.
; Return:     eax = Number of loaded line marks.

LoadIniMarks proc uses xbx xdi xsi pRes:POINTER, pSection:PSTRING, pIniFile:PSTRING
  local cKey[8]:CHR, cValue[256]:CHR, dIndex:DWORD

  mov xsi, pRes
  mov dIndex, 0
  .while dIndex < LINEMARK_MAX
    ;Key name "LMn" or "LM1n"
    lea xdi, cKey
    mov CHR ptr [xdi], "L"
    mov CHR ptr [xdi + sizeof(CHR)], "M"
    add xdi, 2*sizeof(CHR)
    mov eax, dIndex
    .if eax >= 10
      mov CHR ptr [xdi], "1"
      add xdi, sizeof(CHR)
      sub eax, 10
    .endif
    add eax, "0"
    mov CHR ptr [xdi], ax
    mov CHR ptr [xdi + sizeof(CHR)], 0

    invoke GetPrivateProfileString, pSection, addr cKey, offset szEmpty, addr cValue, \
                                    lengthof cValue, pIniFile
    .break .if eax == 0                                 ;The numbering must be continuous
    mov eax, [xsi].$Obj(EditorResources).dLineMarkCount
    imul eax, eax, sizeof(LINEMARK)
    mov xbx, [xsi].$Obj(EditorResources).pLineMarks
    add xbx, xax
    invoke LineMarkParse, xbx, addr cValue
    .if eax != FALSE
      inc [xsi].$Obj(EditorResources).dLineMarkCount
    .endif
    inc dIndex
  .endw
  mov eax, [xsi].$Obj(EditorResources).dLineMarkCount
  ret
LoadIniMarks endp

; --------------------------------------------------------------------------------------------------
; Procedure:  SetEditorLine
; Purpose:    Let an EditorLine stand-in point to a string.
; Arguments:  Arg1: -> EditorLine stand-in.
;             Arg2: -> String.
; Return:     Nothing.

SetEditorLine proc pLine:POINTER, pText:PSTRING
  invoke StrLength, pText
  mov xcx, pLine
  mov [xcx].$Obj(EditorLine).dLength, eax
  mov xax, pText
  mov [xcx].$Obj(EditorLine).pBuffer, xax
  ret
SetEditorLine endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MarkTextIs
; Purpose:    Check the result of LineMarkFind.
; Arguments:  Arg1: -> LINEMARK or NULL.
;             Arg2: -> Expected line mark text or NULL if no line mark is expected.
; Return:     eax = TRUE if the line mark has the expected text or both pointers are NULL.

MarkTextIs proc pMark:POINTER, pExpected:PSTRING
  mov xax, pMark
  .if xax == NULL
    .if pExpected == NULL
      mov eax, TRUE
    .endif
    ret
  .endif
  .if pExpected == NULL
    xor eax, eax
    ret
  .endif
  lea xax, [xax].LINEMARK.cText
  invoke StrComp, xax, pExpected
  .if eax == 0
    mov eax, TRUE
  .else
    xor eax, eax
  .endif
  ret
MarkTextIs endp

; --------------------------------------------------------------------------------------------------
; Macro:      LineCase
; Purpose:    Run LineMarkFind on a line and check the line mark it returns.
; Arguments:  Arg1: Name of the EditorResources stand-in (local).
;             Arg2: Line string symbol.
;             Arg3: Expected line mark text (offset xxx) or NULL.
;             Arg4: Test name, enclosed in <>.
; Note:       Uses the local EdLine of the calling procedure.

LineCase macro ResName:req, LineText:req, Expected:req, TestName:req
  invoke SetEditorLine, addr EdLine, offset LineText
  CheckProc <invoke LineMarkFind, addr ResName, addr EdLine>, <LineMarkFind>
  invoke MarkTextIs, xax, Expected
  TestAssert <eax !!= FALSE>, <TestName>
endm

; --------------------------------------------------------------------------------------------------
; Macro:      MarkBrushFree
; Purpose:    Delete the stripe brush created by LineMarkParse.
; Arguments:  Arg1: Name of the LINEMARK (local).

MarkBrushFree macro MarkName:req
  .if MarkName.hStripeBrush != 0
    invoke DeleteObject, MarkName.hStripeBrush
    mov MarkName.hStripeBrush, 0
  .endif
endm


; ==================================================================================================
; Test group
; ==================================================================================================

TestLineMarkFunctions proc TEST_PROC_USES
  local Mark:LINEMARK                                   ;LineMarkParse target
  local IniRes:$Obj(EditorResources)                    ;Line marks of ADE.ini
  local OwnRes:$Obj(EditorResources)                    ;Hand made line marks
  local EdLine:$Obj(EditorLine)
  local cIniFile[MAX_PATH]:CHR
  local dCount:DWORD

  DbgText "Test group: ADE line marks"
  DbgLine

; ==================================================================================================
; StrCCPos  (case sensitive search with lengths, used by LineMarkFind)
; ==================================================================================================
  CheckProc <invoke StrCCPos, offset szHello, 11, offset szNdWorld, 5>, <StrCCPos>
  lea xcx, szHello
  add xcx, 6*sizeof(CHR)
  TestAssert <xax == xcx>, <StrCCPos test 1>
  CheckProc <invoke StrCCPos, offset szHello, 11, offset szNdHello, 5>, <StrCCPos>
  lea xcx, szHello
  TestAssert <xax == xcx>, <StrCCPos test 2>
  CheckProc <invoke StrCCPos, offset szHello, 11, offset szNdD, 1>, <StrCCPos>
  lea xcx, szHello
  add xcx, 10*sizeof(CHR)
  TestAssert <xax == xcx>, <StrCCPos test 3>
  CheckProc <invoke StrCCPos, offset szHello, 11, offset szNdWorldLC, 5>, <StrCCPos>
  TestAssert <xax == NULL>, <StrCCPos test 4 case sensitive>
  CheckProc <invoke StrCCPos, offset szHello, 11, offset szNdHelloEx, 12>, <StrCCPos>
  TestAssert <xax == NULL>, <StrCCPos test 5 needle longer>
  CheckProc <invoke StrCCPos, offset szHello, 11, offset szHello, 11>, <StrCCPos>
  lea xcx, szHello
  TestAssert <xax == xcx>, <StrCCPos test 6 same length>
  CheckProc <invoke StrCCPos, offset szHello, 11, offset szEmpty, 0>, <StrCCPos>
  TestAssert <xax == NULL>, <StrCCPos test 7 empty needle>
  CheckProc <invoke StrCCPos, offset szHello, 4, offset szNdLo, 2>, <StrCCPos>
  TestAssert <xax == NULL>, <StrCCPos test 8 haystack length>
  CheckProc <invoke StrCCPos, offset szAaab, 4, offset szNdAab, 3>, <StrCCPos>
  lea xcx, szAaab
  add xcx, sizeof(CHR)
  TestAssert <xax == xcx>, <StrCCPos test 9 partial match>

; ==================================================================================================
; LineMarkParse  ("Text", line color, stripe color [, opacity])
; ==================================================================================================
  ;Quoted text with a trailing blank, empty stripe color, opacity
  invoke MemZero, addr Mark, sizeof(LINEMARK)
  CheckProc <invoke LineMarkParse, addr Mark, offset szPvQuoted>, <LineMarkParse>
  TestAssert <eax !!= FALSE>, <LineMarkParse test 1>
  TestAssert <Mark.dLength == 8>, <LineMarkParse test 2>
  invoke StrComp, addr Mark.cText, offset szMkError
  TestAssert <eax == 0>, <LineMarkParse test 3>
  TestAssert <Mark.dTint == 0000FFh>, <LineMarkParse test 4 red>
  TestAssert <Mark.dAlpha == 72>, <LineMarkParse test 5>
  TestAssert <Mark.hStripeBrush == 0>, <LineMarkParse test 6 no stripe>
  MarkBrushFree Mark

  ;Unquoted text: trailing blanks removed, default opacity
  invoke MemZero, addr Mark, sizeof(LINEMARK)
  CheckProc <invoke LineMarkParse, addr Mark, offset szPvUnquoted>, <LineMarkParse>
  TestAssert <eax !!= FALSE>, <LineMarkParse test 7>
  TestAssert <Mark.dLength == 6>, <LineMarkParse test 8>
  invoke StrComp, addr Mark.cText, offset szTxFailed
  TestAssert <eax == 0>, <LineMarkParse test 9>
  TestAssert <Mark.dTint == 00C800h>, <LineMarkParse test 10 green>
  TestAssert <Mark.dAlpha == 64>, <LineMarkParse test 11 default opacity>
  MarkBrushFree Mark

  ;Leading blanks are skipped
  invoke MemZero, addr Mark, sizeof(LINEMARK)
  CheckProc <invoke LineMarkParse, addr Mark, offset szPvBlanks>, <LineMarkParse>
  TestAssert <eax !!= FALSE>, <LineMarkParse test 12>
  invoke StrComp, addr Mark.cText, offset szTxAborted
  TestAssert <eax == 0>, <LineMarkParse test 13>
  TestAssert <Mark.dAlpha == 10>, <LineMarkParse test 14>
  MarkBrushFree Mark

  ;Text only: valid, nothing drawn
  invoke MemZero, addr Mark, sizeof(LINEMARK)
  CheckProc <invoke LineMarkParse, addr Mark, offset szPvTextOnly>, <LineMarkParse>
  TestAssert <eax !!= FALSE>, <LineMarkParse test 15>
  TestAssert <Mark.dLength == 9>, <LineMarkParse test 16>
  TestAssert <Mark.dAlpha == 0>, <LineMarkParse test 17>
  TestAssert <Mark.hStripeBrush == 0>, <LineMarkParse test 18>
  MarkBrushFree Mark

  ;Empty text: invalid
  invoke MemZero, addr Mark, sizeof(LINEMARK)
  CheckProc <invoke LineMarkParse, addr Mark, offset szPvEmptyText>, <LineMarkParse>
  TestAssert <eax == FALSE>, <LineMarkParse test 19 empty text>
  TestAssert <Mark.dLength == 0>, <LineMarkParse test 20>
  MarkBrushFree Mark

  ;Empty line color, stripe color only
  invoke MemZero, addr Mark, sizeof(LINEMARK)
  CheckProc <invoke LineMarkParse, addr Mark, offset szPvStripeOnly>, <LineMarkParse>
  TestAssert <eax !!= FALSE>, <LineMarkParse test 21>
  TestAssert <Mark.dAlpha == 0>, <LineMarkParse test 22 no line color>
  TestAssert <Mark.hStripeBrush !!= 0>, <LineMarkParse test 23 stripe brush>
  MarkBrushFree Mark

  ;Opacity is limited to 255
  invoke MemZero, addr Mark, sizeof(LINEMARK)
  CheckProc <invoke LineMarkParse, addr Mark, offset szPvOpacityMax>, <LineMarkParse>
  TestAssert <eax !!= FALSE>, <LineMarkParse test 24>
  TestAssert <Mark.dAlpha == 255>, <LineMarkParse test 25 opacity limit>
  TestAssert <Mark.dTint == 00B0FFh>, <LineMarkParse test 26 orange>
  MarkBrushFree Mark

  ;Too long text is truncated to LINEMARK_CHARS - 1 chars
  invoke MemZero, addr Mark, sizeof(LINEMARK)
  CheckProc <invoke LineMarkParse, addr Mark, offset szPvTooLong>, <LineMarkParse>
  TestAssert <eax !!= FALSE>, <LineMarkParse test 27>
  TestAssert <Mark.dLength == LINEMARK_CHARS - 1>, <LineMarkParse test 28 truncated>
  invoke StrComp, addr Mark.cText, offset szTxTooLong
  TestAssert <eax == 0>, <LineMarkParse test 29>
  MarkBrushFree Mark

; ==================================================================================================
; LineMarkFind / LineMarkAtEnd / LineMarksFree with hand made line marks (independent of ADE.ini)
; ==================================================================================================
  invoke MemZero, addr OwnRes, sizeof($Obj(EditorResources))
  MemAlloc LINEMARK_MAX*sizeof(LINEMARK), MEM_INIT_ZERO
  mov OwnRes.pLineMarks, xax
  .if xax == NULL
    TestFail "LineMarkFind: memory allocation failed - FAIL"
  .else
    ;No line marks
    invoke SetEditorLine, addr EdLine, offset szLnError
    CheckProc <invoke LineMarkFind, addr OwnRes, addr EdLine>, <LineMarkFind>
    TestAssert <xax == NULL>, <LineMarkFind test 1 no marks>

    ;LM0 = "Error " (trailing blank), LM1 = Warn
    mov xax, OwnRes.pLineMarks
    invoke LineMarkParse, xax, offset szPvEndBlank
    mov xax, OwnRes.pLineMarks
    add xax, sizeof(LINEMARK)
    invoke LineMarkParse, xax, offset szPvWarn
    mov OwnRes.dLineMarkCount, 2

    LineCase OwnRes, szLnEndError, offset szTxEndBlank, <LineMarkFind test 2 at end>
    LineCase OwnRes, szLnError, offset szTxEndBlank, <LineMarkFind test 3 whole line>
    LineCase OwnRes, szLnRror, NULL, <LineMarkFind test 4>
    LineCase OwnRes, szLnErrors, NULL, <LineMarkFind test 5>
    LineCase OwnRes, szLnWarn, offset szTxWarn, <LineMarkFind test 6 second mark>
    ;Empty line
    invoke SetEditorLine, addr EdLine, offset szEmpty
    CheckProc <invoke LineMarkFind, addr OwnRes, addr EdLine>, <LineMarkFind>
    TestAssert <xax == NULL>, <LineMarkFind test 7 empty line>

    ;LineMarkAtEnd directly
    invoke SetEditorLine, addr EdLine, offset szLnEndError
    CheckProc <invoke LineMarkAtEnd, OwnRes.pLineMarks, addr EdLine>, <LineMarkAtEnd>
    TestAssert <eax !!= FALSE>, <LineMarkAtEnd test 1>
    invoke SetEditorLine, addr EdLine, offset szLnErrors
    CheckProc <invoke LineMarkAtEnd, OwnRes.pLineMarks, addr EdLine>, <LineMarkAtEnd>
    TestAssert <eax == FALSE>, <LineMarkAtEnd test 2>
    invoke SetEditorLine, addr EdLine, offset szLnWarn
    mov xax, OwnRes.pLineMarks
    add xax, sizeof(LINEMARK)                           ;"Warn" has no trailing blank
    CheckProc <invoke LineMarkAtEnd, xax, addr EdLine>, <LineMarkAtEnd>
    TestAssert <eax == FALSE>, <LineMarkAtEnd test 3 no trailing blank>

    CheckProc <invoke LineMarksFree, addr OwnRes>, <LineMarksFree>
    TestAssert <OwnRes.dLineMarkCount == 0>, <LineMarksFree test 1>
    MemFree OwnRes.pLineMarks
  .endif

; ==================================================================================================
; LineMarkFind with the line marks of ADE.ini ("[OUT Line Marks]")
; ==================================================================================================
  invoke GetEnvironmentVariable, offset szObjAsmEnv, addr cIniFile, MAX_PATH - 40
  .if eax == 0 || eax >= MAX_PATH - 40
    TestFail "ADE.ini: OBJASM_PATH is not set - FAIL"
    ret
  .endif
  invoke StrCat, addr cIniFile, offset szIniRelPath
  invoke GetFileAttributes, addr cIniFile
  .if eax == INVALID_FILE_ATTRIBUTES
    TestFail "ADE.ini: file not found in Projects\X\AsmDevEnv - FAIL"
    ret
  .endif

  invoke MemZero, addr IniRes, sizeof($Obj(EditorResources))
  MemAlloc LINEMARK_MAX*sizeof(LINEMARK), MEM_INIT_ZERO
  mov IniRes.pLineMarks, xax
  .if xax == NULL
    TestFail "ADE.ini: memory allocation failed - FAIL"
    ret
  .endif
  invoke LoadIniMarks, addr IniRes, offset szIniSection, addr cIniFile
  mov dCount, eax
  DbgDec dCount, "Line marks loaded from [OUT Line Marks]"
  TestAssert <dCount !!= 0>, <ADE.ini OUT Line Marks loaded>

  ;Must not be marked
  LineCase IniRes, szOutBuilding,   NULL, <OUT no mark 1 Building project>
  LineCase IniRes, szOutBuildingGt, NULL, <OUT no mark 2 Building project>
  LineCase IniRes, szOutAssembling, NULL, <OUT no mark 3 Assembling>
  LineCase IniRes, szOutSummary,    NULL, <OUT no mark 4 summary>
  LineCase IniRes, szOutPath,       NULL, <OUT no mark 5 path>
  LineCase IniRes, szOutObj,        NULL, <OUT no mark 6 obj>
  LineCase IniRes, szOutExe,        NULL, <OUT no mark 7 exe>
  LineCase IniRes, szOutWarnPrj,    NULL, <OUT no mark 8 Warning project>
  LineCase IniRes, szOutInherit,    NULL, <OUT no mark 9 inheritance>
  LineCase IniRes, szOutBareErr,    NULL, <OUT no mark 10 bare error>
  LineCase IniRes, szOutUpperErr,   NULL, <OUT no mark 11 case sensitive>
  LineCase IniRes, szOutResult,     NULL, <OUT no mark 12 FAILURES>

  ;Must be marked with the first matching entry
  LineCase IniRes, szOutMlErr,      offset szMkError,     <OUT mark 1 ML error>
  LineCase IniRes, szOutOaErr,      offset szMkErrorC,    <OUT mark 2 ObjAsm Error>
  LineCase IniRes, szOutPrjErr,     offset szMkError,     <OUT mark 3 error in Error project>
  LineCase IniRes, szOutLnkErr,     offset szMkError,     <OUT mark 4 LINK error>
  LineCase IniRes, szOutLnkFatal,   offset szMkFatal,     <OUT mark 5 LINK fatal error>
  LineCase IniRes, szOutStars,      offset szMkStars,     <OUT mark 6 Make ERROR>
  LineCase IniRes, szOutFailed,     offset szMkFailed,    <OUT mark 7 FAILED>
  LineCase IniRes, szOutAborted,    offset szMkAborted,   <OUT mark 8 ABORTED>
  LineCase IniRes, szOutMlWarn,     offset szMkWarning,   <OUT mark 9 ML warning>
  LineCase IniRes, szOutUasmWarn,   offset szMkWarningC,  <OUT mark 10 UASM Warning>
  LineCase IniRes, szOutLnkWarn,    offset szMkWarning,   <OUT mark 11 LINK warning>
  LineCase IniRes, szOutSucceeded,  offset szMkSucceeded, <OUT mark 12 succeeded>
  LineCase IniRes, szOutErrAtEnd,   offset szMkError,     <OUT mark 13 error at line end>

  invoke LineMarksFree, addr IniRes
  MemFree IniRes.pLineMarks
  ret
TestLineMarkFunctions endp
