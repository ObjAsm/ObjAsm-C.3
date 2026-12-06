; ==================================================================================================
; Title:      Test_NumConv.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - Numeric conversion.
; Version:    See ObjMemTest.asm
; ==================================================================================================


.const
NumConv_szTabNumA   db 9, " -42", 0                     ;Tab + blank + sign + digits
NumConv_szTabNumW   dw 9, " ", "-", "4", "2", 0
align 8
NumConv_r8M15       REAL8 -1.5
NumConv_r8P15       REAL8 1.5
NumConv_r8Big       REAL8 1.23456E20
NumConv_r8Small     REAL8 1.5E-10
NumConv_r8_9999     REAL8 9.999
NumConv_r8E20       REAL8 1.0E20
NumConv_r8E300      REAL8 1.0E300
NumConv_r8Em300     REAL8 1.0E-300
NumConv_dPInf       DWORD 7F800000h                     ;REAL4 +infinity
NumConv_dNInf       DWORD 0FF800000h                    ;REAL4 -infinity
NumConv_dQNaN       DWORD 7FC00000h                     ;REAL4 quiet NaN

; --------------------------------------------------------------------------------------------------
; Helper macros (NumConv group only)

;Compare a string with a literal and report the result
NumConv_CmpA macro pStr:req, Lit:req, TestName:req
  invoke StrCompA, pStr, $OfsCStrA(Lit)
  TestAssert <eax == 0>, <TestName>
endm

NumConv_CmpW macro pStr:req, Lit:req, TestName:req
  invoke StrCompW, pStr, $OfsCStrW(Lit)
  TestAssert <eax == 0>, <TestName>
endm

;Call Real4ToHalf with a REAL4 bit pattern. 64 bit: in ecx AND xmm0 (see the ABI note in the test
;section), 32 bit: on the stack.
NumConv_Half macro Bits:req
  if TARGET_BITNESS eq 64
    mov ecx, Bits
    movd xmm0, ecx
    invoke Real4ToHalf, xmm0
  else
    mov NumConv_r4, Bits
    invoke Real4ToHalf, NumConv_r4
  endif
endm

;Save the return registers xax and xcx
NumConv_Save macro
  mov XWORD ptr NumConv_q, xax
  mov XWORD ptr NumConv_c, xcx
endm

.code
TestNumConvFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local NumConv_BufA[80]:BYTE                           ;ANSI buffer for 64-bit binary strings
  local NumConv_BufW[80]:WORD                           ;WIDE buffer for 64-bit binary strings
  local NumConv_q:QWORD                                 ;Saved rax / edx::eax
  local NumConv_c:QWORD                                 ;Saved rcx / ecx
  local NumConv_r4:REAL4                                ;REAL4 argument

  DbgText "Test group: Numeric conversion"
  DbgLine

; ==================================================================================================
; Mem2HexA / Mem2HexW  (binary-to-hex-string encoding)
; ==================================================================================================
  invoke MemZero, addr BufA, BUF_CHARS
  mov BYTE ptr [BufA + 0], 0DEh
  mov BYTE ptr [BufA + 1], 0ADh
  mov BYTE ptr [BufA + 2], 0BEh
  mov BYTE ptr [BufA + 3], 0EFh
  CheckProc <invoke Mem2HexA, addr BufA2, addr BufA, 4>, <Mem2HexA>
  ;NOTE: verify hex-string casing/format produced by Mem2HexA matches your build before relying on this
  invoke StrCompA, addr BufA2, $OfsCStrA("DEADBEEF")
  .if eax == 0
    TestPass "Mem2HexA test 1: Pass"
  .else
    TestFail "Mem2HexA test 1: FAIL"
  .endif

  CheckProc <invoke Mem2HexW, addr BufW2, addr BufA, 4>, <Mem2HexW>
  ;NOTE: verify hex-string casing/format produced by Mem2HexW matches your build before relying on this
  invoke StrCompW, addr BufW2, $OfsCStrW("DEADBEEF")
  .if eax == 0
    TestPass "Mem2HexW test 2: Pass"
  .else
    TestFail "Mem2HexW test 2: FAIL"
  .endif

  ;Edge test: zero-length input yields an empty string
  invoke StrCopyA, addr BufA2, $OfsCStrA("Untouched")
  CheckProc <invoke Mem2HexA, addr BufA2, addr BufA, 0>, <Mem2HexA>
  invoke StrCompA, addr BufA2, addr szEmpty
  .if eax == 0
    TestPass "Mem2HexA test 3: Pass"
  .else
    TestFail "Mem2HexA test 3: FAIL"
  .endif

  invoke StrCopyW, addr BufW2, $OfsCStrW("Untouched")
  CheckProc <invoke Mem2HexW, addr BufW2, addr BufA, 0>, <Mem2HexW>
  invoke StrCompW, addr BufW2, addr szEmpty
  .if eax == 0
    TestPass "Mem2HexW test 4: Pass"
  .else
    TestFail "Mem2HexW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrToSt0A / StrToSt0W
; ==================================================================================================
  ;Positive test
 
  fSetPrecision REAL4
;  St0ToStrA
  fld $CReal4(1.5)                                      ;Delta
  fld $CReal4(1.23456E6)                                ;Test number
  
  CheckProc <invoke StrToSt0A, $OfsCStrA("1.23456E6")>, <StrToSt0A>
  fsub st(0), st(1)
  fabs
  fcomp st(2)
  fGetFlags
  .if CARRY?
    TestPass "StrToSt0A test 1: Pass"
  .else
    TestFail "StrToSt0A test 1: FAIL"
  .endif

  CheckProc <invoke StrToSt0W, $OfsCStrW("1.23456E6")>, <StrToSt0W>
  fsub st(0), st(1)
  fabs
  fcomp st(2)
  fGetFlags
  .if CARRY?
    TestPass "StrToSt0w test 2: Pass"
  .else
    TestFail "StrToSt0w test 2: FAIL"
  .endif

  fstp st(0)


  fld $CReal4(-1.23456E6)

  ;Edge test: negative value
  CheckProc <invoke StrToSt0A, $OfsCStrA("-1.23456E6")>, <StrToSt0A>
  fsub st(0), st(1)
  fabs
  fcomp st(2)
  fGetFlags
  .if CARRY?
    TestPass "StrToSt0A test 3: Pass"
  .else
    TestFail "StrToSt0A test 3: FAIL"
  .endif

  CheckProc <invoke StrToSt0W, $OfsCStrW("-1.23456E6")>, <StrToSt0W>
  fsub st(0), st(1)
  fabs
  fcomp st(2)
  fGetFlags
  .if CARRY?
    TestPass "StrToSt0w test 4: Pass"
  .else
    TestFail "StrToSt0w test 4: FAIL"
  .endif

  fstp st(0)

  ;Edge test: plain integer value (no decimal point or exponent)
  fld $CReal4(42.0)

  CheckProc <invoke StrToSt0A, $OfsCStrA("42")>, <StrToSt0A>
  fsub st(0), st(1)
  fabs
  fcomp st(2)
  fGetFlags
  .if CARRY?
    TestPass "StrToSt0A test 5: Pass"
  .else
    TestFail "StrToSt0A test 5: FAIL"
  .endif

  CheckProc <invoke StrToSt0W, $OfsCStrW("42")>, <StrToSt0W>
  fsub st(0), st(1)
  fabs
  fcomp st(2)
  fGetFlags
  .if CARRY?
    TestPass "StrToSt0w test 6: Pass"
  .else
    TestFail "StrToSt0w test 6: FAIL"
  .endif

  fstp st(0)

  ;Edge test: zero
  fldz
  
  CheckProc <invoke StrToSt0A, $OfsCStrA("0")>, <StrToSt0A>
  fsub st(0), st(1)
  fabs
  fcomp st(2)
  fGetFlags
  .if CARRY?
    TestPass "StrToSt0A test 7: Pass"
  .else
    TestFail "StrToSt0A test 7: FAIL"
  .endif

  CheckProc <invoke StrToSt0W, $OfsCStrW("0")>, <StrToSt0W>
  fsub st(0), st(1)
  fabs
  fcomp st(2)
  fGetFlags
  .if CARRY?
    TestPass "StrToSt0w test 8: Pass"
  .else
    TestFail "StrToSt0w test 8: FAIL"
  .endif

  fstp st(0)

  DbgLine
  finit                                                 ;Drop the delta left on the FPU stack and
                                                        ;  restore the default (extended) precision

