; ==================================================================================================
; Title:      Test_TextColumns.inc
; Author:     G. Friedrich
; Purpose:    ADE unit tests - Tab columns, number checks and string searches.
; Version:    See ADETest_TextColumns.asm
;
; Description:
;   Tested ADE procedures (extracted unchanged into ADE_Extract.inc by BUILD_PRE.cmd):
;     ADE_Helper.inc:     TextColCount, TextIndex2Col, TextCol2Index,
;                         IsBinNumber, IsDecNumber, IsHexNumber, IsOctNumber,
;                         StrCCIPos, StrRCCPos, StrRCCIPos
;     ADE_EditorLine.inc: CHR_xxx flags and CharTable (used by GetCharType)
;   Column model: a TAB advances to the next multiple of the TAB width, counted from the line
;   begin; a TAB width of 0 counts as 1. Example "a<TAB>b", TAB width 4: "a" = column 0,
;   TAB = columns 1..3, "b" = column 4, line width 5.
;   The checks of the section "Sign handling" describe the expected behaviour of a heading sign
;   ("+" or "-"). They may fail with the current ADE code; see the notes there.
; ==================================================================================================


.code
include ADE_Extract.inc                                 ;Generated from the ADE sources


.const
align 4
;Column texts
CStr szATabB,       "a", TAB, "b"                       ;3 chars
CStr szTabTab,      TAB, TAB                            ;2 chars
CStr szTab1,        TAB                                 ;1 char
CStr szAb,          "ab"                                ;2 chars
CStr szMixed,       "ab", TAB, "c", TAB, TAB, "d"       ;7 chars

;Number texts
CStr szBin101b,     "101b"
CStr szBin101Y,     "101Y"
CStr szBinNeg1b,    "-1b"
CStr szBin102b,     "102b"
CStr szBin101,      "101"
CStr szBinB,        "b"
CStr szBinSignB,    "-b"
CStr szDec123,      "123"
CStr szDec123d,     "123d"
CStr szDec42T,      "42T"
CStr szDecNeg5,     "-5"
CStr szDec12a,      "12a"
CStr szDec1p5,      "1.5"
CStr szDecSign,     "+"
CStr szDecSignD,    "+d"
CStr szHex0FFh,     "0FFh"
CStr szHex0h,       "0h"
CStr szHexFFh,      "FFh"
CStr szHex0FF,      "0FF"
CStr szHex0FGh,     "0FGh"
CStr szHexNeg0FFh,  "-0FFh"
CStr szHexPos0Ah,   "+0Ah"
CStr szOct17o,      "17o"
CStr szOct17Q,      "17Q"
CStr szOct18o,      "18o"
CStr szOct17,       "17"
CStr szOctSignO,    "-o"

;Search texts
CStr szHelloW,      "Hello World"                       ;11 chars
CStr szHelloWEx,    "Hello World!"                      ;12 chars
CStr szNdWORLD,     "WORLD"
CStr szNdHelloLC,   "hello"
CStr szNdHELLO,     "HELLO"
CStr szNdXyz,       "xyz"
CStr szNdLlo,       "llo"
CStr szNdD,         "d"
CStr szNdAb,        "ab"
CStr szNdBc,        "bc"
CStr szNdBC,        "BC"
CStr szAbAB,        "abAB"
CStr szAbcAbc,      "abcabc"
CStr szAbaX,        "abaX"
CStr szEmpty,       ""


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  ColRoundTrip
; Purpose:    Check that TextCol2Index(TextIndex2Col(i)) == i for every char index of a text,
;             including the line end, and for some virtual indices behind it (no limit).
; Arguments:  Arg1: -> Text.
;             Arg2: Text length in chars.
;             Arg3: TAB width.
; Return:     eax = Number of mismatches.

