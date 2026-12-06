; ==================================================================================================
; Title:      Test_MStr.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - Managed strings (MStr).
; Version:    See ObjMemTest.asm
;
; Notes:      An MStr is a pointer to MemBlock.bPayload. The MemBlockHeader (wOffset, wFlags, dSize,
;             dUsed) precedes the payload. dUsed includes the ZTC. The procedures that can grow a
;             string (MStrCat*) return the (possibly new) payload pointer: p = MStrCat(p, x).
;             MStrMid/MStrLTrim/MStrRTrim/MStrTrim always return a new MStr. Free with MStrFree.
;             The ObjMem MStr procedures are built with MEMBLOCK_PAYLOAD_GRANULARITY = 16 (ANSI).
; ==================================================================================================


ifndef MEMBLOCK_HEADER_SIZE
  % include &MacPath&MemBlock.inc                       ;MemBlockHeader, MBF_xxx
endif
% include &MacPath&MStr.inc                             ;MSTR_ALL, $OfsCMStrX, ...

MSTR_TEST_DYN_FLAGS equ MBF_DYNAMIC or MBF_WRITABLE     ;Flags of a heap MStr

.const
;" ", TAB, " Hi Pepe", TAB, " "
align 4                                                 ;WIDE strings must be WORD aligned
MStr_BlankSrcW  WORD ' ', 9, ' ', 'H', 'i', ' ', 'P', 'e', 'p', 'e', 9, ' ', 0
MStr_LTrimResW  WORD 'H', 'i', ' ', 'P', 'e', 'p', 'e', 9, ' ', 0
MStr_RTrimResW  WORD ' ', 9, ' ', 'H', 'i', ' ', 'P', 'e', 'p', 'e', 0
MStr_AllBlankW  WORD ' ', 9, ' ', ' ', 0
MStr_BlankSrcA  BYTE ' ', 9, ' ', 'H', 'i', ' ', 'P', 'e', 'p', 'e', 9, ' ', 0
MStr_LTrimResA  BYTE 'H', 'i', ' ', 'P', 'e', 'p', 'e', 9, ' ', 0
MStr_RTrimResA  BYTE ' ', 9, ' ', 'H', 'i', ' ', 'P', 'e', 'p', 'e', 0
MStr_AllBlankA  BYTE ' ', 9, ' ', ' ', 0

.code
TestMStrFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local pMStr:POINTER                                   ;MStr under test
  local pMStr2:POINTER                                  ;Second MStr
  local pOld:POINTER                                    ;Previous payload pointer
  local dSize:DWORD                                     ;Saved payload capacity
  local dCount:DWORD                                    ;Loop counter
  local BigW[256]:WORD                                  ;Expected result of growth tests

  DbgText "Test group: Managed strings (MStr)"
  DbgLine