; ==================================================================================================
; bin2byteA/W, bin2wordA/W, bin2dwordA/W, bin2qwordA/W  (binary string -> number)
; Note: conversion stops at the first char that is not "0"/"1" or after BIT_COUNT chars.
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): (32 bit) bin2byte/word/dword (Common\bin2reg_TX.inc) end with "ret" instead of "ret 4"
  ;        => esp is not restored.
  CheckProc <invoke bin2byteA, $OfsCStrA("10100101")>, <bin2byteA>
  TestAssert <eax == 0A5h>, <bin2byteA test 1>
  CheckProc <invoke bin2byteA, $OfsCStrA("0")>, <bin2byteA>
  TestAssert <eax == 0>, <bin2byteA test 2>
  CheckProc <invoke bin2byteA, $OfsCStrA("11111111")>, <bin2byteA>
  TestAssert <eax == 0FFh>, <bin2byteA test 3>
  CheckProc <invoke bin2byteA, addr szEmpty>, <bin2byteA>
  TestAssert <eax == 0>, <bin2byteA test 4>
  ;Invalid char terminates the conversion
  CheckProc <invoke bin2byteA, $OfsCStrA("101x11")>, <bin2byteA>
  TestAssert <eax == 5>, <bin2byteA test 5>
  ;Only 8 chars are read
  CheckProc <invoke bin2byteA, $OfsCStrA("111111110")>, <bin2byteA>
  TestAssert <eax == 0FFh>, <bin2byteA test 6>
  CheckProc <invoke bin2byteW, $OfsCStrW("10100101")>, <bin2byteW>
  TestAssert <eax == 0A5h>, <bin2byteW test 7>
  CheckProc <invoke bin2byteW, $OfsCStrW("1012")>, <bin2byteW>
  TestAssert <eax == 5>, <bin2byteW test 8>

  CheckProc <invoke bin2wordA, $OfsCStrA("1000000000000001")>, <bin2wordA>
  TestAssert <eax == 8001h>, <bin2wordA test 1>
  CheckProc <invoke bin2wordA, $OfsCStrA("1111111111111111")>, <bin2wordA>
  TestAssert <eax == 0FFFFh>, <bin2wordA test 2>
  CheckProc <invoke bin2wordW, $OfsCStrW("1000000000000001")>, <bin2wordW>
  TestAssert <eax == 8001h>, <bin2wordW test 3>
  CheckProc <invoke bin2wordW, $OfsCStrW("0")>, <bin2wordW>
  TestAssert <eax == 0>, <bin2wordW test 4>

  CheckProc <invoke bin2dwordA, $OfsCStrA("10000000000000000000000000000001")>, <bin2dwordA>
  TestAssert <eax == 80000001h>, <bin2dwordA test 1>
  CheckProc <invoke bin2dwordA, $OfsCStrA("11111111111111111111111111111111")>, <bin2dwordA>
  TestAssert <eax == 0FFFFFFFFh>, <bin2dwordA test 2>
  CheckProc <invoke bin2dwordA, $OfsCStrA("1")>, <bin2dwordA>
  TestAssert <eax == 1>, <bin2dwordA test 3>
  CheckProc <invoke bin2dwordW, $OfsCStrW("10000000000000000000000000000001")>, <bin2dwordW>
  TestAssert <eax == 80000001h>, <bin2dwordW test 4>
  CheckProc <invoke bin2dwordW, $OfsCStrW("11111111111111111111111111111111")>, <bin2dwordW>
  TestAssert <eax == 0FFFFFFFFh>, <bin2dwordW test 5>

  CheckProc <invoke bin2qwordA, $OfsCStrA("101")>, <bin2qwordA>
  TestSaveQ NumConv_q
  TestAssertQ NumConv_q, 5, <bin2qwordA test 1>
  ;Was LIBRARY BUG (fixed): bin2reg_TX.inc accumulates with "rcl eax, 1" (32-bit) also for BIT_COUNT = 64,
  ;              so bin2qwordA/W can only return the low 32 bits of the number.
  CheckProc <invoke bin2qwordA, $OfsCStrA("1000000000000000000000000000000000000000000000000000000000000001")>, <bin2qwordA>
  TestSaveQ NumConv_q
  TestAssertQ NumConv_q, 8000000000000001h, <bin2qwordA test 2>
  CheckProc <invoke bin2qwordA, $OfsCStrA("1111111111111111111111111111111111111111111111111111111111111111")>, <bin2qwordA>
  TestSaveQ NumConv_q
  TestAssertQ NumConv_q, -1, <bin2qwordA test 3>
  CheckProc <invoke bin2qwordW, $OfsCStrW("1000000000000000000000000000000000000000000000000000000000000001")>, <bin2qwordW>
  TestSaveQ NumConv_q
  TestAssertQ NumConv_q, 8000000000000001h, <bin2qwordW test 4>
  CheckProc <invoke bin2qwordW, $OfsCStrW("110")>, <bin2qwordW>
  TestSaveQ NumConv_q
  TestAssertQ NumConv_q, 6, <bin2qwordW test 5>

  DbgLine