ColRoundTrip proc uses xbx xdi xsi pText:PSTRING, dLength:DWORD, dTabWidth:DWORD
  xor esi, esi                                          ;esi = Mismatches
  xor ebx, ebx                                          ;ebx = Char index
  .while ebx <= dLength
    invoke TextIndex2Col, pText, dLength, ebx, dTabWidth
    invoke TextCol2Index, pText, dLength, eax, dTabWidth, TRUE
    .if eax != ebx
      inc esi
    .endif
    inc ebx
  .endw

  ;Virtual chars behind the line end (block mode)
  mov edi, 1
  .while edi <= 3
    mov ebx, dLength
    add ebx, edi
    invoke TextIndex2Col, pText, dLength, ebx, dTabWidth
    invoke TextCol2Index, pText, dLength, eax, dTabWidth, FALSE
    .if eax != ebx
      inc esi
    .endif
    inc edi
  .endw
  mov eax, esi
  ret
ColRoundTrip endp

; --------------------------------------------------------------------------------------------------
; Macro:      PosIs
; Purpose:    Assert that xax points to the char at a given index of a text.
; Arguments:  Arg1: Text label.
;             Arg2: Char index.
;             Arg3: Test name, enclosed in <>.

PosIs macro Text:req, Index:req, TestName:req
  lea xcx, Text
  add xcx, Index*sizeof(CHR)
  TestAssert <xax == xcx>, <TestName>
endm


; ==================================================================================================
; Test group
; ==================================================================================================

TestTextColumnFunctions proc TEST_PROC_USES

  DbgText "Test group: ADE text columns, number checks, string searches"
  DbgLine

; ==================================================================================================
; TextColCount  (columns of a text run, pText, dCount, dStartCol, dTabWidth)
; ==================================================================================================
  CheckProc <invoke TextColCount, offset szATabB, 3, 0, 4>, <TextColCount>
  TestAssert <eax == 5>, <TextColCount test 1 a TAB b>
  CheckProc <invoke TextColCount, offset szATabB, 3, 2, 4>, <TextColCount>
  TestAssert <eax == 3>, <TextColCount test 2 start column 2>
  CheckProc <invoke TextColCount, offset szTab1, 1, 3, 4>, <TextColCount>
  TestAssert <eax == 1>, <TextColCount test 3 TAB one column before the stop>
  CheckProc <invoke TextColCount, offset szTab1, 1, 4, 4>, <TextColCount>
  TestAssert <eax == 4>, <TextColCount test 4 TAB on a stop>
  CheckProc <invoke TextColCount, offset szTabTab, 2, 0, 0>, <TextColCount>
  TestAssert <eax == 2>, <TextColCount test 5 TAB width 0 counts as 1>
  CheckProc <invoke TextColCount, offset szAb, 5, 0, 4>, <TextColCount>
  TestAssert <eax == 2>, <TextColCount test 6 ZTC ends the run>
  CheckProc <invoke TextColCount, NULL, 5, 0, 4>, <TextColCount>
  TestAssert <eax == 0>, <TextColCount test 7 NULL text>
  CheckProc <invoke TextColCount, offset szMixed, 7, 0, 4>, <TextColCount>
  TestAssert <eax == 13>, <TextColCount test 8 mixed TAB width 4>
  CheckProc <invoke TextColCount, offset szMixed, 7, 0, 8>, <TextColCount>
  TestAssert <eax == 25>, <TextColCount test 9 mixed TAB width 8>
  CheckProc <invoke TextColCount, offset szMixed, 7, 0, 1>, <TextColCount>
  TestAssert <eax == 7>, <TextColCount test 10 mixed TAB width 1>

