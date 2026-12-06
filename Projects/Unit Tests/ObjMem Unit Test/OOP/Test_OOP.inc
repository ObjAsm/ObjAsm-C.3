; ==================================================================================================
; Title:      Test_OOP.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - OOP runtime.
; Version:    See ObjMemTest.asm
; Notes:      Uses the objects loaded by the project (Primer, Stream, WinPrimer, Button,
;             Hyperlink, ...). Inheritance: Hyperlink -> Button -> WinPrimer -> Streamable -> Primer.
; ==================================================================================================


OOP_UNKNOWN_ID  equ   0FFFFF00h                         ;Not used by any object

.code
TestOOPFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local pTmpl:POINTER, dSize:DWORD, dExpSize:DWORD

  DbgText "Test group: OOP runtime"
  DbgLine

; ==================================================================================================
; GetObjectTemplate  (template address and size of an object ID)
; ==================================================================================================
  CheckProc <invoke GetObjectTemplate, ButtonID>, <GetObjectTemplate>
  mov pTmpl, xax
  mov dSize, ecx
  lea xdx, $ObjTmpl(Button)
  TestAssert <xax == xdx>, <GetObjectTemplate test 1>
  mov dExpSize, sizeof($Obj(Button))
  mov eax, dExpSize
  TestAssert <eax == dSize>, <GetObjectTemplate test 2>

  CheckProc <invoke GetObjectTemplate, HyperlinkID>, <GetObjectTemplate>
  mov dSize, ecx
  lea xdx, $ObjTmpl(Hyperlink)
  TestAssert <xax == xdx>, <GetObjectTemplate test 3>
  mov dExpSize, sizeof($Obj(Hyperlink))
  mov eax, dExpSize
  TestAssert <eax == dSize>, <GetObjectTemplate test 4>

  CheckProc <invoke GetObjectTemplate, PrimerID>, <GetObjectTemplate>
  lea xdx, $ObjTmpl(Primer)
  TestAssert <xax == xdx>, <GetObjectTemplate test 5>

  ;Unknown ID => NULL, size 0 (documented)
  ; Was CRASH (fixed in the library): the object metadata chain (p1stOMD) of this executable is not NULL terminated. The
  ;   "next" POINTER of the last OMD (Primer, emitted first by "POINTER ??1stOMD" in Objects.inc
  ;   while ??1stOMD = NULL) contains the start address of the .data section instead of 0, so
  ;   searching an ID that is not in the chain walks into unrelated data and faults (0xC0000005).
  ;   The ObjMem procs rely on the NULL terminator; the problem is in the OMD chain generation.
  CheckProc <invoke GetObjectTemplate, OOP_UNKNOWN_ID>, <GetObjectTemplate>
  TestAssert <(xax == NULL) && (ecx == 0)>, <GetObjectTemplate test 6>
  ;ID 0 => NULL, size 0
  CheckProc <invoke GetObjectTemplate, 0>, <GetObjectTemplate>
  TestAssert <(xax == NULL) && (ecx == 0)>, <GetObjectTemplate test 7>

  DbgLine

; ==================================================================================================
; GetObjectID  (type ID of an object instance)
; ==================================================================================================
  ;The template has the layout of an instance
  CheckProc <invoke GetObjectID, pTmpl>, <GetObjectID>
  TestAssert <eax == ButtonID>, <GetObjectID test 1>
  lea xax, $ObjTmpl(Stream)
  mov pTemp, xax
  CheckProc <invoke GetObjectID, pTemp>, <GetObjectID>
  TestAssert <eax == StreamID>, <GetObjectID test 2>
  ;NULL => 0
  CheckProc <invoke GetObjectID, NULL>, <GetObjectID>
  TestAssert <eax == 0>, <GetObjectID test 3>

  DbgLine