; ==================================================================================================
; byte2binA/W, word2binA/W, dword2binA/W, qword2binA/W  (number -> binary string)
; ==================================================================================================
  CheckProc <invoke byte2binA, addr NumConv_BufA, 0A5h>, <byte2binA>
  NumConv_CmpA <addr NumConv_BufA>, "10100101", <byte2binA test 1>
  CheckProc <invoke byte2binA, addr NumConv_BufA, 0>, <byte2binA>
  NumConv_CmpA <addr NumConv_BufA>, "00000000", <byte2binA test 2>
  CheckProc <invoke byte2binW, addr NumConv_BufW, 0A5h>, <byte2binW>
  NumConv_CmpW <addr NumConv_BufW>, "10100101", <byte2binW test 3>
  CheckProc <invoke byte2binW, addr NumConv_BufW, 0FFh>, <byte2binW>
  NumConv_CmpW <addr NumConv_BufW>, "11111111", <byte2binW test 4>

  CheckProc <invoke word2binA, addr NumConv_BufA, 8001h>, <word2binA>
  NumConv_CmpA <addr NumConv_BufA>, "1000000000000001", <word2binA test 1>
  CheckProc <invoke word2binW, addr NumConv_BufW, 0FFFFh>, <word2binW>
  NumConv_CmpW <addr NumConv_BufW>, "1111111111111111", <word2binW test 2>

  CheckProc <invoke dword2binA, addr NumConv_BufA, 80000001h>, <dword2binA>
  NumConv_CmpA <addr NumConv_BufA>, "10000000000000000000000000000001", <dword2binA test 1>
  CheckProc <invoke dword2binW, addr NumConv_BufW, 0FFFFFFFFh>, <dword2binW>
  NumConv_CmpW <addr NumConv_BufW>, "11111111111111111111111111111111", <dword2binW test 2>
  ;Round trip dword -> bin string -> dword
  CheckProc <invoke dword2binA, addr NumConv_BufA, 12345678h>, <dword2binA>
  NumConv_CmpA <addr NumConv_BufA>, "00010010001101000101011001111000", <dword2binA test 3>
  invoke bin2dwordA, addr NumConv_BufA
  TestAssert <eax == 12345678h>, <dword2binA test 4>
  CheckProc <invoke dword2binW, addr NumConv_BufW, 12345678h>, <dword2binW>
  invoke bin2dwordW, addr NumConv_BufW
  TestAssert <eax == 12345678h>, <dword2binW test 5>

  TestSetQ NumConv_q, 8000000000000001h
  CheckProc <invoke qword2binA, addr NumConv_BufA, NumConv_q>, <qword2binA>
  NumConv_CmpA <addr NumConv_BufA>, "1000000000000000000000000000000000000000000000000000000000000001", <qword2binA test 1>
  TestSetQ NumConv_q, 0
  CheckProc <invoke qword2binA, addr NumConv_BufA, NumConv_q>, <qword2binA>
  NumConv_CmpA <addr NumConv_BufA>, "0000000000000000000000000000000000000000000000000000000000000000", <qword2binA test 2>
  TestSetQ NumConv_q, -1
  ; Was LIBRARY BUG (fixed): (32 bit) qword2binW writes only 1 BYTE of the WIDE ZTC. The buffer is filled first to
  ;        get a reproducible result.
  invoke MemFillB, addr NumConv_BufW, sizeof(NumConv_BufW), "#"
  CheckProc <invoke qword2binW, addr NumConv_BufW, NumConv_q>, <qword2binW>
  NumConv_CmpW <addr NumConv_BufW>, "1111111111111111111111111111111111111111111111111111111111111111", <qword2binW test 3>
  invoke StrLengthW, addr NumConv_BufW
  TestAssert <eax == 64>, <qword2binW test 4>

  DbgLine

; ==================================================================================================
; byte2hexA/W, word2hexA/W, dword2hexA/W, qword2hexA/W  (number -> uppercase hex string)
; ==================================================================================================
  CheckProc <invoke byte2hexA, addr NumConv_BufA, 0ABh>, <byte2hexA>
  NumConv_CmpA <addr NumConv_BufA>, "AB", <byte2hexA test 1>
  CheckProc <invoke byte2hexA, addr NumConv_BufA, 0>, <byte2hexA>
  NumConv_CmpA <addr NumConv_BufA>, "00", <byte2hexA test 2>
  CheckProc <invoke byte2hexW, addr NumConv_BufW, 0F1h>, <byte2hexW>
  NumConv_CmpW <addr NumConv_BufW>, "F1", <byte2hexW test 3>

  CheckProc <invoke word2hexA, addr NumConv_BufA, 0BEEFh>, <word2hexA>
  NumConv_CmpA <addr NumConv_BufA>, "BEEF", <word2hexA test 1>
  CheckProc <invoke word2hexW, addr NumConv_BufW, 0102h>, <word2hexW>
  NumConv_CmpW <addr NumConv_BufW>, "0102", <word2hexW test 2>

  CheckProc <invoke dword2hexA, addr NumConv_BufA, 0DEADBEEFh>, <dword2hexA>
  NumConv_CmpA <addr NumConv_BufA>, "DEADBEEF", <dword2hexA test 1>
  CheckProc <invoke dword2hexA, addr NumConv_BufA, 0>, <dword2hexA>
  NumConv_CmpA <addr NumConv_BufA>, "00000000", <dword2hexA test 2>
  CheckProc <invoke dword2hexW, addr NumConv_BufW, 01234ABCDh>, <dword2hexW>
  NumConv_CmpW <addr NumConv_BufW>, "1234ABCD", <dword2hexW test 3>

  TestSetQ NumConv_q, 0123456789ABCDEFh
  CheckProc <invoke qword2hexA, addr NumConv_BufA, NumConv_q>, <qword2hexA>
  NumConv_CmpA <addr NumConv_BufA>, "0123456789ABCDEF", <qword2hexA test 1>
  TestSetQ NumConv_q, -1
  CheckProc <invoke qword2hexA, addr NumConv_BufA, NumConv_q>, <qword2hexA>
  NumConv_CmpA <addr NumConv_BufA>, "FFFFFFFFFFFFFFFF", <qword2hexA test 2>
  TestSetQ NumConv_q, 8000000000000000h
  CheckProc <invoke qword2hexW, addr NumConv_BufW, NumConv_q>, <qword2hexW>
  NumConv_CmpW <addr NumConv_BufW>, "8000000000000000", <qword2hexW test 3>

  DbgLine

; ==================================================================================================
; hex2dwordA/W, hex2qwordA/W  (fixed length hex string -> number, upper- and lowercase accepted)
; Note: exactly 8/16 chars are read. Non-hex chars between "0" and "f" map to 0 (lookup table).
; ==================================================================================================
  CheckProc <invoke hex2dwordA, $OfsCStrA("DEADBEEF")>, <hex2dwordA>
  TestAssert <eax == 0DEADBEEFh>, <hex2dwordA test 1>
  CheckProc <invoke hex2dwordA, $OfsCStrA("deadbeef")>, <hex2dwordA>
  TestAssert <eax == 0DEADBEEFh>, <hex2dwordA test 2>
  CheckProc <invoke hex2dwordA, $OfsCStrA("00000000")>, <hex2dwordA>
  TestAssert <eax == 0>, <hex2dwordA test 3>
  CheckProc <invoke hex2dwordA, $OfsCStrA("FFFFFFFF")>, <hex2dwordA>
  TestAssert <eax == 0FFFFFFFFh>, <hex2dwordA test 4>
  CheckProc <invoke hex2dwordA, $OfsCStrA("1G2H3I4J")>, <hex2dwordA>
  TestAssert <eax == 10203040h>, <hex2dwordA test 5>
  CheckProc <invoke hex2dwordW, $OfsCStrW("80000001")>, <hex2dwordW>
  TestAssert <eax == 80000001h>, <hex2dwordW test 6>
  CheckProc <invoke hex2dwordW, $OfsCStrW("aBcDeF09")>, <hex2dwordW>
  TestAssert <eax == 0ABCDEF09h>, <hex2dwordW test 7>
  ;Round trip
  invoke dword2hexA, addr NumConv_BufA, 7FFFFFFFh
  CheckProc <invoke hex2dwordA, addr NumConv_BufA>, <hex2dwordA>
  TestAssert <eax == 7FFFFFFFh>, <hex2dwordA test 8>