; ==================================================================================================
; TextIndex2Col  (pBuffer, dLength, dCharIndex, dTabWidth)
; ==================================================================================================
  CheckProc <invoke TextIndex2Col, offset szATabB, 3, 0, 4>, <TextIndex2Col>
  TestAssert <eax == 0>, <TextIndex2Col test 1 line begin>
  CheckProc <invoke TextIndex2Col, offset szATabB, 3, 2, 4>, <TextIndex2Col>
  TestAssert <eax == 4>, <TextIndex2Col test 2 after the TAB>
  CheckProc <invoke TextIndex2Col, offset szATabB, 3, 3, 4>, <TextIndex2Col>
  TestAssert <eax == 5>, <TextIndex2Col test 3 line end>
  CheckProc <invoke TextIndex2Col, offset szATabB, 3, 5, 4>, <TextIndex2Col>
  TestAssert <eax == 7>, <TextIndex2Col test 4 virtual chars behind the end>
  CheckProc <invoke TextIndex2Col, NULL, 0, 3, 4>, <TextIndex2Col>
  TestAssert <eax == 3>, <TextIndex2Col test 5 empty line>
  CheckProc <invoke TextIndex2Col, offset szMixed, 7, 5, 4>, <TextIndex2Col>
  TestAssert <eax == 8>, <TextIndex2Col test 6 mixed>

; ==================================================================================================
; TextCol2Index  (pBuffer, dLength, dColumn, dTabWidth, dLimit)
; ==================================================================================================
  CheckProc <invoke TextCol2Index, offset szATabB, 3, 0, 4, TRUE>, <TextCol2Index>
  TestAssert <eax == 0>, <TextCol2Index test 1 column 0>
  CheckProc <invoke TextCol2Index, offset szATabB, 3, 1, 4, TRUE>, <TextCol2Index>
  TestAssert <eax == 1>, <TextCol2Index test 2 TAB begin>
  CheckProc <invoke TextCol2Index, offset szATabB, 3, 2, 4, TRUE>, <TextCol2Index>
  TestAssert <eax == 1>, <TextCol2Index test 3 inside TAB nearer the begin>
  CheckProc <invoke TextCol2Index, offset szATabB, 3, 3, 4, TRUE>, <TextCol2Index>
  TestAssert <eax == 2>, <TextCol2Index test 4 inside TAB nearer the end>
  CheckProc <invoke TextCol2Index, offset szATabB, 3, 4, 4, TRUE>, <TextCol2Index>
  TestAssert <eax == 2>, <TextCol2Index test 5 char after the TAB>
  CheckProc <invoke TextCol2Index, offset szATabB, 3, 5, 4, TRUE>, <TextCol2Index>
  TestAssert <eax == 3>, <TextCol2Index test 6 line end>
  CheckProc <invoke TextCol2Index, offset szATabB, 3, 7, 4, TRUE>, <TextCol2Index>
  TestAssert <eax == 3>, <TextCol2Index test 7 behind the end limited>
  CheckProc <invoke TextCol2Index, offset szATabB, 3, 7, 4, FALSE>, <TextCol2Index>
  TestAssert <eax == 5>, <TextCol2Index test 8 behind the end virtual>
  CheckProc <invoke TextCol2Index, offset szTab1, 1, 3, 8, TRUE>, <TextCol2Index>
  TestAssert <eax == 0>, <TextCol2Index test 9 TAB width 8 column 3>
  CheckProc <invoke TextCol2Index, offset szTab1, 1, 4, 8, TRUE>, <TextCol2Index>
  TestAssert <eax == 1>, <TextCol2Index test 10 TAB width 8 middle goes right>
  CheckProc <invoke TextCol2Index, NULL, 0, 3, 4, FALSE>, <TextCol2Index>
  TestAssert <eax == 3>, <TextCol2Index test 11 empty line virtual>
  CheckProc <invoke TextCol2Index, NULL, 0, 3, 4, TRUE>, <TextCol2Index>
  TestAssert <eax == 0>, <TextCol2Index test 12 empty line limited>
  CheckProc <invoke TextCol2Index, offset szTabTab, 2, 1, 0, TRUE>, <TextCol2Index>
  TestAssert <eax == 1>, <TextCol2Index test 13 TAB width 0 counts as 1>
  CheckProc <invoke TextCol2Index, offset szAb, 5, 9, 4, TRUE>, <TextCol2Index>
  TestAssert <eax == 2>, <TextCol2Index test 14 ZTC ends the line>

  ;Round trips: index => column => index
  invoke ColRoundTrip, offset szATabB, 3, 4
  TestAssert <eax == 0>, <Column round trip 1 a TAB b width 4>
  invoke ColRoundTrip, offset szMixed, 7, 1
  TestAssert <eax == 0>, <Column round trip 2 mixed width 1>
  invoke ColRoundTrip, offset szMixed, 7, 4
  TestAssert <eax == 0>, <Column round trip 3 mixed width 4>
  invoke ColRoundTrip, offset szMixed, 7, 8
  TestAssert <eax == 0>, <Column round trip 4 mixed width 8>
  invoke ColRoundTrip, offset szTabTab, 2, 3
  TestAssert <eax == 0>, <Column round trip 5 two TABs width 3>