; ==================================================================================================
; GetAncestorID  (ancestor type ID of an object ID)
; ==================================================================================================
  CheckProc <invoke GetAncestorID, HyperlinkID>, <GetAncestorID>
  TestAssert <eax == ButtonID>, <GetAncestorID test 1>
  CheckProc <invoke GetAncestorID, ButtonID>, <GetAncestorID>
  TestAssert <eax == WinPrimerID>, <GetAncestorID test 2>
  CheckProc <invoke GetAncestorID, StreamID>, <GetAncestorID>
  TestAssert <eax == PrimerID>, <GetAncestorID test 3>
  ;Unknown ID => 0 (documented)
  ; CRASH: the object metadata chain (p1stOMD) of this executable is not NULL terminated. The
  ;   "next" POINTER of the last OMD (Primer, emitted first by "POINTER ??1stOMD" in Objects.inc
  ;   while ??1stOMD = NULL) contains the start address of the .data section instead of 0, so
  ;   searching an ID that is not in the chain walks into unrelated data and faults (0xC0000005).
  ;   The ObjMem procs rely on the NULL terminator; the problem is in the OMD chain generation.
  CheckProc <invoke GetAncestorID, OOP_UNKNOWN_ID>, <GetAncestorID>
  TestAssert <eax == 0>, <GetAncestorID test 4>
  CheckProc <invoke GetAncestorID, 0>, <GetAncestorID>
  TestAssert <eax == 0>, <GetAncestorID test 5>

  DbgLine

; ==================================================================================================
; NewObjInst  (new instance = heap copy of the template)
; ==================================================================================================
  CheckProc <invoke NewObjInst, HyperlinkID>, <NewObjInst>
  mov pTemp, xax
  TestAssert <xax !!= NULL>, <NewObjInst test 1>
  .if pTemp != NULL
    lea xdx, $ObjTmpl(Hyperlink)
    TestAssert <xax !!= xdx>, <NewObjInst test 2>       ;A copy, not the template itself
    invoke GetObjectID, pTemp
    TestAssert <eax == HyperlinkID>, <NewObjInst test 3>
    invoke MemComp, pTemp, addr $ObjTmpl(Hyperlink), sizeof($Obj(Hyperlink))
    TestAssert <eax == 0>, <NewObjInst test 4>
    Destroy pTemp::Hyperlink                            ;Done + MemFree
    mov pTemp, NULL
  .endif

  CheckProc <invoke NewObjInst, ButtonID>, <NewObjInst>
  mov pTemp, xax
  TestAssert <xax !!= NULL>, <NewObjInst test 5>
  .if pTemp != NULL
    invoke GetObjectID, pTemp
    TestAssert <eax == ButtonID>, <NewObjInst test 6>
    invoke MemComp, pTemp, addr $ObjTmpl(Button), sizeof($Obj(Button))
    TestAssert <eax == 0>, <NewObjInst test 7>
    Destroy pTemp::Button
    mov pTemp, NULL
  .endif

  ;Unknown ID => NULL (documented)
  ; Was CRASH (fixed in the library): the object metadata chain (p1stOMD) of this executable is not NULL terminated. The
  ;   "next" POINTER of the last OMD (Primer, emitted first by "POINTER ??1stOMD" in Objects.inc
  ;   while ??1stOMD = NULL) contains the start address of the .data section instead of 0, so
  ;   searching an ID that is not in the chain walks into unrelated data and faults (0xC0000005).
  ;   The ObjMem procs rely on the NULL terminator; the problem is in the OMD chain generation.
  CheckProc <invoke NewObjInst, OOP_UNKNOWN_ID>, <NewObjInst>
  TestAssert <xax == NULL>, <NewObjInst test 8>
  CheckProc <invoke NewObjInst, 0>, <NewObjInst>
  TestAssert <xax == NULL>, <NewObjInst test 9>

  ; skipped: UEFI variant, not callable on Windows
  TestSkip "NewObjInst_UEFI: skipped - UEFI only"

  DbgLine

  ret
TestOOPFunctions endp