if TARGET_BITNESS eq 64
  CheckProc <invoke hex2qwordA, $OfsCStrA("0123456789abcdef")>, <hex2qwordA>
  mov NumConv_q, rax
  mov rax, 0123456789ABCDEFh
  TestAssert <NumConv_q == rax>, <hex2qwordA test 1>
  CheckProc <invoke hex2qwordA, $OfsCStrA("FFFFFFFFFFFFFFFF")>, <hex2qwordA>
  TestAssert <rax == -1>, <hex2qwordA test 2>
  CheckProc <invoke hex2qwordA, $OfsCStrA("0000000000000000")>, <hex2qwordA>
  TestAssert <rax == 0>, <hex2qwordA test 3>
  CheckProc <invoke hex2qwordW, $OfsCStrW("FEDCBA9876543210")>, <hex2qwordW>
  mov NumConv_q, rax
  mov rax, 0FEDCBA9876543210h
  TestAssert <NumConv_q == rax>, <hex2qwordW test 4>
  ;Round trip
  mov rax, 8000000000000000h
  invoke qword2hexW, addr NumConv_BufW, rax
  CheckProc <invoke hex2qwordW, addr NumConv_BufW>, <hex2qwordW>
  mov NumConv_q, rax
  mov rax, 8000000000000000h
  TestAssert <NumConv_q == rax>, <hex2qwordW test 5>
else
  TestSkip "hex2qwordA: skipped - 64-bit only (not in ObjMem\32)"
  TestSkip "hex2qwordW: skipped - 64-bit only (not in ObjMem\32)"
endif

  DbgLine

; ==================================================================================================
; dec2dwordA/W, dec2qwordA/W  (decimal string -> number; ecx/rcx = 0 on success)
; Note: leading blanks/tabs and one "+"/"-" are allowed; any other char => eax = 0, ecx != 0.
; ==================================================================================================
  CheckProc <invoke dec2dwordA, $OfsCStrA("0")>, <dec2dwordA>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == 0) && (DWORD ptr NumConv_c == 0)>, <dec2dwordA test 1>
  CheckProc <invoke dec2dwordA, $OfsCStrA("4294967295")>, <dec2dwordA>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == 0FFFFFFFFh) && (DWORD ptr NumConv_c == 0)>, <dec2dwordA test 2>
  CheckProc <invoke dec2dwordA, $OfsCStrA("-1")>, <dec2dwordA>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == 0FFFFFFFFh) && (DWORD ptr NumConv_c == 0)>, <dec2dwordA test 3>
  CheckProc <invoke dec2dwordA, $OfsCStrA("  +123")>, <dec2dwordA>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == 123) && (DWORD ptr NumConv_c == 0)>, <dec2dwordA test 4>
  CheckProc <invoke dec2dwordA, $OfsCStrA("-2147483648")>, <dec2dwordA>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == 80000000h) && (DWORD ptr NumConv_c == 0)>, <dec2dwordA test 5>
  CheckProc <invoke dec2dwordA, $OfsCStrA("2147483647")>, <dec2dwordA>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == 7FFFFFFFh) && (DWORD ptr NumConv_c == 0)>, <dec2dwordA test 6>
  CheckProc <invoke dec2dwordA, addr NumConv_szTabNumA>, <dec2dwordA>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == -42) && (DWORD ptr NumConv_c == 0)>, <dec2dwordA test 7>
  ;Invalid characters => eax = 0, ecx = failure
  CheckProc <invoke dec2dwordA, $OfsCStrA("12a")>, <dec2dwordA>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == 0) && (DWORD ptr NumConv_c !> 0)>, <dec2dwordA test 8>
  CheckProc <invoke dec2dwordA, addr szEmpty>, <dec2dwordA>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == 0) && (DWORD ptr NumConv_c !> 0)>, <dec2dwordA test 9>
  CheckProc <invoke dec2dwordA, $OfsCStrA("--5")>, <dec2dwordA>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == 0) && (DWORD ptr NumConv_c !> 0)>, <dec2dwordA test 10>
  ;Overflow is not detected: the value wraps around (2^32 -> 0) and success is reported
  CheckProc <invoke dec2dwordA, $OfsCStrA("4294967296")>, <dec2dwordA>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == 0) && (DWORD ptr NumConv_c == 0)>, <dec2dwordA test 11>

  CheckProc <invoke dec2dwordW, $OfsCStrW("4294967295")>, <dec2dwordW>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == 0FFFFFFFFh) && (DWORD ptr NumConv_c == 0)>, <dec2dwordW test 12>
  CheckProc <invoke dec2dwordW, addr NumConv_szTabNumW>, <dec2dwordW>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == -42) && (DWORD ptr NumConv_c == 0)>, <dec2dwordW test 13>
  CheckProc <invoke dec2dwordW, $OfsCStrW("1.5")>, <dec2dwordW>
  NumConv_Save
  TestAssert <(DWORD ptr NumConv_q == 0) && (DWORD ptr NumConv_c !> 0)>, <dec2dwordW test 14>

if TARGET_BITNESS eq 64
  CheckProc <invoke dec2qwordA, $OfsCStrA("18446744073709551615")>, <dec2qwordA>
  mov NumConv_q, rax
  mov NumConv_c, rcx
  TestAssert <(NumConv_q == -1) && (NumConv_c == 0)>, <dec2qwordA test 1>
  CheckProc <invoke dec2qwordA, $OfsCStrA("-9223372036854775808")>, <dec2qwordA>
  mov NumConv_q, rax
  mov NumConv_c, rcx
  mov rax, 8000000000000000h
  TestAssert <(NumConv_q == rax) && (NumConv_c == 0)>, <dec2qwordA test 2>
  CheckProc <invoke dec2qwordA, $OfsCStrA("9223372036854775807")>, <dec2qwordA>
  mov NumConv_q, rax
  mov NumConv_c, rcx
  mov rax, 7FFFFFFFFFFFFFFFh
  TestAssert <(NumConv_q == rax) && (NumConv_c == 0)>, <dec2qwordA test 3>
  CheckProc <invoke dec2qwordA, $OfsCStrA("123x")>, <dec2qwordA>
  mov NumConv_q, rax
  mov NumConv_c, rcx
  TestAssert <(NumConv_q == 0) && (NumConv_c !> 0)>, <dec2qwordA test 4>
  CheckProc <invoke dec2qwordW, $OfsCStrW("-1")>, <dec2qwordW>
  mov NumConv_q, rax
  mov NumConv_c, rcx
  TestAssert <(NumConv_q == -1) && (NumConv_c == 0)>, <dec2qwordW test 5>
  CheckProc <invoke dec2qwordW, $OfsCStrW("0")>, <dec2qwordW>
  mov NumConv_q, rax
  mov NumConv_c, rcx
  TestAssert <(NumConv_q == 0) && (NumConv_c == 0)>, <dec2qwordW test 6>
else
  TestSkip "dec2qwordA: skipped - 64-bit only (not in ObjMem\32)"
  TestSkip "dec2qwordW: skipped - 64-bit only (not in ObjMem\32)"
endif

  DbgLine