; ==================================================================================================
; Number checks  (pStart, dCount)
; ==================================================================================================
  CheckProc <invoke IsBinNumber, offset szBin101b, 4>, <IsBinNumber>
  TestAssert <eax !!= FALSE>, <IsBinNumber test 1 101b>
  CheckProc <invoke IsBinNumber, offset szBin101Y, 4>, <IsBinNumber>
  TestAssert <eax !!= FALSE>, <IsBinNumber test 2 101Y>
  CheckProc <invoke IsBinNumber, offset szBinNeg1b, 3>, <IsBinNumber>
  TestAssert <eax !!= FALSE>, <IsBinNumber test 3 -1b>
  CheckProc <invoke IsBinNumber, offset szBin102b, 4>, <IsBinNumber>
  TestAssert <eax == FALSE>, <IsBinNumber test 4 102b>
  CheckProc <invoke IsBinNumber, offset szBin101, 3>, <IsBinNumber>
  TestAssert <eax == FALSE>, <IsBinNumber test 5 no suffix>
  CheckProc <invoke IsBinNumber, offset szBinB, 1>, <IsBinNumber>
  TestAssert <eax == FALSE>, <IsBinNumber test 6 suffix only>
  CheckProc <invoke IsBinNumber, offset szBin101b, 0>, <IsBinNumber>
  TestAssert <eax == FALSE>, <IsBinNumber test 7 count 0>

  CheckProc <invoke IsDecNumber, offset szDec123, 3>, <IsDecNumber>
  TestAssert <eax !!= FALSE>, <IsDecNumber test 1 123>
  CheckProc <invoke IsDecNumber, offset szDec123d, 4>, <IsDecNumber>
  TestAssert <eax !!= FALSE>, <IsDecNumber test 2 123d>
  CheckProc <invoke IsDecNumber, offset szDec42T, 3>, <IsDecNumber>
  TestAssert <eax !!= FALSE>, <IsDecNumber test 3 42T>
  CheckProc <invoke IsDecNumber, offset szDecNeg5, 2>, <IsDecNumber>
  TestAssert <eax !!= FALSE>, <IsDecNumber test 4 -5>
  CheckProc <invoke IsDecNumber, offset szDec12a, 3>, <IsDecNumber>
  TestAssert <eax == FALSE>, <IsDecNumber test 5 12a>
  CheckProc <invoke IsDecNumber, offset szDec1p5, 3>, <IsDecNumber>
  TestAssert <eax == FALSE>, <IsDecNumber test 6 1.5>
  CheckProc <invoke IsDecNumber, offset szDecSign, 1>, <IsDecNumber>
  TestAssert <eax == FALSE>, <IsDecNumber test 7 sign only>
  CheckProc <invoke IsDecNumber, offset szDec123, 2>, <IsDecNumber>
  TestAssert <eax !!= FALSE>, <IsDecNumber test 8 count limits the text>

  CheckProc <invoke IsHexNumber, offset szHex0FFh, 4>, <IsHexNumber>
  TestAssert <eax !!= FALSE>, <IsHexNumber test 1 0FFh>
  CheckProc <invoke IsHexNumber, offset szHex0h, 2>, <IsHexNumber>
  TestAssert <eax !!= FALSE>, <IsHexNumber test 2 0h>
  CheckProc <invoke IsHexNumber, offset szHexFFh, 3>, <IsHexNumber>
  TestAssert <eax == FALSE>, <IsHexNumber test 3 letter first>
  CheckProc <invoke IsHexNumber, offset szHex0FF, 3>, <IsHexNumber>
  TestAssert <eax == FALSE>, <IsHexNumber test 4 no suffix>
  CheckProc <invoke IsHexNumber, offset szHex0FGh, 4>, <IsHexNumber>
  TestAssert <eax == FALSE>, <IsHexNumber test 5 G is no hex digit>

  CheckProc <invoke IsOctNumber, offset szOct17o, 3>, <IsOctNumber>
  TestAssert <eax !!= FALSE>, <IsOctNumber test 1 17o>
  CheckProc <invoke IsOctNumber, offset szOct17Q, 3>, <IsOctNumber>
  TestAssert <eax !!= FALSE>, <IsOctNumber test 2 17Q>
  CheckProc <invoke IsOctNumber, offset szOct18o, 3>, <IsOctNumber>
  TestAssert <eax == FALSE>, <IsOctNumber test 3 8 is no octal digit>
  CheckProc <invoke IsOctNumber, offset szOct17, 2>, <IsOctNumber>
  TestAssert <eax == FALSE>, <IsOctNumber test 4 no suffix>

  ;Sign handling. Expected: a sign must be followed by at least one digit, and a signed hex
  ;  number is accepted like an unsigned one. Current ADE code (December 2026):
  ;  - IsBinNumber, IsDecNumber, IsOctNumber accept a sign followed only by the suffix ("-b").
  ;  - IsHexNumber tests the first char ([xsi]) for a decimal digit instead of the char after
  ;    the sign ([xsi + xbx]), so "-0FFh" is rejected.
  ;  These checks fail until that is changed, or should be removed if the behaviour is intended
  ;  (e.g. because the syntax highlighter never passes a sign).
  CheckProc <invoke IsBinNumber, offset szBinSignB, 2>, <IsBinNumber>
  TestAssert <eax == FALSE>, <Sign handling test 1 IsBinNumber -b>
  CheckProc <invoke IsDecNumber, offset szDecSignD, 2>, <IsDecNumber>
  TestAssert <eax == FALSE>, <Sign handling test 2 IsDecNumber +d>
  CheckProc <invoke IsOctNumber, offset szOctSignO, 2>, <IsOctNumber>
  TestAssert <eax == FALSE>, <Sign handling test 3 IsOctNumber -o>
  CheckProc <invoke IsHexNumber, offset szHexNeg0FFh, 5>, <IsHexNumber>
  TestAssert <eax !!= FALSE>, <Sign handling test 4 IsHexNumber -0FFh>
  CheckProc <invoke IsHexNumber, offset szHexPos0Ah, 4>, <IsHexNumber>
  TestAssert <eax !!= FALSE>, <Sign handling test 5 IsHexNumber +0Ah>