; ==================================================================================================
; MStrNewFromStrA / MStrNewFromStrW  (new dynamic MStr from a zero terminated string)
; ==================================================================================================
  ;Positive test (WIDE): dUsed = 15*2 + ZTC = 32, flags = DYNAMIC | WRITABLE
  CheckProc <invoke MStrNewFromStrW, 0, $OfsCStrW("Hello Pepe Pepa")>, <MStrNewFromStrW>
  mov pMStr, xax
  .if xax != NULL
    TestPass "MStrNewFromStrW test 1: Pass"
  .else
    TestFail "MStrNewFromStrW test 1: FAIL"
  .endif
  invoke StrCompW, pMStr, $OfsCStrW("Hello Pepe Pepa")
  TestAssert <eax == 0>, <MStrNewFromStrW test 2>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 32>, <MStrNewFromStrW test 3>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.wFlags == MSTR_TEST_DYN_FLAGS>, <MStrNewFromStrW test 4>
  ;Capacity >= dUsed + 16 (payload granularity) and payload 16 byte aligned
  mov xax, pMStr
  .if [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize >= 32 + 16
    TestPass "MStrNewFromStrW test 5: Pass"
  .else
    TestFail "MStrNewFromStrW test 5: FAIL"
  .endif
  mov xax, pMStr
  test eax, 15                                          ;Payload alignment
  TestAssert <ZERO?>, <MStrNewFromStrW test 6>
  invoke MStrFree, pMStr

  ;Edge test: minimal size larger than the string
  CheckProc <invoke MStrNewFromStrW, 200, $OfsCStrW("Hi")>, <MStrNewFromStrW>
  mov pMStr, xax
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 6>, <MStrNewFromStrW test 7>
  mov xax, pMStr
  .if [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize >= 200
    TestPass "MStrNewFromStrW test 8: Pass"
  .else
    TestFail "MStrNewFromStrW test 8: FAIL"
  .endif
  invoke MStrFree, pMStr

  ;Edge test: NULL source -> empty MStr (dUsed = ZTC only)
  CheckProc <invoke MStrNewFromStrW, 0, NULL>, <MStrNewFromStrW>
  mov pMStr, xax
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 2>, <MStrNewFromStrW test 9>
  invoke StrCompW, pMStr, addr szEmpty
  TestAssert <eax == 0>, <MStrNewFromStrW test 10>
  invoke MStrFree, pMStr

  ;Edge test: empty source string
  CheckProc <invoke MStrNewFromStrW, 0, addr szEmpty>, <MStrNewFromStrW>
  mov pMStr, xax
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 2>, <MStrNewFromStrW test 11>
  invoke MStrFree, pMStr

  ;Positive test (ANSI): dUsed = 15 + ZTC = 16
  CheckProc <invoke MStrNewFromStrA, 0, $OfsCStrA("Hello Pepe Pepa")>, <MStrNewFromStrA>
  mov pMStr, xax
  .if xax != NULL
    TestPass "MStrNewFromStrA test 1: Pass"
  .else
    TestFail "MStrNewFromStrA test 1: FAIL"
  .endif
  invoke StrCompA, pMStr, $OfsCStrA("Hello Pepe Pepa")
  TestAssert <eax == 0>, <MStrNewFromStrA test 2>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 16>, <MStrNewFromStrA test 3>
  invoke MStrFree, pMStr

  ;Edge test: NULL source -> empty MStr
  CheckProc <invoke MStrNewFromStrA, 0, NULL>, <MStrNewFromStrA>
  mov pMStr, xax
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 1>, <MStrNewFromStrA test 4>
  invoke StrCompA, pMStr, addr szEmpty
  TestAssert <eax == 0>, <MStrNewFromStrA test 5>
  invoke MStrFree, pMStr

  DbgLine

; ==================================================================================================
; MStrNewFromMem  (new dynamic MStr from a memory block)
; ==================================================================================================
  ;Positive test: copy 4 bytes, dUsed = 4
  CheckProc <invoke MStrNewFromMem, 0, $OfsCStrA("ABCDEF"), 4>, <MStrNewFromMem>
  mov pMStr, xax
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 4>, <MStrNewFromMem test 1>
  invoke MemComp, pMStr, $OfsCStrA("ABCD"), 4
  TestAssert <eax == 0>, <MStrNewFromMem test 2>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.wFlags == MSTR_TEST_DYN_FLAGS>, <MStrNewFromMem test 3>
  invoke MStrFree, pMStr

  ;Edge test: NULL source, payload not initialized, dUsed = Arg3, capacity >= Arg1
  CheckProc <invoke MStrNewFromMem, 64, NULL, 10>, <MStrNewFromMem>
  mov pMStr, xax
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 10>, <MStrNewFromMem test 4>
  mov xax, pMStr
  .if [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize >= 64
    TestPass "MStrNewFromMem test 5: Pass"
  .else
    TestFail "MStrNewFromMem test 5: FAIL"
  .endif
  invoke MStrFree, pMStr

  ;Edge test: source size larger than the minimal size -> capacity >= source size
  CheckProc <invoke MStrNewFromMem, 2, $OfsCStrA("0123456789012345678901234567890123456789"), 41>, <MStrNewFromMem>
  mov pMStr, xax
  .if [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize >= 41
    TestPass "MStrNewFromMem test 6: Pass"
  .else
    TestFail "MStrNewFromMem test 6: FAIL"
  .endif
  invoke StrCompA, pMStr, $OfsCStrA("0123456789012345678901234567890123456789")
  TestAssert <eax == 0>, <MStrNewFromMem test 7>
  invoke MStrFree, pMStr

  DbgLine

; ==================================================================================================
; MStrNew  (new dynamic MStr copied from another MStr)
; ==================================================================================================
  ;Positive test: copy of a dynamic MStr
  invoke MStrNewFromStrW, 0, $OfsCStrW("Hello Pepe Pepa")
  mov pMStr, xax
  CheckProc <invoke MStrNew, 0, pMStr>, <MStrNew>
  mov pMStr2, xax
  .if xax != NULL && xax != pMStr
    TestPass "MStrNew test 1: Pass"
  .else
    TestFail "MStrNew test 1: FAIL"
  .endif
  invoke StrCompW, pMStr2, $OfsCStrW("Hello Pepe Pepa")
  TestAssert <eax == 0>, <MStrNew test 2>
  mov xax, pMStr2
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 32>, <MStrNew test 3>
  invoke MStrFree, pMStr2
  invoke MStrFree, pMStr

  ;Positive test: copy of a static read only MStr becomes dynamic and writable
  mov xax, $OfsCMStrW("Static")
  mov pMStr, xax
  CheckProc <invoke MStrNew, 100, pMStr>, <MStrNew>
  mov pMStr2, xax
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.wFlags == MSTR_TEST_DYN_FLAGS>, <MStrNew test 4>
  invoke StrCompW, pMStr2, $OfsCStrW("Static")
  TestAssert <eax == 0>, <MStrNew test 5>
  mov xax, pMStr2
  .if [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize >= 100
    TestPass "MStrNew test 6: Pass"
  .else
    TestFail "MStrNew test 6: FAIL"
  .endif
  invoke MStrFree, pMStr2

  DbgLine

; ==================================================================================================
; MStrSize  (dUsed, including the ZTC)
; ==================================================================================================
  ;Positive test (WIDE)
  invoke MStrNewFromStrW, 0, $OfsCStrW("Hello Pepe Pepa")
  mov pMStr, xax
  CheckProc <invoke MStrSize, pMStr>, <MStrSize>
  TestAssert <eax == 32>, <MStrSize test 1>
  invoke MStrFree, pMStr

  ;Positive test: static ANSI MStr
  CheckProc <invoke MStrSize, $OfsCMStrA("Hello")>, <MStrSize>
  TestAssert <eax == 6>, <MStrSize test 2>

  ;Edge test: empty MStr
  invoke MStrNewFromStrW, 0, NULL
  mov pMStr, xax
  CheckProc <invoke MStrSize, pMStr>, <MStrSize>
  TestAssert <eax == 2>, <MStrSize test 3>
  invoke MStrFree, pMStr

  DbgLine

; ==================================================================================================
; MStrLengthA / MStrLengthW  (character count without the ZTC)
; ==================================================================================================
  ;Positive test (WIDE)
  invoke MStrNewFromStrW, 0, $OfsCStrW("Hello Pepe Pepa")
  mov pMStr, xax
  CheckProc <invoke MStrLengthW, pMStr>, <MStrLengthW>
  TestAssert <eax == 15>, <MStrLengthW test 1>
  invoke MStrFree, pMStr

  ;Edge test: empty MStr
  invoke MStrNewFromStrW, 0, NULL
  mov pMStr, xax
  CheckProc <invoke MStrLengthW, pMStr>, <MStrLengthW>
  TestAssert <eax == 0>, <MStrLengthW test 2>
  invoke MStrFree, pMStr

  ;Edge test: uninitialized MStr (dUsed = 0)
  invoke MStrNewFromMem, 16, NULL, 0
  mov pMStr, xax
  CheckProc <invoke MStrLengthW, pMStr>, <MStrLengthW>
  TestAssert <eax == 0>, <MStrLengthW test 3>
  invoke MStrFree, pMStr

  ;Positive test (ANSI)
  invoke MStrNewFromStrA, 0, $OfsCStrA("Hello Pepe Pepa")
  mov pMStr, xax
  CheckProc <invoke MStrLengthA, pMStr>, <MStrLengthA>
  TestAssert <eax == 15>, <MStrLengthA test 1>
  invoke MStrFree, pMStr

  ;Edge test: empty static ANSI MStr / uninitialized MStr
  invoke MStrNewFromStrA, 0, NULL
  mov pMStr, xax
  CheckProc <invoke MStrLengthA, pMStr>, <MStrLengthA>
  TestAssert <eax == 0>, <MStrLengthA test 2>
  invoke MStrFree, pMStr
  invoke MStrNewFromMem, 16, NULL, 0
  mov pMStr, xax
  CheckProc <invoke MStrLengthA, pMStr>, <MStrLengthA>
  TestAssert <eax == 0>, <MStrLengthA test 3>
  invoke MStrFree, pMStr

  DbgLine

; ==================================================================================================
; MStrCatW  (concatenate 2 MStrs, p = MStrCatW(p, x))
; ==================================================================================================
  ;Positive test: enough capacity -> in place, same pointer
  invoke MStrNewFromStrW, 0, $OfsCStrW("Hello ")
  mov pMStr, xax
  mov pOld, xax
  invoke MStrNewFromStrW, 0, $OfsCStrW("Pepe")
  mov pMStr2, xax
  CheckProc <invoke MStrCatW, pMStr, pMStr2>, <MStrCatW>
  mov pMStr, xax
  TestAssert <xax == pOld>, <MStrCatW test 1>
  invoke StrCompW, pMStr, $OfsCStrW("Hello Pepe")
  TestAssert <eax == 0>, <MStrCatW test 2>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 22>, <MStrCatW test 3>
  invoke MStrLengthW, pMStr
  TestAssert <eax == 10>, <MStrCatW test 4>

  ;Edge test: self concatenation
  CheckProc <invoke MStrCatW, pMStr, pMStr>, <MStrCatW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW("Hello PepeHello Pepe")
  TestAssert <eax == 0>, <MStrCatW test 5>
  invoke MStrLengthW, pMStr
  TestAssert <eax == 20>, <MStrCatW test 6>
  invoke MStrFree, pMStr

  ;Edge test: growth beyond the initial capacity (20 x "Pepe" appended to "Hello")
  invoke MStrNewFromStrW, 0, $OfsCStrW("Hello")
  mov pMStr, xax
  mov pOld, xax
  mov ecx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize
  mov dSize, ecx
  invoke StrCopyW, addr BigW, $OfsCStrW("Hello")
  mov dCount, 19
  .repeat
    invoke MStrCatW, pMStr, pMStr2
    .break .if xax == NULL
    mov pMStr, xax
    invoke StrCatW, addr BigW, $OfsCStrW("Pepe")
    dec dCount
  .until ZERO?
  invoke StrCatW, addr BigW, $OfsCStrW("Pepe")
  CheckProc <invoke MStrCatW, pMStr, pMStr2>, <MStrCatW>
  .if xax != NULL
    mov pMStr, xax
    TestPass "MStrCatW test 7: Pass"
  .else
    TestFail "MStrCatW test 7: FAIL"
  .endif
  invoke StrCompW, pMStr, addr BigW
  TestAssert <eax == 0>, <MStrCatW test 8>
  invoke MStrLengthW, pMStr
  TestAssert <eax == 85>, <MStrCatW test 9>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 172>, <MStrCatW test 10>
  mov xax, pMStr
  mov ecx, dSize
  mov edx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize
  .if edx > ecx && edx >= 172 && xax != pOld
    TestPass "MStrCatW test 11: Pass"
  .else
    TestFail "MStrCatW test 11: FAIL"
  .endif
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.wFlags == MSTR_TEST_DYN_FLAGS>, <MStrCatW test 12>
  invoke MStrFree, pMStr

  ;Edge test: read only static destination -> new MStr, destination unchanged
  mov xax, $OfsCMStrW("Const ")
  mov pOld, xax
  CheckProc <invoke MStrCatW, pOld, pMStr2>, <MStrCatW>
  mov pMStr, xax
  .if xax != NULL && xax != pOld
    TestPass "MStrCatW test 13: Pass"
  .else
    TestFail "MStrCatW test 13: FAIL"
  .endif
  invoke StrCompW, pMStr, $OfsCStrW("Const Pepe")
  TestAssert <eax == 0>, <MStrCatW test 14>
  invoke StrCompW, pOld, $OfsCStrW("Const ")
  TestAssert <eax == 0>, <MStrCatW test 15>
  invoke MStrFree, pMStr

  ;Edge test: empty source is a no-op
  invoke MStrNewFromStrW, 0, $OfsCStrW("Hello")
  mov pMStr, xax
  invoke MStrNewFromStrW, 0, NULL
  mov pTemp, xax
  CheckProc <invoke MStrCatW, pMStr, pTemp>, <MStrCatW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW("Hello")
  TestAssert <eax == 0>, <MStrCatW test 16>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 12>, <MStrCatW test 17>
  invoke MStrFree, pTemp
  invoke MStrFree, pMStr
  invoke MStrFree, pMStr2

  DbgLine

; ==================================================================================================
; MStrCatA  (concatenate 2 ANSI MStrs)
; ==================================================================================================
  ;Positive test
  invoke MStrNewFromStrA, 0, $OfsCStrA("Hello ")
  mov pMStr, xax
  invoke MStrNewFromStrA, 0, $OfsCStrA("Pepe")
  mov pMStr2, xax
  CheckProc <invoke MStrCatA, pMStr, pMStr2>, <MStrCatA>
  mov pMStr, xax
  invoke StrCompA, pMStr, $OfsCStrA("Hello Pepe")
  TestAssert <eax == 0>, <MStrCatA test 1>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 11>, <MStrCatA test 2>

  ;Edge test: growth (30 x "Pepe" appended)
  mov dCount, 30
  .repeat
    invoke MStrCatA, pMStr, pMStr2
    .break .if xax == NULL
    mov pMStr, xax
    dec dCount
  .until ZERO?
  invoke MStrLengthA, pMStr
  TestAssert <eax == 130>, <MStrCatA test 3>
  invoke StrCCompA, pMStr, $OfsCStrA("Hello PepePepe"), 14
  TestAssert <eax == 0>, <MStrCatA test 4>
  mov xcx, pMStr
  add xcx, 126
  invoke StrCompA, xcx, $OfsCStrA("Pepe")
  TestAssert <eax == 0>, <MStrCatA test 5>
  invoke MStrFree, pMStr

  ;Edge test: uninitialized destination (dUsed = 0) is treated as empty
  invoke MStrNewFromMem, 16, NULL, 0
  mov pMStr, xax
  CheckProc <invoke MStrCatA, pMStr, pMStr2>, <MStrCatA>
  mov pMStr, xax
  invoke StrCompA, pMStr, $OfsCStrA("Pepe")
  TestAssert <eax == 0>, <MStrCatA test 6>
  invoke MStrFree, pMStr
  invoke MStrFree, pMStr2

  DbgLine

; ==================================================================================================
; MStrCatChrA / MStrCatChrW  (append one character)
; ==================================================================================================
  ;Positive test (WIDE)
  invoke MStrNewFromStrW, 0, $OfsCStrW("Pep")
  mov pMStr, xax
  CheckProc <invoke MStrCatChrW, pMStr, 'e'>, <MStrCatChrW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW("Pepe")
  TestAssert <eax == 0>, <MStrCatChrW test 1>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 10>, <MStrCatChrW test 2>

  ;Edge test: growth (100 x 'x')
  mov dCount, 99
  .repeat
    invoke MStrCatChrW, pMStr, 'x'
    .break .if xax == NULL
    mov pMStr, xax
    dec dCount
  .until ZERO?
  CheckProc <invoke MStrCatChrW, pMStr, 'x'>, <MStrCatChrW>
  mov pMStr, xax
  invoke MStrLengthW, pMStr
  TestAssert <eax == 104>, <MStrCatChrW test 3>
  mov xcx, pMStr
  xor edx, edx                                          ;Mismatch counter
  mov eax, 4
  .while eax < 104
    .if WORD ptr [xcx + 2*xax] != 'x'
      inc edx
    .endif
    inc eax
  .endw
  .if WORD ptr [xcx + 2*104] != 0
    inc edx
  .endif
  TestAssert <edx == 0>, <MStrCatChrW test 4>
  invoke StrCCompW, pMStr, $OfsCStrW("Pepex"), 5
  TestAssert <eax == 0>, <MStrCatChrW test 5>
  invoke MStrFree, pMStr

  ;Edge test: append to an empty MStr
  invoke MStrNewFromStrW, 0, NULL
  mov pMStr, xax
  CheckProc <invoke MStrCatChrW, pMStr, 'P'>, <MStrCatChrW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW("P")
  TestAssert <eax == 0>, <MStrCatChrW test 6>
  invoke MStrFree, pMStr

  ;Positive test (ANSI)
  invoke MStrNewFromStrA, 0, $OfsCStrA("Pep")
  mov pMStr, xax
  CheckProc <invoke MStrCatChrA, pMStr, 'e'>, <MStrCatChrA>
  mov pMStr, xax
  invoke StrCompA, pMStr, $OfsCStrA("Pepe")
  TestAssert <eax == 0>, <MStrCatChrA test 1>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 5>, <MStrCatChrA test 2>

  ;Edge test: growth (60 x 'y')
  mov dCount, 60
  .repeat
    invoke MStrCatChrA, pMStr, 'y'
    .break .if xax == NULL
    mov pMStr, xax
    dec dCount
  .until ZERO?
  invoke MStrLengthA, pMStr
  TestAssert <eax == 64>, <MStrCatChrA test 3>
  mov xcx, pMStr
  xor edx, edx
  mov eax, 4
  .while eax < 64
    .if BYTE ptr [xcx + xax] != 'y'
      inc edx
    .endif
    inc eax
  .endw
  .if BYTE ptr [xcx + 64] != 0
    inc edx
  .endif
  TestAssert <edx == 0>, <MStrCatChrA test 4>
  invoke MStrFree, pMStr

  DbgLine

; ==================================================================================================
; MStrCatStrA / MStrCatStrW  (append a regular zero terminated string)
; ==================================================================================================
  ;Positive test (WIDE)
  invoke MStrNewFromStrW, 0, $OfsCStrW("Hello ")
  mov pMStr, xax
  CheckProc <invoke MStrCatStrW, pMStr, $OfsCStrW("Pepe")>, <MStrCatStrW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW("Hello Pepe")
  TestAssert <eax == 0>, <MStrCatStrW test 1>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 22>, <MStrCatStrW test 2>

  ;Edge test: NULL source -> nothing appended, same pointer
  mov xax, pMStr
  mov pOld, xax
  CheckProc <invoke MStrCatStrW, pMStr, NULL>, <MStrCatStrW>
  TestAssert <xax == pOld>, <MStrCatStrW test 3>
  invoke StrCompW, pMStr, $OfsCStrW("Hello Pepe")
  TestAssert <eax == 0>, <MStrCatStrW test 4>

  ;Edge test: source points into the destination payload ("Pepe" at char 6)
  mov xax, pMStr
  add xax, 6*sizeof(WORD)
  mov pTemp, xax
  CheckProc <invoke MStrCatStrW, pMStr, pTemp>, <MStrCatStrW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW("Hello PepePepe")
  TestAssert <eax == 0>, <MStrCatStrW test 5>

  ;Edge test: growth with a long string (60 chars)
  CheckProc <invoke MStrCatStrW, pMStr, $OfsCStrW("012345678901234567890123456789012345678901234567890123456789")>, <MStrCatStrW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW("Hello PepePepe012345678901234567890123456789012345678901234567890123456789")
  TestAssert <eax == 0>, <MStrCatStrW test 6>
  invoke MStrLengthW, pMStr
  TestAssert <eax == 74>, <MStrCatStrW test 7>
  invoke MStrFree, pMStr

  ;Positive test (ANSI)
  invoke MStrNewFromStrA, 0, $OfsCStrA("Hello ")
  mov pMStr, xax
  CheckProc <invoke MStrCatStrA, pMStr, $OfsCStrA("Pepe")>, <MStrCatStrA>
  mov pMStr, xax
  invoke StrCompA, pMStr, $OfsCStrA("Hello Pepe")
  TestAssert <eax == 0>, <MStrCatStrA test 1>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 11>, <MStrCatStrA test 2>

  ;Edge test: growth with a long string (60 chars)
  CheckProc <invoke MStrCatStrA, pMStr, $OfsCStrA("012345678901234567890123456789012345678901234567890123456789")>, <MStrCatStrA>
  mov pMStr, xax
  invoke StrCompA, pMStr, $OfsCStrA("Hello Pepe012345678901234567890123456789012345678901234567890123456789")
  TestAssert <eax == 0>, <MStrCatStrA test 3>

  ;Edge test: NULL source
  mov xax, pMStr
  mov pOld, xax
  CheckProc <invoke MStrCatStrA, pMStr, NULL>, <MStrCatStrA>
  TestAssert <xax == pOld>, <MStrCatStrA test 4>
  invoke MStrFree, pMStr

  DbgLine

; ==================================================================================================
; MStrMidA / MStrMidW  (new MStr with a substring; negative start counts from the end)
; ==================================================================================================
  invoke MStrNewFromStrW, 0, $OfsCStrW("Hello Pepe Pepa")
  mov pMStr2, xax

  ;Positive test: Mid(6, 4) = "Pepe"
  CheckProc <invoke MStrMidW, pMStr2, 6, 4>, <MStrMidW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW("Pepe")
  TestAssert <eax == 0>, <MStrMidW test 1>
  invoke MStrLengthW, pMStr
  TestAssert <eax == 4>, <MStrMidW test 2>
  invoke MStrFree, pMStr

  ;Positive test: Mid(-4, MSTR_ALL) = "Pepa"
  CheckProc <invoke MStrMidW, pMStr2, -4, MSTR_ALL>, <MStrMidW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW("Pepa")
  TestAssert <eax == 0>, <MStrMidW test 3>
  invoke MStrFree, pMStr

  ;Edge test: Mid(-100, MSTR_ALL) = whole string
  CheckProc <invoke MStrMidW, pMStr2, -100, MSTR_ALL>, <MStrMidW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW("Hello Pepe Pepa")
  TestAssert <eax == 0>, <MStrMidW test 4>
  invoke MStrFree, pMStr

  ;Edge test: Mid(-20, 7) = 5 chars before the start are dropped -> "He"
  CheckProc <invoke MStrMidW, pMStr2, -20, 7>, <MStrMidW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW("He")
  TestAssert <eax == 0>, <MStrMidW test 5>
  invoke MStrFree, pMStr

  ;Edge test: count clamped at the end: Mid(10, 100) = " Pepa"
  CheckProc <invoke MStrMidW, pMStr2, 10, 100>, <MStrMidW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW(" Pepa")
  TestAssert <eax == 0>, <MStrMidW test 6>
  invoke MStrFree, pMStr

  ;Edge test: start beyond the end -> empty MStr
  CheckProc <invoke MStrMidW, pMStr2, 15, 3>, <MStrMidW>
  mov pMStr, xax
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 2>, <MStrMidW test 7>
  invoke StrCompW, pMStr, addr szEmpty
  TestAssert <eax == 0>, <MStrMidW test 8>
  invoke MStrFree, pMStr

  ;Edge test: count 0 -> empty MStr
  CheckProc <invoke MStrMidW, pMStr2, 0, 0>, <MStrMidW>
  mov pMStr, xax
  invoke MStrLengthW, pMStr
  TestAssert <eax == 0>, <MStrMidW test 9>
  invoke MStrFree, pMStr

  ;Edge test: range ends before the first char -> empty MStr
  CheckProc <invoke MStrMidW, pMStr2, -20, 3>, <MStrMidW>
  mov pMStr, xax
  invoke MStrLengthW, pMStr
  TestAssert <eax == 0>, <MStrMidW test 10>
  invoke MStrFree, pMStr

  ;Edge test: source not modified
  invoke StrCompW, pMStr2, $OfsCStrW("Hello Pepe Pepa")
  TestAssert <eax == 0>, <MStrMidW test 11>
  invoke MStrFree, pMStr2

  ;Positive tests (ANSI)
  invoke MStrNewFromStrA, 0, $OfsCStrA("Hello Pepe Pepa")
  mov pMStr2, xax
  CheckProc <invoke MStrMidA, pMStr2, 6, 4>, <MStrMidA>
  mov pMStr, xax
  invoke StrCompA, pMStr, $OfsCStrA("Pepe")
  TestAssert <eax == 0>, <MStrMidA test 1>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 5>, <MStrMidA test 2>
  invoke MStrFree, pMStr

  CheckProc <invoke MStrMidA, pMStr2, -4, MSTR_ALL>, <MStrMidA>
  mov pMStr, xax
  invoke StrCompA, pMStr, $OfsCStrA("Pepa")
  TestAssert <eax == 0>, <MStrMidA test 3>
  invoke MStrFree, pMStr

  CheckProc <invoke MStrMidA, pMStr2, 20, 3>, <MStrMidA>
  mov pMStr, xax
  invoke StrCompA, pMStr, addr szEmpty
  TestAssert <eax == 0>, <MStrMidA test 4>
  invoke MStrFree, pMStr
  invoke MStrFree, pMStr2

  DbgLine

; ==================================================================================================
; MStrLTrimW / MStrRTrimW / MStrTrimW  (new trimmed MStr, spaces and TABs only)
; ==================================================================================================
  invoke MStrNewFromStrW, 0, offset MStr_BlankSrcW
  mov pMStr2, xax

  ;MStrLTrimW: " \t Hi Pepe\t " -> "Hi Pepe\t " (9 chars, dUsed = 20)
  CheckProc <invoke MStrLTrimW, pMStr2>, <MStrLTrimW>
  mov pMStr, xax
  invoke StrCompW, pMStr, offset MStr_LTrimResW
  TestAssert <eax == 0>, <MStrLTrimW test 1>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 20>, <MStrLTrimW test 2>
  invoke MStrFree, pMStr

  ;MStrRTrimW: -> " \t Hi Pepe" (10 chars, dUsed = 22)
  CheckProc <invoke MStrRTrimW, pMStr2>, <MStrRTrimW>
  mov pMStr, xax
  invoke StrCompW, pMStr, offset MStr_RTrimResW
  TestAssert <eax == 0>, <MStrRTrimW test 1>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 22>, <MStrRTrimW test 2>
  invoke MStrFree, pMStr

  ;MStrTrimW: -> "Hi Pepe" (7 chars, dUsed = 16)
  CheckProc <invoke MStrTrimW, pMStr2>, <MStrTrimW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW("Hi Pepe")
  TestAssert <eax == 0>, <MStrTrimW test 1>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 16>, <MStrTrimW test 2>
  invoke MStrFree, pMStr

  ;The source is not modified
  invoke StrCompW, pMStr2, offset MStr_BlankSrcW
  TestAssert <eax == 0>, <MStrTrimW test 3>
  invoke MStrFree, pMStr2

  ;Edge tests: all blanks -> empty MStr
  invoke MStrNewFromStrW, 0, offset MStr_AllBlankW
  mov pMStr2, xax
  CheckProc <invoke MStrLTrimW, pMStr2>, <MStrLTrimW>
  mov pMStr, xax
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 2>, <MStrLTrimW test 3>
  invoke StrCompW, pMStr, addr szEmpty
  TestAssert <eax == 0>, <MStrLTrimW test 4>
  invoke MStrFree, pMStr
  CheckProc <invoke MStrRTrimW, pMStr2>, <MStrRTrimW>
  mov pMStr, xax
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 2>, <MStrRTrimW test 3>
  invoke StrCompW, pMStr, addr szEmpty
  TestAssert <eax == 0>, <MStrRTrimW test 4>
  invoke MStrFree, pMStr
  CheckProc <invoke MStrTrimW, pMStr2>, <MStrTrimW>
  mov pMStr, xax
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 2>, <MStrTrimW test 4>
  invoke StrCompW, pMStr, addr szEmpty
  TestAssert <eax == 0>, <MStrTrimW test 5>
  invoke MStrFree, pMStr
  invoke MStrFree, pMStr2

  ;Edge test: nothing to trim
  invoke MStrNewFromStrW, 0, $OfsCStrW("Pepe")
  mov pMStr2, xax
  CheckProc <invoke MStrTrimW, pMStr2>, <MStrTrimW>
  mov pMStr, xax
  invoke StrCompW, pMStr, $OfsCStrW("Pepe")
  TestAssert <eax == 0>, <MStrTrimW test 6>
  invoke MStrFree, pMStr
  invoke MStrFree, pMStr2

  ;Edge test: empty MStr
  invoke MStrNewFromStrW, 0, NULL
  mov pMStr2, xax
  CheckProc <invoke MStrTrimW, pMStr2>, <MStrTrimW>
  mov pMStr, xax
  invoke MStrLengthW, pMStr
  TestAssert <eax == 0>, <MStrTrimW test 7>
  invoke MStrFree, pMStr
  invoke MStrFree, pMStr2

  DbgLine

; ==================================================================================================
; MStrLTrimA / MStrRTrimA / MStrTrimA  (ANSI)
; ==================================================================================================
  invoke MStrNewFromStrA, 0, offset MStr_BlankSrcA
  mov pMStr2, xax

  CheckProc <invoke MStrLTrimA, pMStr2>, <MStrLTrimA>
  mov pMStr, xax
  invoke StrCompA, pMStr, offset MStr_LTrimResA
  TestAssert <eax == 0>, <MStrLTrimA test 1>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 10>, <MStrLTrimA test 2>
  invoke MStrFree, pMStr

  CheckProc <invoke MStrRTrimA, pMStr2>, <MStrRTrimA>
  mov pMStr, xax
  invoke StrCompA, pMStr, offset MStr_RTrimResA
  TestAssert <eax == 0>, <MStrRTrimA test 1>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 11>, <MStrRTrimA test 2>
  invoke MStrFree, pMStr

  CheckProc <invoke MStrTrimA, pMStr2>, <MStrTrimA>
  mov pMStr, xax
  invoke StrCompA, pMStr, $OfsCStrA("Hi Pepe")
  TestAssert <eax == 0>, <MStrTrimA test 1>
  mov xax, pMStr
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 8>, <MStrTrimA test 2>
  invoke MStrFree, pMStr

  invoke StrCompA, pMStr2, offset MStr_BlankSrcA
  TestAssert <eax == 0>, <MStrTrimA test 3>
  invoke MStrFree, pMStr2

  ;Edge tests: all blanks -> empty MStr
  invoke MStrNewFromStrA, 0, offset MStr_AllBlankA
  mov pMStr2, xax
  CheckProc <invoke MStrLTrimA, pMStr2>, <MStrLTrimA>
  mov pMStr, xax
  invoke StrCompA, pMStr, addr szEmpty
  TestAssert <eax == 0>, <MStrLTrimA test 3>
  invoke MStrFree, pMStr
  CheckProc <invoke MStrRTrimA, pMStr2>, <MStrRTrimA>
  mov pMStr, xax
  invoke StrCompA, pMStr, addr szEmpty
  TestAssert <eax == 0>, <MStrRTrimA test 3>
  invoke MStrFree, pMStr
  CheckProc <invoke MStrTrimA, pMStr2>, <MStrTrimA>
  mov pMStr, xax
  TestAssert <[xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed == 1>, <MStrTrimA test 4>
  invoke MStrFree, pMStr
  invoke MStrFree, pMStr2

  DbgLine

  ret
TestMStrFunctions endp