; ==================================================================================================
; sdword2decA/W, udword2decA/W  (DWORD -> decimal string; eax = BYTEs written incl. ZTC)
; ==================================================================================================
  CheckProc <invoke sdword2decA, addr NumConv_BufA, 0>, <sdword2decA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 2>, <sdword2decA test 1>
  NumConv_CmpA <addr NumConv_BufA>, "0", <sdword2decA test 2>
  CheckProc <invoke sdword2decA, addr NumConv_BufA, -1>, <sdword2decA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 3>, <sdword2decA test 3>
  NumConv_CmpA <addr NumConv_BufA>, "-1", <sdword2decA test 4>
  CheckProc <invoke sdword2decA, addr NumConv_BufA, 80000000h>, <sdword2decA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 12>, <sdword2decA test 5>
  NumConv_CmpA <addr NumConv_BufA>, "-2147483648", <sdword2decA test 6>
  CheckProc <invoke sdword2decA, addr NumConv_BufA, 7FFFFFFFh>, <sdword2decA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 11>, <sdword2decA test 7>
  NumConv_CmpA <addr NumConv_BufA>, "2147483647", <sdword2decA test 8>
  CheckProc <invoke sdword2decA, addr NumConv_BufA, 1234567>, <sdword2decA>
  NumConv_CmpA <addr NumConv_BufA>, "1234567", <sdword2decA test 9>
  CheckProc <invoke sdword2decA, addr NumConv_BufA, -100>, <sdword2decA>
  NumConv_CmpA <addr NumConv_BufA>, "-100", <sdword2decA test 10>
  CheckProc <invoke sdword2decA, addr NumConv_BufA, 10>, <sdword2decA>
  NumConv_CmpA <addr NumConv_BufA>, "10", <sdword2decA test 11>
  CheckProc <invoke sdword2decW, addr NumConv_BufW, 80000000h>, <sdword2decW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 24>, <sdword2decW test 12>
  NumConv_CmpW <addr NumConv_BufW>, "-2147483648", <sdword2decW test 13>
  CheckProc <invoke sdword2decW, addr NumConv_BufW, 123456789>, <sdword2decW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 20>, <sdword2decW test 14>
  NumConv_CmpW <addr NumConv_BufW>, "123456789", <sdword2decW test 15>
  ;Round trip sdword -> dec string -> dword
  invoke sdword2decA, addr NumConv_BufA, -123456789
  invoke dec2dwordA, addr NumConv_BufA
  TestAssert <eax == -123456789>, <sdword2decA test 16>

  CheckProc <invoke udword2decA, addr NumConv_BufA, 0>, <udword2decA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 2>, <udword2decA test 1>
  NumConv_CmpA <addr NumConv_BufA>, "0", <udword2decA test 2>
  CheckProc <invoke udword2decA, addr NumConv_BufA, 0FFFFFFFFh>, <udword2decA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 11>, <udword2decA test 3>
  NumConv_CmpA <addr NumConv_BufA>, "4294967295", <udword2decA test 4>
  CheckProc <invoke udword2decA, addr NumConv_BufA, 1000000000>, <udword2decA>
  NumConv_CmpA <addr NumConv_BufA>, "1000000000", <udword2decA test 5>
  CheckProc <invoke udword2decA, addr NumConv_BufA, 80000000h>, <udword2decA>
  NumConv_CmpA <addr NumConv_BufA>, "2147483648", <udword2decA test 6>
  CheckProc <invoke udword2decW, addr NumConv_BufW, 0FFFFFFFFh>, <udword2decW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 22>, <udword2decW test 7>
  NumConv_CmpW <addr NumConv_BufW>, "4294967295", <udword2decW test 8>
  CheckProc <invoke udword2decW, addr NumConv_BufW, 7>, <udword2decW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 4>, <udword2decW test 9>
  NumConv_CmpW <addr NumConv_BufW>, "7", <udword2decW test 10>

  DbgLine

; ==================================================================================================
; sqword2decA/W, uqword2decA/W  (QWORD -> decimal string; eax = BYTEs written incl. ZTC)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): (32 bit) sqword2decA/uqword2decA (Common\xqword2dec_T32.inc) copy the last BYTE from/to the
  ;        wrong offset => missing ZTC for 20 character results.
  TestSetQ NumConv_q, 8000000000000000h
  CheckProc <invoke sqword2decA, addr NumConv_BufA, NumConv_q>, <sqword2decA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 21>, <sqword2decA test 1>
  NumConv_CmpA <addr NumConv_BufA>, "-9223372036854775808", <sqword2decA test 2>
  TestSetQ NumConv_q, 7FFFFFFFFFFFFFFFh
  CheckProc <invoke sqword2decA, addr NumConv_BufA, NumConv_q>, <sqword2decA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 20>, <sqword2decA test 3>
  NumConv_CmpA <addr NumConv_BufA>, "9223372036854775807", <sqword2decA test 4>
  TestSetQ NumConv_q, -1
  CheckProc <invoke sqword2decA, addr NumConv_BufA, NumConv_q>, <sqword2decA>
  NumConv_CmpA <addr NumConv_BufA>, "-1", <sqword2decA test 5>
  TestSetQ NumConv_q, 0
  CheckProc <invoke sqword2decA, addr NumConv_BufA, NumConv_q>, <sqword2decA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 2>, <sqword2decA test 6>
  NumConv_CmpA <addr NumConv_BufA>, "0", <sqword2decA test 7>
  TestSetQ NumConv_q, -1234567890123
  CheckProc <invoke sqword2decW, addr NumConv_BufW, NumConv_q>, <sqword2decW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 30>, <sqword2decW test 8>
  NumConv_CmpW <addr NumConv_BufW>, "-1234567890123", <sqword2decW test 9>

  TestSetQ NumConv_q, -1
  invoke MemFillB, addr NumConv_BufA, sizeof(NumConv_BufA), "#"
  CheckProc <invoke uqword2decA, addr NumConv_BufA, NumConv_q>, <uqword2decA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 21>, <uqword2decA test 1>
  NumConv_CmpA <addr NumConv_BufA>, "18446744073709551615", <uqword2decA test 2>
if TARGET_BITNESS eq 32                                 ;No write beyond the documented 21 BYTEs
  movzx eax, BYTE ptr [NumConv_BufA + 32]
  TestAssert <eax == "#">, <uqword2decA test 2b>
endif
  TestSetQ NumConv_q, 0
  CheckProc <invoke uqword2decA, addr NumConv_BufA, NumConv_q>, <uqword2decA>
  NumConv_CmpA <addr NumConv_BufA>, "0", <uqword2decA test 3>
  TestSetQ NumConv_q, 8AC7230489E80000h  ;10^19
  CheckProc <invoke uqword2decA, addr NumConv_BufA, NumConv_q>, <uqword2decA>
  NumConv_CmpA <addr NumConv_BufA>, "10000000000000000000", <uqword2decA test 4>
  TestSetQ NumConv_q, 1
  CheckProc <invoke uqword2decW, addr NumConv_BufW, NumConv_q>, <uqword2decW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_q == 4>, <uqword2decW test 5>
  NumConv_CmpW <addr NumConv_BufW>, "1", <uqword2decW test 6>
  ;Round trip uqword -> dec string -> qword
  TestSetQ NumConv_q, 0FEDCBA9876543210h
  invoke uqword2decW, addr NumConv_BufW, NumConv_q
  NumConv_CmpW <addr NumConv_BufW>, "18364758544493064720", <uqword2decW test 7>
if TARGET_BITNESS eq 64                                 ;dec2qwordW is 64-bit only
  invoke dec2qwordW, addr NumConv_BufW
  TestSaveQ NumConv_q
  TestAssertQ NumConv_q, 0FEDCBA9876543210h, <uqword2decW test 8>
endif

  DbgLine