; ==================================================================================================
; StrCCIPos  (first occurrence, case insensitive)
; ==================================================================================================
  CheckProc <invoke StrCCIPos, offset szHelloW, 11, offset szNdWORLD, 5>, <StrCCIPos>
  PosIs szHelloW, 6, <StrCCIPos test 1>
  CheckProc <invoke StrCCIPos, offset szHelloW, 11, offset szNdHelloLC, 5>, <StrCCIPos>
  PosIs szHelloW, 0, <StrCCIPos test 2 at the begin>
  CheckProc <invoke StrCCIPos, offset szHelloW, 11, offset szNdXyz, 3>, <StrCCIPos>
  TestAssert <xax == NULL>, <StrCCIPos test 3 not found>
  CheckProc <invoke StrCCIPos, offset szHelloW, 11, offset szEmpty, 0>, <StrCCIPos>
  TestAssert <xax == NULL>, <StrCCIPos test 4 empty needle>
  CheckProc <invoke StrCCIPos, offset szHelloW, 3, offset szNdLlo, 3>, <StrCCIPos>
  TestAssert <xax == NULL>, <StrCCIPos test 5 haystack length>
  CheckProc <invoke StrCCIPos, offset szAbAB, 4, offset szNdAb, 2>, <StrCCIPos>
  PosIs szAbAB, 0, <StrCCIPos test 6 first occurrence>
  CheckProc <invoke StrCCIPos, offset szHelloW, 11, offset szHelloWEx, 12>, <StrCCIPos>
  TestAssert <xax == NULL>, <StrCCIPos test 7 needle longer>