; ==================================================================================================
; sqword2baseA/W, uqword2baseA/W  (QWORD -> string in base 2..36, uppercase digits)
; Return: ecx = BYTEs in the buffer incl. sign and ZTC.
; ==================================================================================================
if TARGET_BITNESS eq 64
  CheckProc <invoke sqword2baseA, addr NumConv_BufA, -255, 16>, <sqword2baseA>
  mov NumConv_q, rax
  mov NumConv_c, rcx
  TestAssert <DWORD ptr NumConv_c == 4>, <sqword2baseA test 1>
  NumConv_CmpA <addr NumConv_BufA>, "-FF", <sqword2baseA test 2>
  ;Was LIBRARY BUG (fixed): the header says "rax -> Transformed number", but xword2base_TX.inc returns the
  ;              byte count in rax (mov xax, xdi after sub xdi, pBuffer), not the buffer address.
  lea rax, NumConv_BufA
  TestAssert <NumConv_q == rax>, <sqword2baseA test 3>
  CheckProc <invoke sqword2baseA, addr NumConv_BufA, -36, 36>, <sqword2baseA>
  NumConv_CmpA <addr NumConv_BufA>, "-10", <sqword2baseA test 4>
  CheckProc <invoke sqword2baseA, addr NumConv_BufA, 35, 36>, <sqword2baseA>
  NumConv_CmpA <addr NumConv_BufA>, "Z", <sqword2baseA test 5>
  CheckProc <invoke sqword2baseA, addr NumConv_BufA, 0, 10>, <sqword2baseA>
  mov NumConv_c, rcx
  TestAssert <DWORD ptr NumConv_c == 2>, <sqword2baseA test 6>
  NumConv_CmpA <addr NumConv_BufA>, "0", <sqword2baseA test 7>
  mov rax, 8000000000000000h
  CheckProc <invoke sqword2baseA, addr NumConv_BufA, rax, 2>, <sqword2baseA>
  mov NumConv_c, rcx
  TestAssert <DWORD ptr NumConv_c == 66>, <sqword2baseA test 8>
  NumConv_CmpA <addr NumConv_BufA>, "-1000000000000000000000000000000000000000000000000000000000000000", <sqword2baseA test 9>
  CheckProc <invoke sqword2baseW, addr NumConv_BufW, -511, 8>, <sqword2baseW>
  mov NumConv_c, rcx
  TestAssert <DWORD ptr NumConv_c == 10>, <sqword2baseW test 10>
  NumConv_CmpW <addr NumConv_BufW>, "-777", <sqword2baseW test 11>

  CheckProc <invoke uqword2baseA, addr NumConv_BufA, -1, 16>, <uqword2baseA>
  mov NumConv_c, rcx
  TestAssert <DWORD ptr NumConv_c == 17>, <uqword2baseA test 1>
  NumConv_CmpA <addr NumConv_BufA>, "FFFFFFFFFFFFFFFF", <uqword2baseA test 2>
  CheckProc <invoke uqword2baseA, addr NumConv_BufA, -1, 2>, <uqword2baseA>
  mov NumConv_c, rcx
  TestAssert <DWORD ptr NumConv_c == 65>, <uqword2baseA test 3>
  NumConv_CmpA <addr NumConv_BufA>, "1111111111111111111111111111111111111111111111111111111111111111", <uqword2baseA test 4>
  CheckProc <invoke uqword2baseA, addr NumConv_BufA, -1, 8>, <uqword2baseA>
  NumConv_CmpA <addr NumConv_BufA>, "1777777777777777777777", <uqword2baseA test 5>
  CheckProc <invoke uqword2baseA, addr NumConv_BufA, -1, 36>, <uqword2baseA>
  NumConv_CmpA <addr NumConv_BufA>, "3W5E11264SGSF", <uqword2baseA test 6>
  CheckProc <invoke uqword2baseA, addr NumConv_BufA, 0, 2>, <uqword2baseA>
  NumConv_CmpA <addr NumConv_BufA>, "0", <uqword2baseA test 7>
  CheckProc <invoke uqword2baseW, addr NumConv_BufW, 36, 36>, <uqword2baseW>
  mov NumConv_c, rcx
  TestAssert <DWORD ptr NumConv_c == 6>, <uqword2baseW test 8>
  NumConv_CmpW <addr NumConv_BufW>, "10", <uqword2baseW test 9>
  ;Base 10 must match uqword2dec
  mov rax, 0FEDCBA9876543210h
  CheckProc <invoke uqword2baseA, addr NumConv_BufA, rax, 10>, <uqword2baseA>
  NumConv_CmpA <addr NumConv_BufA>, "18364758544493064720", <uqword2baseA test 10>

  TestSkip "sdword2baseA: skipped - 32-bit only (not in ObjMem\64)"
  TestSkip "sdword2baseW: skipped - 32-bit only (not in ObjMem\64)"
  TestSkip "udword2baseA: skipped - 32-bit only (not in ObjMem\64)"
  TestSkip "udword2baseW: skipped - 32-bit only (not in ObjMem\64)"
else
  ;sdword2baseA/W, udword2baseA/W: same as above for a DWORD, eax -> buffer (expected values: Python)
  CheckProc <invoke sdword2baseA, addr NumConv_BufA, 0FFFFFF01h, 16>, <sdword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 4>, <sdword2baseA test 1>
  lea xax, NumConv_BufA
  TestAssert <XWORD ptr NumConv_q == xax>, <sdword2baseA test 2>
  NumConv_CmpA <addr NumConv_BufA>, "-FF", <sdword2baseA test 3>
  CheckProc <invoke sdword2baseA, addr NumConv_BufA, 0FFFFFFDCh, 36>, <sdword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 4>, <sdword2baseA test 4>
  NumConv_CmpA <addr NumConv_BufA>, "-10", <sdword2baseA test 5>
  CheckProc <invoke sdword2baseA, addr NumConv_BufA, 23h, 36>, <sdword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 2>, <sdword2baseA test 6>
  NumConv_CmpA <addr NumConv_BufA>, "Z", <sdword2baseA test 7>
  CheckProc <invoke sdword2baseA, addr NumConv_BufA, 0h, 10>, <sdword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 2>, <sdword2baseA test 8>
  NumConv_CmpA <addr NumConv_BufA>, "0", <sdword2baseA test 9>
  CheckProc <invoke sdword2baseA, addr NumConv_BufA, 80000000h, 2>, <sdword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 34>, <sdword2baseA test 10>
  NumConv_CmpA <addr NumConv_BufA>, "-10000000000000000000000000000000", <sdword2baseA test 11>
  CheckProc <invoke sdword2baseA, addr NumConv_BufA, 7FFFFFFFh, 10>, <sdword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 11>, <sdword2baseA test 12>
  NumConv_CmpA <addr NumConv_BufA>, "2147483647", <sdword2baseA test 13>
  CheckProc <invoke sdword2baseA, addr NumConv_BufA, 0FFFFFE01h, 8>, <sdword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 5>, <sdword2baseA test 14>
  NumConv_CmpA <addr NumConv_BufA>, "-777", <sdword2baseA test 15>
  CheckProc <invoke udword2baseA, addr NumConv_BufA, 0FFFFFFFFh, 16>, <udword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 9>, <udword2baseA test 1>
  lea xax, NumConv_BufA
  TestAssert <XWORD ptr NumConv_q == xax>, <udword2baseA test 2>
  NumConv_CmpA <addr NumConv_BufA>, "FFFFFFFF", <udword2baseA test 3>
  CheckProc <invoke udword2baseA, addr NumConv_BufA, 0FFFFFFFFh, 2>, <udword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 33>, <udword2baseA test 4>
  NumConv_CmpA <addr NumConv_BufA>, "11111111111111111111111111111111", <udword2baseA test 5>
  CheckProc <invoke udword2baseA, addr NumConv_BufA, 0FFFFFFFFh, 8>, <udword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 12>, <udword2baseA test 6>
  NumConv_CmpA <addr NumConv_BufA>, "37777777777", <udword2baseA test 7>
  CheckProc <invoke udword2baseA, addr NumConv_BufA, 0FFFFFFFFh, 36>, <udword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 8>, <udword2baseA test 8>
  NumConv_CmpA <addr NumConv_BufA>, "1Z141Z3", <udword2baseA test 9>
  CheckProc <invoke udword2baseA, addr NumConv_BufA, 0h, 2>, <udword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 2>, <udword2baseA test 10>
  NumConv_CmpA <addr NumConv_BufA>, "0", <udword2baseA test 11>
  CheckProc <invoke udword2baseA, addr NumConv_BufA, 24h, 36>, <udword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 3>, <udword2baseA test 12>
  NumConv_CmpA <addr NumConv_BufA>, "10", <udword2baseA test 13>
  CheckProc <invoke udword2baseA, addr NumConv_BufA, 0FEDCBA98h, 10>, <udword2baseA>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 11>, <udword2baseA test 14>
  NumConv_CmpA <addr NumConv_BufA>, "4275878552", <udword2baseA test 15>
  CheckProc <invoke sdword2baseW, addr NumConv_BufW, 0FFFFFF01h, 16>, <sdword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 8>, <sdword2baseW test 1>
  lea xax, NumConv_BufW
  TestAssert <XWORD ptr NumConv_q == xax>, <sdword2baseW test 2>
  NumConv_CmpW <addr NumConv_BufW>, "-FF", <sdword2baseW test 3>
  CheckProc <invoke sdword2baseW, addr NumConv_BufW, 0FFFFFFDCh, 36>, <sdword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 8>, <sdword2baseW test 4>
  NumConv_CmpW <addr NumConv_BufW>, "-10", <sdword2baseW test 5>
  CheckProc <invoke sdword2baseW, addr NumConv_BufW, 23h, 36>, <sdword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 4>, <sdword2baseW test 6>
  NumConv_CmpW <addr NumConv_BufW>, "Z", <sdword2baseW test 7>
  CheckProc <invoke sdword2baseW, addr NumConv_BufW, 0h, 10>, <sdword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 4>, <sdword2baseW test 8>
  NumConv_CmpW <addr NumConv_BufW>, "0", <sdword2baseW test 9>
  CheckProc <invoke sdword2baseW, addr NumConv_BufW, 80000000h, 2>, <sdword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 68>, <sdword2baseW test 10>
  NumConv_CmpW <addr NumConv_BufW>, "-10000000000000000000000000000000", <sdword2baseW test 11>
  CheckProc <invoke sdword2baseW, addr NumConv_BufW, 7FFFFFFFh, 10>, <sdword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 22>, <sdword2baseW test 12>
  NumConv_CmpW <addr NumConv_BufW>, "2147483647", <sdword2baseW test 13>
  CheckProc <invoke sdword2baseW, addr NumConv_BufW, 0FFFFFE01h, 8>, <sdword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 10>, <sdword2baseW test 14>
  NumConv_CmpW <addr NumConv_BufW>, "-777", <sdword2baseW test 15>
  CheckProc <invoke udword2baseW, addr NumConv_BufW, 0FFFFFFFFh, 16>, <udword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 18>, <udword2baseW test 1>
  lea xax, NumConv_BufW
  TestAssert <XWORD ptr NumConv_q == xax>, <udword2baseW test 2>
  NumConv_CmpW <addr NumConv_BufW>, "FFFFFFFF", <udword2baseW test 3>
  CheckProc <invoke udword2baseW, addr NumConv_BufW, 0FFFFFFFFh, 2>, <udword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 66>, <udword2baseW test 4>
  NumConv_CmpW <addr NumConv_BufW>, "11111111111111111111111111111111", <udword2baseW test 5>
  CheckProc <invoke udword2baseW, addr NumConv_BufW, 0FFFFFFFFh, 8>, <udword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 24>, <udword2baseW test 6>
  NumConv_CmpW <addr NumConv_BufW>, "37777777777", <udword2baseW test 7>
  CheckProc <invoke udword2baseW, addr NumConv_BufW, 0FFFFFFFFh, 36>, <udword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 16>, <udword2baseW test 8>
  NumConv_CmpW <addr NumConv_BufW>, "1Z141Z3", <udword2baseW test 9>
  CheckProc <invoke udword2baseW, addr NumConv_BufW, 0h, 2>, <udword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 4>, <udword2baseW test 10>
  NumConv_CmpW <addr NumConv_BufW>, "0", <udword2baseW test 11>
  CheckProc <invoke udword2baseW, addr NumConv_BufW, 24h, 36>, <udword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 6>, <udword2baseW test 12>
  NumConv_CmpW <addr NumConv_BufW>, "10", <udword2baseW test 13>
  CheckProc <invoke udword2baseW, addr NumConv_BufW, 0FEDCBA98h, 10>, <udword2baseW>
  NumConv_Save
  TestAssert <DWORD ptr NumConv_c == 22>, <udword2baseW test 14>
  NumConv_CmpW <addr NumConv_BufW>, "4275878552", <udword2baseW test 15>

  TestSkip "sqword2baseA: skipped - 64-bit only (not in ObjMem\32)"
  TestSkip "sqword2baseW: skipped - 64-bit only (not in ObjMem\32)"
  TestSkip "uqword2baseA: skipped - 64-bit only (not in ObjMem\32)"
  TestSkip "uqword2baseW: skipped - 64-bit only (not in ObjMem\32)"
endif

  DbgLine