; ==================================================================================================
; StrRCCPos  (last occurrence, case sensitive)
; ==================================================================================================
  CheckProc <invoke StrRCCPos, offset szAbcAbc, 6, offset szNdBc, 2>, <StrRCCPos>
  PosIs szAbcAbc, 4, <StrRCCPos test 1 last occurrence>
  CheckProc <invoke StrRCCPos, offset szAbcAbc, 6, offset szNdBC, 2>, <StrRCCPos>
  TestAssert <xax == NULL>, <StrRCCPos test 2 case sensitive>
  CheckProc <invoke StrRCCPos, offset szAbaX, 4, offset szNdAb, 2>, <StrRCCPos>
  PosIs szAbaX, 0, <StrRCCPos test 3 partial match first>
  CheckProc <invoke StrRCCPos, offset szHelloW, 11, offset szNdD, 1>, <StrRCCPos>
  PosIs szHelloW, 10, <StrRCCPos test 4 one char at the end>
  CheckProc <invoke StrRCCPos, offset szHelloW, 11, offset szHelloW, 11>, <StrRCCPos>
  PosIs szHelloW, 0, <StrRCCPos test 5 same length>
  CheckProc <invoke StrRCCPos, offset szHelloW, 11, offset szHelloWEx, 12>, <StrRCCPos>
  TestAssert <xax == NULL>, <StrRCCPos test 6 needle longer>
  CheckProc <invoke StrRCCPos, offset szHelloW, 11, offset szEmpty, 0>, <StrRCCPos>
  TestAssert <xax == NULL>, <StrRCCPos test 7 empty needle>
  CheckProc <invoke StrRCCPos, offset szAbcAbc, 3, offset szNdBc, 2>, <StrRCCPos>
  PosIs szAbcAbc, 1, <StrRCCPos test 8 haystack length>
  CheckProc <invoke StrRCCPos, offset szHelloW, 11, offset szNdXyz, 3>, <StrRCCPos>
  TestAssert <xax == NULL>, <StrRCCPos test 9 not found>

; ==================================================================================================
; StrRCCIPos  (last occurrence, case insensitive)
; ==================================================================================================
  CheckProc <invoke StrRCCIPos, offset szAbAB, 4, offset szNdAb, 2>, <StrRCCIPos>
  PosIs szAbAB, 2, <StrRCCIPos test 1 last occurrence>
  CheckProc <invoke StrRCCIPos, offset szHelloW, 11, offset szNdHELLO, 5>, <StrRCCIPos>
  PosIs szHelloW, 0, <StrRCCIPos test 2 at the begin>
  CheckProc <invoke StrRCCIPos, offset szHelloW, 11, offset szEmpty, 0>, <StrRCCIPos>
  TestAssert <xax == NULL>, <StrRCCIPos test 3 empty needle>
  CheckProc <invoke StrRCCIPos, offset szHelloW, 11, offset szNdXyz, 3>, <StrRCCIPos>
  TestAssert <xax == NULL>, <StrRCCIPos test 4 not found>
  CheckProc <invoke StrRCCIPos, offset szAbcAbc, 3, offset szNdBC, 2>, <StrRCCIPos>
  PosIs szAbcAbc, 1, <StrRCCIPos test 5 haystack length>

  ret
TestTextColumnFunctions endp