; ==================================================================================================
; Real4ToHalf  (IEEE 754 single -> half precision, round to nearest even)
; NOTE: in 64-bit the proc reads the REAL4 bit pattern from ecx ("?mov ecx, r4Value" is
;       32-bit only), while the Win64 ABI passes a REAL4 in xmm0. Test 1 uses a plain invoke with
;       a REAL4 variable; the remaining tests load ecx AND xmm0 to test the algorithm itself.
; ==================================================================================================
  mov NumConv_r4, 3F800000h                             ;1.0
  xor ecx, ecx
  CheckProc <invoke Real4ToHalf, NumConv_r4>, <Real4ToHalf>
  ;Was LIBRARY BUG (fixed): the 64-bit code ignores xmm0 (ABI register for a REAL4 argument)
  TestAssert <eax == 3C00h>, <Real4ToHalf test 1>
  CheckProc <NumConv_Half 3F800000h>, <Real4ToHalf>     ;1.0
  TestAssert <eax == 3C00h>, <Real4ToHalf test 2>
  CheckProc <NumConv_Half 0C0000000h>, <Real4ToHalf>    ;-2.0
  TestAssert <eax == 0C000h>, <Real4ToHalf test 3>
  CheckProc <NumConv_Half 0>, <Real4ToHalf>             ;+0.0
  TestAssert <eax == 0>, <Real4ToHalf test 4>
  CheckProc <NumConv_Half 80000000h>, <Real4ToHalf>     ;-0.0
  TestAssert <eax == 8000h>, <Real4ToHalf test 5>
  CheckProc <NumConv_Half 477FE000h>, <Real4ToHalf>     ;65504.0 = max half
  TestAssert <eax == 7BFFh>, <Real4ToHalf test 6>
  CheckProc <NumConv_Half 47800000h>, <Real4ToHalf>     ;65536.0 => +inf
  TestAssert <eax == 7C00h>, <Real4ToHalf test 7>
  CheckProc <NumConv_Half 7F800000h>, <Real4ToHalf>     ;+inf
  TestAssert <eax == 7C00h>, <Real4ToHalf test 8>
  CheckProc <NumConv_Half 0FF800000h>, <Real4ToHalf>    ;-inf
  TestAssert <eax == 0FC00h>, <Real4ToHalf test 9>
  CheckProc <NumConv_Half 7FC00000h>, <Real4ToHalf>     ;NaN => 7FFFh (exp all 1, mantissa != 0)
  TestAssert <eax == 7FFFh>, <Real4ToHalf test 10>
  CheckProc <NumConv_Half 33800000h>, <Real4ToHalf>     ;2^-24 = smallest half subnormal
  TestAssert <eax == 0001h>, <Real4ToHalf test 11>
  CheckProc <NumConv_Half 38800000h>, <Real4ToHalf>     ;2^-14 = smallest half normal
  TestAssert <eax == 0400h>, <Real4ToHalf test 12>
  CheckProc <NumConv_Half 387BA882h>, <Real4ToHalf>     ;6.0E-5 => subnormal 03EFh
  TestAssert <eax == 03EFh>, <Real4ToHalf test 13>
  CheckProc <NumConv_Half 3F801000h>, <Real4ToHalf>     ;1 + 2^-11: tie => even (3C00h)
  TestAssert <eax == 3C00h>, <Real4ToHalf test 14>
  CheckProc <NumConv_Half 3F803000h>, <Real4ToHalf>     ;1 + 3*2^-11: tie => even (3C02h)
  TestAssert <eax == 3C02h>, <Real4ToHalf test 15>
  CheckProc <NumConv_Half 3DCCCCCDh>, <Real4ToHalf>     ;0.1 => 2E66h
  TestAssert <eax == 2E66h>, <Real4ToHalf test 16>
  ;Was LIBRARY BUG (fixed): for tiny values the subnormal shift count (113 - exp) exceeds 31 and "shr esi, cl"
  ;              masks it to 5 bits. 2^-46 (28800000h) has shift 32 => no shift => 0400h instead of 0.
  CheckProc <NumConv_Half 28800000h>, <Real4ToHalf>     ;2^-46 => underflow to +0
  TestAssert <eax == 0>, <Real4ToHalf test 17>

  DbgLine

; ==================================================================================================
; St0ToStrA / St0ToStrW  (FPU st(0) -> string; st(0) is not popped; eax = f_OK or error code)
; ==================================================================================================
  fldz
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 2, f_NOR>, <St0ToStrA>
  TestAssert <eax == f_OK>, <St0ToStrA test 1>
  NumConv_CmpA <addr NumConv_BufA>, "0.00", <St0ToStrA test 2>
  fstp st(0)

  fld1
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 2, f_NOR>, <St0ToStrA>
  NumConv_CmpA <addr NumConv_BufA>, "1.00", <St0ToStrA test 3>
  ;Padding: at least 4 places up to the decimal point
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 4, 1, f_NOR>, <St0ToStrA>
  NumConv_CmpA <addr NumConv_BufA>, "   1.0", <St0ToStrA test 4>
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 1, f_PLUS>, <St0ToStrA>
  NumConv_CmpA <addr NumConv_BufA>, "+1.0", <St0ToStrA test 5>
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 1, f_ALIGN>, <St0ToStrA>
  NumConv_CmpA <addr NumConv_BufA>, " 1.0", <St0ToStrA test 6>
  fstp st(0)

  fld NumConv_r8M15
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 2, f_NOR>, <St0ToStrA>
  NumConv_CmpA <addr NumConv_BufA>, "-1.50", <St0ToStrA test 7>
  CheckProc <invoke St0ToStrW, addr NumConv_BufW, 0, 2, f_NOR>, <St0ToStrW>
  TestAssert <eax == f_OK>, <St0ToStrW test 8>
  NumConv_CmpW <addr NumConv_BufW>, "-1.50", <St0ToStrW test 9>
  fstp st(0)

  fldpi
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 5, f_NOR>, <St0ToStrA>
  NumConv_CmpA <addr NumConv_BufA>, "3.14159", <St0ToStrA test 10>
  CheckProc <invoke St0ToStrW, addr NumConv_BufW, 0, 3, f_SCI>, <St0ToStrW>
  NumConv_CmpW <addr NumConv_BufW>, "3.142E+0000", <St0ToStrW test 11>
  fstp st(0)

  ;Trim right zeros
  fld NumConv_r8P15
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 5, f_NOR or f_TRIM>, <St0ToStrA>
  NumConv_CmpA <addr NumConv_BufA>, "1.5", <St0ToStrA test 12>
  fstp st(0)

  ;Rounding carries into a new integer digit
  fld NumConv_r8_9999
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 2, f_NOR>, <St0ToStrA>
  NumConv_CmpA <addr NumConv_BufA>, "10.00", <St0ToStrA test 13>
  fstp st(0)

  ;Scientific notation, large and small exponents
  fld NumConv_r8Big
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 4, f_SCI>, <St0ToStrA>
  NumConv_CmpA <addr NumConv_BufA>, "1.2346E+0020", <St0ToStrA test 14>
  fstp st(0)
  fld NumConv_r8Small
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 3, f_SCI>, <St0ToStrA>
  NumConv_CmpA <addr NumConv_BufA>, "1.500E-0010", <St0ToStrA test 15>
  fstp st(0)
  fld NumConv_r8E300
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 2, f_SCI>, <St0ToStrA>
  NumConv_CmpA <addr NumConv_BufA>, "1.00E+0300", <St0ToStrA test 16>
  fstp st(0)
  fld NumConv_r8Em300
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 2, f_SCI>, <St0ToStrA>
  NumConv_CmpA <addr NumConv_BufA>, "1.00E-0300", <St0ToStrA test 17>
  fstp st(0)
  ;f_NOR switches to scientific notation with 15 decimals for values >= 10^16
  fld NumConv_r8E20
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 2, f_NOR>, <St0ToStrA>
  NumConv_CmpA <addr NumConv_BufA>, "1.000000000000000E+0020", <St0ToStrA test 18>
  fstp st(0)

  ;Special values
  fld REAL4 ptr NumConv_dPInf
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 2, f_NOR>, <St0ToStrA>
  TestAssert <eax == f_INFP>, <St0ToStrA test 19>
  NumConv_CmpA <addr NumConv_BufA>, "+Inf", <St0ToStrA test 20>
  fstp st(0)
  fld REAL4 ptr NumConv_dNInf
  CheckProc <invoke St0ToStrA, addr NumConv_BufA, 0, 2, f_NOR>, <St0ToStrA>
  TestAssert <eax == f_INFN>, <St0ToStrA test 21>
  NumConv_CmpA <addr NumConv_BufA>, "-Inf", <St0ToStrA test 22>
  fstp st(0)
  fld REAL4 ptr NumConv_dQNaN
  CheckProc <invoke St0ToStrW, addr NumConv_BufW, 0, 2, f_NOR>, <St0ToStrW>
  TestAssert <eax == f_NAN>, <St0ToStrW test 23>
  NumConv_CmpW <addr NumConv_BufW>, "NAN", <St0ToStrW test 24>
  fstp st(0)
  fclex

  ret
TestNumConvFunctions endp
