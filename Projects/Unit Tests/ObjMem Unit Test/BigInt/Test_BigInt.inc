; ==================================================================================================
; Title:      Test_BigInt.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - Extended-precision integer arithmetic.
; Version:    See ObjMemTest.asm
;
; Notes:      OWORD (128-bit) operands are passed as 2 QWORDs (low, high); a YWORD (256-bit)
;             dividend as 4 QWORDs (low-low, high-low, low-high, high-high).
;             Results: rdx:rax (quotient/product), rbx:rcx (remainder) and
;             rbx:rcx:rdx:rax (256-bit product). Expected values computed with Python.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Helper macros (BigInt group only)

;Invoke a proc and save the 128-bit result rdx:rax
BigInt_CallO macro P:req, Args:vararg
  invoke P, Args
  mov BigInt_q0, rax
  mov BigInt_q1, rdx
endm

;Invoke a proc and save rax, rdx, rcx, rbx and the overflow flag
BigInt_CallX macro P:req, Args:vararg
  invoke P, Args
  seto BigInt_bOF
  mov BigInt_q0, rax
  mov BigInt_q1, rdx
  mov BigInt_q2, rcx
  mov BigInt_q3, rbx
endm

;Call a register-argument shift proc (rdx:rax, cl) and save rdx:rax
BigInt_Shift macro P:req, Lo:req, Hi:req, Count:req
  mov rax, Lo
  mov rdx, Hi
  mov cl, Count
  call P
  mov BigInt_q0, rax
  mov BigInt_q1, rdx
endm

;Check the saved 128-bit value BigInt_q1:BigInt_q0
BigInt_AssertO macro Lo:req, Hi:req, TestName:req
  mov rax, Lo
  mov rdx, Hi
  TestAssert <(BigInt_q0 == rax) && (BigInt_q1 == rdx)>, <TestName>
endm

;Check the saved remainder rbx:rcx = BigInt_q3:BigInt_q2
BigInt_AssertR macro Lo:req, Hi:req, TestName:req
  mov rax, Lo
  mov rdx, Hi
  TestAssert <(BigInt_q2 == rax) && (BigInt_q3 == rdx)>, <TestName>
endm

;Check the saved 256-bit value rbx:rcx:rdx:rax = BigInt_q3:BigInt_q2:BigInt_q1:BigInt_q0
BigInt_AssertY macro Q0:req, Q1:req, Q2:req, Q3:req, TestName:req
  mov rax, Q0
  mov rdx, Q1
  mov rcx, Q2
  mov r8, Q3
  TestAssert <(BigInt_q0 == rax) && (BigInt_q1 == rdx) && (BigInt_q2 == rcx) && (BigInt_q3 == r8)>, <TestName>
endm

;Same as CheckProc, but rbx is not checked, since it is a return register (remainder / product)
;of the *DivRem and *yooMul procs. All other non-volatile registers are checked.
BigInt_CheckProc macro Procedure:req, Message:req
  mov xsi, -1
  mov xdi, -1
  mov xSafeRSP, xsp
  mov xSafeRBP, xbp
  mov xSafeRSI, xsi
  mov xSafeRDI, xdi
  mov r12, -1
  mov r13, -1
  mov r14, -1
  mov r15, -1
  mov xSafeR12, r12
  mov xSafeR13, r13
  mov xSafeR14, r14
  mov xSafeR15, r15
  Procedure
  .if xdi != xSafeRDI
    TestFail "&Message& failed preserving rdi"
  .endif
  .if xsi != xSafeRSI
    TestFail "&Message& failed preserving rsi"
  .endif
  .if xsp != xSafeRSP
    TestFail "&Message& failed preserving rsp"
  .endif
  .if xbp != xSafeRBP
    TestFail "&Message& failed preserving rbp"
  .endif
  .if r12 != xSafeR12
    TestFail "&Message& failed preserving r12"
  .endif
  .if r13 != xSafeR13
    TestFail "&Message& failed preserving r13"
  .endif
  .if r14 != xSafeR14
    TestFail "&Message& failed preserving r14"
  .endif
  .if r15 != xSafeR15
    TestFail "&Message& failed preserving r15"
  .endif
endm


.code
TestBigIntFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local BigInt_q0:QWORD, BigInt_q1:QWORD                ;Saved rax, rdx
  local BigInt_q2:QWORD, BigInt_q3:QWORD                ;Saved rcx, rbx
  local BigInt_bOF:BYTE                                 ;Saved overflow flag
  local BigInt_sd0:SDWORD, BigInt_sd1:SDWORD            ;SDWORD arguments
  local BigInt_sd2:SDWORD, BigInt_sd3:SDWORD

  DbgText "Test group: Extended-precision integer arithmetic"
  DbgLine

; ==================================================================================================
; uoShl / soShl  (128-bit shift left, rdx:rax by cl; >= 128 => 0)
; Test value V = 8123456789ABCDEF:0FEDCBA987654321h
; ==================================================================================================
  CheckProc <BigInt_Shift uoShl, 0FEDCBA987654321h, 8123456789ABCDEFh, 0>, <uoShl>
  BigInt_AssertO 0FEDCBA987654321h, 8123456789ABCDEFh, <uoShl test 1>
  CheckProc <BigInt_Shift uoShl, 0FEDCBA987654321h, 8123456789ABCDEFh, 1>, <uoShl>
  BigInt_AssertO 1FDB97530ECA8642h, 02468ACF13579BDEh, <uoShl test 2>
  CheckProc <BigInt_Shift uoShl, 0FEDCBA987654321h, 8123456789ABCDEFh, 63>, <uoShl>
  BigInt_AssertO 8000000000000000h, 87F6E5D4C3B2A190h, <uoShl test 3>
  CheckProc <BigInt_Shift uoShl, 0FEDCBA987654321h, 8123456789ABCDEFh, 64>, <uoShl>
  BigInt_AssertO 0, 0FEDCBA987654321h, <uoShl test 4>
  CheckProc <BigInt_Shift uoShl, 0FEDCBA987654321h, 8123456789ABCDEFh, 127>, <uoShl>
  BigInt_AssertO 0, 8000000000000000h, <uoShl test 5>
  CheckProc <BigInt_Shift uoShl, 0FEDCBA987654321h, 8123456789ABCDEFh, 128>, <uoShl>
  BigInt_AssertO 0, 0, <uoShl test 6>

  CheckProc <BigInt_Shift soShl, 0FEDCBA987654321h, 8123456789ABCDEFh, 0>, <soShl>
  BigInt_AssertO 0FEDCBA987654321h, 8123456789ABCDEFh, <soShl test 1>
  CheckProc <BigInt_Shift soShl, 0FEDCBA987654321h, 8123456789ABCDEFh, 1>, <soShl>
  BigInt_AssertO 1FDB97530ECA8642h, 02468ACF13579BDEh, <soShl test 2>
  CheckProc <BigInt_Shift soShl, 0FEDCBA987654321h, 8123456789ABCDEFh, 63>, <soShl>
  BigInt_AssertO 8000000000000000h, 87F6E5D4C3B2A190h, <soShl test 3>
  CheckProc <BigInt_Shift soShl, 0FEDCBA987654321h, 8123456789ABCDEFh, 64>, <soShl>
  BigInt_AssertO 0, 0FEDCBA987654321h, <soShl test 4>
  CheckProc <BigInt_Shift soShl, 0FEDCBA987654321h, 8123456789ABCDEFh, 127>, <soShl>
  BigInt_AssertO 0, 8000000000000000h, <soShl test 5>
  CheckProc <BigInt_Shift soShl, 0FEDCBA987654321h, 8123456789ABCDEFh, 128>, <soShl>
  BigInt_AssertO 0, 0, <soShl test 6>

  DbgLine

; ==================================================================================================
; uoShr (logical) / soShr (arithmetic, sign extension)  (128-bit shift right, rdx:rax by cl)
; ==================================================================================================
  CheckProc <BigInt_Shift uoShr, 0FEDCBA987654321h, 8123456789ABCDEFh, 0>, <uoShr>
  BigInt_AssertO 0FEDCBA987654321h, 8123456789ABCDEFh, <uoShr test 1>
  CheckProc <BigInt_Shift uoShr, 0FEDCBA987654321h, 8123456789ABCDEFh, 1>, <uoShr>
  BigInt_AssertO 87F6E5D4C3B2A190h, 4091A2B3C4D5E6F7h, <uoShr test 2>
  CheckProc <BigInt_Shift uoShr, 0FEDCBA987654321h, 8123456789ABCDEFh, 63>, <uoShr>
  BigInt_AssertO 02468ACF13579BDEh, 1, <uoShr test 3>
  CheckProc <BigInt_Shift uoShr, 0FEDCBA987654321h, 8123456789ABCDEFh, 64>, <uoShr>
  BigInt_AssertO 8123456789ABCDEFh, 0, <uoShr test 4>
  CheckProc <BigInt_Shift uoShr, 0FEDCBA987654321h, 8123456789ABCDEFh, 127>, <uoShr>
  BigInt_AssertO 1, 0, <uoShr test 5>
  CheckProc <BigInt_Shift uoShr, 0FEDCBA987654321h, 8123456789ABCDEFh, 128>, <uoShr>
  BigInt_AssertO 0, 0, <uoShr test 6>

  CheckProc <BigInt_Shift soShr, 0FEDCBA987654321h, 8123456789ABCDEFh, 0>, <soShr>
  BigInt_AssertO 0FEDCBA987654321h, 8123456789ABCDEFh, <soShr test 1>
  CheckProc <BigInt_Shift soShr, 0FEDCBA987654321h, 8123456789ABCDEFh, 1>, <soShr>
  BigInt_AssertO 87F6E5D4C3B2A190h, 0C091A2B3C4D5E6F7h, <soShr test 2>
  CheckProc <BigInt_Shift soShr, 0FEDCBA987654321h, 8123456789ABCDEFh, 63>, <soShr>
  BigInt_AssertO 02468ACF13579BDEh, -1, <soShr test 3>
  CheckProc <BigInt_Shift soShr, 0FEDCBA987654321h, 8123456789ABCDEFh, 64>, <soShr>
  BigInt_AssertO 8123456789ABCDEFh, -1, <soShr test 4>
  CheckProc <BigInt_Shift soShr, 0FEDCBA987654321h, 8123456789ABCDEFh, 127>, <soShr>
  BigInt_AssertO -1, -1, <soShr test 5>
  CheckProc <BigInt_Shift soShr, 0FEDCBA987654321h, 8123456789ABCDEFh, 128>, <soShr>
  BigInt_AssertO -1, -1, <soShr test 6>
  ;Positive value: no sign extension
  CheckProc <BigInt_Shift soShr, 0, 4000000000000000h, 126>, <soShr>
  BigInt_AssertO 1, 0, <soShr test 7>
  CheckProc <BigInt_Shift soShr, 0, 4000000000000000h, 200>, <soShr>
  BigInt_AssertO 0, 0, <soShr test 8>

  DbgLine

; ==================================================================================================
; uoooMul (source uooodMul.asm) / soooMul  (128 x 128 => low 128 bits)
; ==================================================================================================
  CheckProc <BigInt_CallO uoooMul, -1, 0, -1, 0>, <uoooMul>
  BigInt_AssertO 1, 0FFFFFFFFFFFFFFFEh, <uoooMul test 1>
  CheckProc <BigInt_CallO uoooMul, 0FEDCBA9876543210h, 0123456789ABCDEFh, 3, 0>, <uoooMul>
  BigInt_AssertO 0FC962FC962FC9630h, 0369D0369D0369CFh, <uoooMul test 2>
  CheckProc <BigInt_CallO uoooMul, -1, -1, -1, -1>, <uoooMul>
  BigInt_AssertO 1, 0, <uoooMul test 3>
  CheckProc <BigInt_CallO uoooMul, 0FEDCBA9876543210h, 0123456789ABCDEFh, 2222h, 1111h>, <uoooMul>
  BigInt_AssertO 2A1907F6E5D4C620h, 6AF37C048D159CC9h, <uoooMul test 4>
  CheckProc <BigInt_CallO uoooMul, 0, 0, 0FEDCBA9876543210h, 0123456789ABCDEFh>, <uoooMul>
  BigInt_AssertO 0, 0, <uoooMul test 5>
  CheckProc <BigInt_CallO uoooMul, 0FEDCBA9876543210h, 0123456789ABCDEFh, 1, 0>, <uoooMul>
  BigInt_AssertO 0FEDCBA9876543210h, 0123456789ABCDEFh, <uoooMul test 6>

  CheckProc <BigInt_CallO soooMul, -1, -1, -1, -1>, <soooMul>
  BigInt_AssertO 1, 0, <soooMul test 1>
  CheckProc <BigInt_CallO soooMul, -3, -1, 5, 0>, <soooMul>
  BigInt_AssertO -15, -1, <soooMul test 2>
  CheckProc <BigInt_CallO soooMul, 0, 8000000000000000h, -1, -1>, <soooMul>
  BigInt_AssertO 0, 8000000000000000h, <soooMul test 3>         ;min * -1 wraps to min
  CheckProc <BigInt_CallO soooMul, -7, -1, -6, -1>, <soooMul>
  BigInt_AssertO 42, 0, <soooMul test 4>

  DbgLine

; ==================================================================================================
; uoooDiv / uoooDivRem / uoooRem  (unsigned 128 / 128)
; ==================================================================================================
  CheckProc <BigInt_CallO uoooDiv, -1, -1, 1, 0>, <uoooDiv>
  BigInt_AssertO -1, -1, <uoooDiv test 1>                       ;Division by 1
  CheckProc <BigInt_CallO uoooDiv, 5, 0, 7, 0>, <uoooDiv>
  BigInt_AssertO 0, 0, <uoooDiv test 2>                         ;Dividend < divisor
  CheckProc <BigInt_CallO uoooDiv, -1, -1, 1, 1>, <uoooDiv>
  BigInt_AssertO -1, 0, <uoooDiv test 3>                        ;(2^128-1) / (2^64+1)
  CheckProc <BigInt_CallO uoooDiv, 0FEDCBA9876543210h, 0123456789ABCDEFh, 5, 10h>, <uoooDiv>
  BigInt_AssertO 00123456789ABCDEh, 0, <uoooDiv test 4>
  CheckProc <BigInt_CallO uoooDiv, 100, 0, 7, 0>, <uoooDiv>
  BigInt_AssertO 14, 0, <uoooDiv test 5>
  ;Identity (a * b) / b == a
  invoke uoooMul, 0FEDCBA9876543210h, 0123456789ABCDEFh, 3, 0
  CheckProc <BigInt_CallO uoooDiv, rax, rdx, 3, 0>, <uoooDiv>
  BigInt_AssertO 0FEDCBA9876543210h, 0123456789ABCDEFh, <uoooDiv test 6>

  ;rbx is a return register (remainder) => BigInt_CheckProc
  BigInt_CheckProc <BigInt_CallX uoooDivRem, 100, 0, 7, 0>, <uoooDivRem>
  BigInt_AssertO 14, 0, <uoooDivRem test 1>
  BigInt_AssertR 2, 0, <uoooDivRem test 2>
  BigInt_CheckProc <BigInt_CallX uoooDivRem, 0FEDCBA9876543210h, 0123456789ABCDEFh, 5, 10h>, <uoooDivRem>
  BigInt_AssertO 00123456789ABCDEh, 0, <uoooDivRem test 3>
  BigInt_AssertR 0FE81B4E81B4E81BAh, 0Fh, <uoooDivRem test 4>
  BigInt_CheckProc <BigInt_CallX uoooDivRem, -1, -1, 1, 1>, <uoooDivRem>
  BigInt_AssertO -1, 0, <uoooDivRem test 5>
  BigInt_AssertR 0, 0, <uoooDivRem test 6>
  BigInt_CheckProc <BigInt_CallX uoooDivRem, 5, 0, 7, 0>, <uoooDivRem>
  BigInt_AssertO 0, 0, <uoooDivRem test 7>
  BigInt_AssertR 5, 0, <uoooDivRem test 8>
  BigInt_CheckProc <BigInt_CallX uoooDivRem, -1, -1, 1, 0>, <uoooDivRem>
  BigInt_AssertO -1, -1, <uoooDivRem test 9>
  BigInt_AssertR 0, 0, <uoooDivRem test 10>

  CheckProc <BigInt_CallO uoooRem, 100, 0, 7, 0>, <uoooRem>
  BigInt_AssertO 2, 0, <uoooRem test 1>
  CheckProc <BigInt_CallO uoooRem, 0FEDCBA9876543210h, 0123456789ABCDEFh, 5, 10h>, <uoooRem>
  BigInt_AssertO 0FE81B4E81B4E81BAh, 0Fh, <uoooRem test 2>
  CheckProc <BigInt_CallO uoooRem, 5, 0, 7, 0>, <uoooRem>
  BigInt_AssertO 5, 0, <uoooRem test 3>
  ;Was LIBRARY BUG (fixed): uoooRem tests the divisor high word with "or eax, eax" (32-bit) instead of
  ;              "or rax, rax". A divisor whose high QWORD has only bits 32..63 set takes the
  ;              64-bit path and the high word is ignored. (2^100+5) rem (2^96+3) = 2^96-40,
  ;              the library computes (2^100+5) mod 3 = 0. (A low word of 0 would even raise #DE.)
  CheckProc <BigInt_CallO uoooRem, 5, 1000000000h, 3, 100000000h>, <uoooRem>
  BigInt_AssertO 0FFFFFFFFFFFFFFD8h, 0FFFFFFFFh, <uoooRem test 4>

  DbgLine

; ==================================================================================================
; soooDiv / soooDivRem / soooRem  (signed 128 / 128, truncation towards 0)
; ==================================================================================================
  CheckProc <BigInt_CallO soooDiv, -100, -1, 7, 0>, <soooDiv>
  BigInt_AssertO -14, -1, <soooDiv test 1>
  CheckProc <BigInt_CallO soooDiv, 100, 0, -7, -1>, <soooDiv>
  BigInt_AssertO -14, -1, <soooDiv test 2>
  CheckProc <BigInt_CallO soooDiv, -100, -1, -7, -1>, <soooDiv>
  BigInt_AssertO 14, 0, <soooDiv test 3>
  ;-(2^100) / (2^70+1)
  CheckProc <BigInt_CallO soooDiv, 0, 0FFFFFFF000000000h, 1, 40h>, <soooDiv>
  BigInt_AssertO 0FFFFFFFFC0000001h, -1, <soooDiv test 4>
  ;(2^126+12345) / -(2^65+7)
  CheckProc <BigInt_CallO soooDiv, 3039h, 4000000000000000h, -7, 0FFFFFFFFFFFFFFFDh>, <soooDiv>
  BigInt_AssertO 0E000000000000001h, -1, <soooDiv test 5>
  CheckProc <BigInt_CallO soooDiv, -5, -1, 1, 0>, <soooDiv>
  BigInt_AssertO -5, -1, <soooDiv test 6>                       ;Division by 1
  CheckProc <BigInt_CallO soooDiv, -5, -1, 7, 0>, <soooDiv>
  BigInt_AssertO 0, 0, <soooDiv test 7>                         ;|Dividend| < |divisor|

  BigInt_CheckProc <BigInt_CallX soooDivRem, -100, -1, 7, 0>, <soooDivRem>
  BigInt_AssertO -14, -1, <soooDivRem test 1>
  BigInt_AssertR -2, -1, <soooDivRem test 2>
  BigInt_CheckProc <BigInt_CallX soooDivRem, 100, 0, -7, -1>, <soooDivRem>
  BigInt_AssertO -14, -1, <soooDivRem test 3>
  BigInt_AssertR 2, 0, <soooDivRem test 4>
  BigInt_CheckProc <BigInt_CallX soooDivRem, -100, -1, -7, -1>, <soooDivRem>
  BigInt_AssertO 14, 0, <soooDivRem test 5>
  BigInt_AssertR -2, -1, <soooDivRem test 6>
  BigInt_CheckProc <BigInt_CallX soooDivRem, 0, 0FFFFFFF000000000h, 1, 40h>, <soooDivRem>
  BigInt_AssertO 0FFFFFFFFC0000001h, -1, <soooDivRem test 7>
  BigInt_AssertR 3FFFFFFFh, 0FFFFFFFFFFFFFFC0h, <soooDivRem test 8>
  BigInt_CheckProc <BigInt_CallX soooDivRem, 3039h, 4000000000000000h, -7, 0FFFFFFFFFFFFFFFDh>, <soooDivRem>
  BigInt_AssertO 0E000000000000001h, -1, <soooDivRem test 9>
  BigInt_AssertR 2000000000003040h, 1, <soooDivRem test 10>

  CheckProc <BigInt_CallO soooRem, -100, -1, 7, 0>, <soooRem>
  BigInt_AssertO -2, -1, <soooRem test 1>
  ;Was LIBRARY BUG (fixed): soooRem increments the sign counter (rdi) for a negative divisor too, so the
  ;              remainder is negated whenever ANY operand is negative. The remainder must have
  ;              the sign of the dividend (as soooDivRem does): 100 rem -7 = 2, library gives -2.
  CheckProc <BigInt_CallO soooRem, 100, 0, -7, -1>, <soooRem>
  BigInt_AssertO 2, 0, <soooRem test 2>
  CheckProc <BigInt_CallO soooRem, -100, -1, -7, -1>, <soooRem>
  BigInt_AssertO -2, -1, <soooRem test 3>
  ;Was LIBRARY BUG (fixed): the large-divisor path of soooRem uses rbx ("mov rbx, rax"), but rbx is not in
  ;              the uses clause (uses rdi rsi) => CheckProc reports "failed preserving".
  CheckProc <BigInt_CallO soooRem, 3039h, 4000000000000000h, 7, 2>, <soooRem>
  BigInt_AssertO 2000000000003040h, 1, <soooRem test 4>

  DbgLine

; ==================================================================================================
; uyooMul / syooMul  (128 x 128 => 256-bit product in rbx:rcx:rdx:rax)
; ==================================================================================================
  BigInt_CheckProc <BigInt_CallX uyooMul, 3, 0, 5, 0>, <uyooMul>
  BigInt_AssertY 15, 0, 0, 0, <uyooMul test 1>
  ;(2^127-1)^2: both high words < 2^63
  BigInt_CheckProc <BigInt_CallX uyooMul, -1, 7FFFFFFFFFFFFFFFh, -1, 7FFFFFFFFFFFFFFFh>, <uyooMul>
  BigInt_AssertY 1, 0, -1, 3FFFFFFFFFFFFFFFh, <uyooMul test 2>
  ;Was LIBRARY BUG (fixed): uxxxMul_XP.inc computes the high-high partial product with "imul" (signed)
  ;              instead of "mul", so the unsigned product is wrong if a high word has bit 63 set (tests 3, 4).
  ;              (2^128-1)^2 = FFFFFFFFFFFFFFFF:FFFFFFFFFFFFFFFE:0:1
  BigInt_CheckProc <BigInt_CallX uyooMul, -1, -1, -1, -1>, <uyooMul>
  BigInt_AssertY 1, 0, 0FFFFFFFFFFFFFFFEh, -1, <uyooMul test 3>
  BigInt_CheckProc <BigInt_CallX uyooMul, 0FEDCBA9876543210h, 0123456789ABCDEFh, 0123456789ABCDEFh, 0FEDCBA9876543210h>, <uyooMul>
  BigInt_AssertY 2236D88FE5618CF0h, 0BCB448E0E2B4BD63h, 1FF2E48E8A71DE69h, 0121FA00AD77D743h, <uyooMul test 4>

  BigInt_CheckProc <BigInt_CallX syooMul, -1, -1, -1, -1>, <syooMul>
  BigInt_AssertY 1, 0, 0, 0, <syooMul test 1>                   ;-1 * -1
  BigInt_CheckProc <BigInt_CallX syooMul, -1, -1, 1, 0>, <syooMul>
  BigInt_AssertY -1, -1, -1, -1, <syooMul test 2>               ;-1 * 1
  BigInt_CheckProc <BigInt_CallX syooMul, -1, 7FFFFFFFFFFFFFFFh, -1, 7FFFFFFFFFFFFFFFh>, <syooMul>
  BigInt_AssertY 1, 0, -1, 3FFFFFFFFFFFFFFFh, <syooMul test 3>  ;max * max
  BigInt_CheckProc <BigInt_CallX syooMul, 0, 8000000000000000h, 0, 8000000000000000h>, <syooMul>
  BigInt_AssertY 0, 0, 0, 4000000000000000h, <syooMul test 4>   ;min * min = 2^254
  BigInt_CheckProc <BigInt_CallX syooMul, 0, 8000000000000000h, -1, 7FFFFFFFFFFFFFFFh>, <syooMul>
  BigInt_AssertY 0, 8000000000000000h, 0, 0C000000000000000h, <syooMul test 5> ;min * max
  BigInt_CheckProc <BigInt_CallX syooMul, 0EEDDCCBBAA998878h, 0FEDCBA9876543210h, 99AABBCCDDEEFF00h, 7EDCBA9876543210h>, <syooMul>
  BigInt_AssertY 0B8667C1B667F8800h, 3CEE6B924053A90Fh, 549CB596B78F9645h, 0FF6FA8B3175E0FB5h, <syooMul test 6>

  DbgLine

; ==================================================================================================
; uoyoDivRem / soyoDivRem  (256 / 128 => 128-bit quotient rdx:rax, remainder rbx:rcx, OF)
; D  = 0:1234h:56789ABCDEF01234h:56789ABCDEF01234h
; Ds = 0:5:56789ABCDEF01234h:56789ABCDEF01234h
; ==================================================================================================
  ;Divisor < 2^64
  BigInt_CheckProc <BigInt_CallX uoyoDivRem, 56789ABCDEF01234h, 56789ABCDEF01234h, 5, 0, 10, 0>, <uoyoDivRem>
  BigInt_AssertO 08A5A912E31801D2h, 88A5A912E31801D2h, <uoyoDivRem test 1>
  BigInt_AssertR 0, 0, <uoyoDivRem test 2>
  TestAssert <BigInt_bOF == 0>, <uoyoDivRem test 3>
  ;Divisor = 5 * 2^64 (high word only)
  BigInt_CheckProc <BigInt_CallX uoyoDivRem, 56789ABCDEF01234h, 56789ABCDEF01234h, 1234h, 0, 0, 5>, <uoyoDivRem>
  BigInt_AssertO 114B5225C63003A4h, 3A4h, <uoyoDivRem test 4>
  BigInt_AssertR 56789ABCDEF01234h, 0, <uoyoDivRem test 5>
  ;Divisor = 2^64
  BigInt_CheckProc <BigInt_CallX uoyoDivRem, 56789ABCDEF01234h, 56789ABCDEF01234h, 1234h, 0, 0, 1>, <uoyoDivRem>
  BigInt_AssertO 56789ABCDEF01234h, 1234h, <uoyoDivRem test 6>
  BigInt_AssertR 56789ABCDEF01234h, 0, <uoyoDivRem test 7>
  ;Divisor = 1 with Ds (no overflow)
  BigInt_CheckProc <BigInt_CallX uoyoDivRem, 56789ABCDEF01234h, 56789ABCDEF01234h, 0, 0, 1, 0>, <uoyoDivRem>
  BigInt_AssertO 56789ABCDEF01234h, 56789ABCDEF01234h, <uoyoDivRem test 8>
  BigInt_AssertR 0, 0, <uoyoDivRem test 9>
  ;Divisor = 1 with D => quotient does not fit into 128 bits => OF
  ;Was LIBRARY BUG (fixed): OF was set (mov si, 8000h / dec si) but the proc epilogue "add rsp, 38h" clears it
  ;              before ret (verified with a manual call), so callers never see the overflow.
  BigInt_CheckProc <BigInt_CallX uoyoDivRem, 56789ABCDEF01234h, 56789ABCDEF01234h, 1234h, 0, 1, 0>, <uoyoDivRem>
  TestAssert <BigInt_bOF == 1>, <uoyoDivRem test 10>
  ;Divisor = 2^64 + 1
  BigInt_CheckProc <BigInt_CallX uoyoDivRem, 56789ABCDEF01234h, 56789ABCDEF01234h, 1234h, 0, 1, 1>, <uoyoDivRem>
  BigInt_AssertO 56789ABCDEF00000h, 1234h, <uoyoDivRem test 11>
  BigInt_AssertR 1234h, 0, <uoyoDivRem test 12>
  TestAssert <BigInt_bOF == 0>, <uoyoDivRem test 13>
  ;2^128 / (2^64+1)
  BigInt_CheckProc <BigInt_CallX uoyoDivRem, 0, 0, 1, 0, 1, 1>, <uoyoDivRem>
  BigInt_AssertO -1, 0, <uoyoDivRem test 14>
  BigInt_AssertR 1, 0, <uoyoDivRem test 15>
  ;Normalized divisor (bit 127 set)
  BigInt_CheckProc <BigInt_CallX uoyoDivRem, 56789ABCDEF01234h, 56789ABCDEF01234h, 1234h, 0, 23h, 8000000000000001h>, <uoyoDivRem>
  BigInt_AssertO 2468h, 0, <uoyoDivRem test 16>
  BigInt_AssertR 56789ABCDEEB17FCh, 56789ABCDEEFEDCCh, <uoyoDivRem test 17>
  ;Zero dividend
  BigInt_CheckProc <BigInt_CallX uoyoDivRem, 0, 0, 0, 0, 23h, 8000000000000001h>, <uoyoDivRem>
  BigInt_AssertO 0, 0, <uoyoDivRem test 18>
  BigInt_AssertR 0, 0, <uoyoDivRem test 19>
  ;Was LIBRARY BUG (fixed): Normalize (uxxxDivRem_XP.inc) shifted the divisor left by bsr(high word) instead of
  ;              63 - bsr(high word). Divisors whose high word is not 1 and has bit 63 clear are
  ;              not normalized (or lose bits), giving wrong results or a near-endless adjust loop.
  ;              D / (7FFFFFFFFFFFFFFF:1) = 2468h rem 56789ABCDEF0369C:56789ABCDEEFEDCC
  BigInt_CheckProc <BigInt_CallX uoyoDivRem, 56789ABCDEF01234h, 56789ABCDEF01234h, 1234h, 0, 1, 7FFFFFFFFFFFFFFFh>, <uoyoDivRem>
  BigInt_AssertO 2468h, 0, <uoyoDivRem test 20>
  BigInt_AssertR 56789ABCDEEFEDCCh, 56789ABCDEF0369Ch, <uoyoDivRem test 21>
  ;Was HANG (fixed): D / (2^104 + 1) did not return (the long-division adjust loop decremented
  ;      the quotient guess one by one) due to the normalization bug above.
  ;      D / (2^104+1) = 123456789Ah rem 0BCDEF01234:56789AAAAA99999A (expected values: Python)
  BigInt_CheckProc <BigInt_CallX uoyoDivRem, 56789ABCDEF01234h, 56789ABCDEF01234h, 1234h, 0, 1, 10000000000h>, <uoyoDivRem>
  BigInt_AssertO 123456789Ah, 0, <uoyoDivRem test 22>
  BigInt_AssertR 56789AAAAA99999Ah, 0BCDEF01234h, <uoyoDivRem test 23>

  ;-7 / 2 = -3 rem -1
  BigInt_CheckProc <BigInt_CallX soyoDivRem, -7, -1, -1, -1, 2, 0>, <soyoDivRem>
  BigInt_AssertO -3, -1, <soyoDivRem test 1>
  BigInt_AssertR -1, -1, <soyoDivRem test 2>
  TestAssert <BigInt_bOF == 0>, <soyoDivRem test 3>
  ;7 / -2 = -3 rem 1
  BigInt_CheckProc <BigInt_CallX soyoDivRem, 7, 0, 0, 0, -2, -1>, <soyoDivRem>
  BigInt_AssertO -3, -1, <soyoDivRem test 4>
  BigInt_AssertR 1, 0, <soyoDivRem test 5>
  ;D / -(2^64+1)
  BigInt_CheckProc <BigInt_CallX soyoDivRem, 56789ABCDEF01234h, 56789ABCDEF01234h, 1234h, 0, -1, 0FFFFFFFFFFFFFFFEh>, <soyoDivRem>
  BigInt_AssertO 0A987654321100000h, 0FFFFFFFFFFFFEDCBh, <soyoDivRem test 6>
  BigInt_AssertR 1234h, 0, <soyoDivRem test 7>
  ;-D2 / 10, D2 = 0:1:56789ABCDEF01234h:56789ABCDEF01234h
  BigInt_CheckProc <BigInt_CallX soyoDivRem, 0A9876543210FEDCCh, 0A9876543210FEDCBh, -2, -1, 10, 0>, <soyoDivRem>
  BigInt_AssertO 5DC0BD53834E6495h, 0DDC0BD53834E6494h, <soyoDivRem test 8>
  BigInt_AssertR -6, -1, <soyoDivRem test 9>
  ;2^127 / 1 => signed quotient overflow => OF
  ;Was LIBRARY BUG (fixed): same as uoyoDivRem test 10 - OF was lost in the epilogue (add rsp, ...)
  BigInt_CheckProc <BigInt_CallX soyoDivRem, 0, 8000000000000000h, 0, 0, 1, 0>, <soyoDivRem>
  TestAssert <BigInt_bOF == 1>, <soyoDivRem test 10>
  ;-2^127 / 1 and 2^127 / -1 => -2^127, the smallest valid quotient
  ;Was LIBRARY BUG (fixed): reported as overflow
  BigInt_CheckProc <BigInt_CallX soyoDivRem, 0, 8000000000000000h, -1, -1, 1, 0>, <soyoDivRem>
  BigInt_AssertO 0, 8000000000000000h, <soyoDivRem test 11>
  BigInt_AssertR 0, 0, <soyoDivRem test 12>
  TestAssert <BigInt_bOF == 0>, <soyoDivRem test 13>
  BigInt_CheckProc <BigInt_CallX soyoDivRem, 0, 8000000000000000h, 0, 0, -1, -1>, <soyoDivRem>
  BigInt_AssertO 0, 8000000000000000h, <soyoDivRem test 14>
  TestAssert <BigInt_bOF == 0>, <soyoDivRem test 15>
  ;(-2^127 - 1) / 1 => overflow
  BigInt_CheckProc <BigInt_CallX soyoDivRem, -1, 7FFFFFFFFFFFFFFFh, -1, -1, 1, 0>, <soyoDivRem>
  TestAssert <BigInt_bOF == 1>, <soyoDivRem test 16>

  DbgLine

; ==================================================================================================
; MulDiv64  (signed 64 x 64 / 64 with 128-bit intermediate => rdx:rax)
; ==================================================================================================
  mov rax, 4000000000000000h
  CheckProc <BigInt_CallO MulDiv64, rax, 8, 16>, <MulDiv64>
  BigInt_AssertO 2000000000000000h, 0, <MulDiv64 test 1>        ;2^62 * 8 / 16 (product > 2^64)
  CheckProc <BigInt_CallO MulDiv64, -5, 7, 2>, <MulDiv64>
  BigInt_AssertO -17, -1, <MulDiv64 test 2>                     ;-35 / 2 => -17
  mov rax, 7FFFFFFFFFFFFFFFh
  CheckProc <BigInt_CallO MulDiv64, rax, rax, rax>, <MulDiv64>
  BigInt_AssertO 7FFFFFFFFFFFFFFFh, 0, <MulDiv64 test 3>        ;(a * b) / b == a
  mov rax, 4000000000000000h
  CheckProc <BigInt_CallO MulDiv64, rax, rax, 3>, <MulDiv64>
  BigInt_AssertO 5555555555555555h, 0555555555555555h, <MulDiv64 test 4>
  CheckProc <BigInt_CallO MulDiv64, 10, -10, -1>, <MulDiv64>
  BigInt_AssertO 100, 0, <MulDiv64 test 5>

  DbgLine

; ==================================================================================================
; sqqqDiv / sqqqMul  (64-bit versions present in ObjMem\64; QWORD operands as 2 SDWORDs lo, hi)
; ==================================================================================================
  mov BigInt_sd0, 100
  mov BigInt_sd1, 0
  mov BigInt_sd2, 7
  mov BigInt_sd3, 0
  CheckProc <BigInt_CallO sqqqDiv, BigInt_sd0, BigInt_sd1, BigInt_sd2, BigInt_sd3>, <sqqqDiv>
  TestAssert <BigInt_q0 == 14>, <sqqqDiv test 1>
  ;Was LIBRARY BUG (fixed): the 64-bit sqqqDiv/sqqqMul read "SQWORD ptr sdDividendLo", i.e. the 8-byte home
  ;              slot of the 1st argument, so the high SDWORD (2nd argument, next slot) is ignored.
  ;              In addition sqqqDiv uses "xor edx, edx" instead of "cqo" before idiv.
  ;              -100 / 7 => expected -14.
  mov BigInt_sd0, -100
  mov BigInt_sd1, -1
  CheckProc <BigInt_CallO sqqqDiv, BigInt_sd0, BigInt_sd1, BigInt_sd2, BigInt_sd3>, <sqqqDiv>
  TestAssert <BigInt_q0 == -14>, <sqqqDiv test 2>

  mov BigInt_sd0, 3
  mov BigInt_sd1, 0
  mov BigInt_sd2, 5
  mov BigInt_sd3, 0
  CheckProc <BigInt_CallO sqqqMul, BigInt_sd0, BigInt_sd1, BigInt_sd2, BigInt_sd3>, <sqqqMul>
  BigInt_AssertO 15, 0, <sqqqMul test 1>
  mov BigInt_sd0, -3
  mov BigInt_sd1, -1
  CheckProc <BigInt_CallO sqqqMul, BigInt_sd0, BigInt_sd1, BigInt_sd2, BigInt_sd3>, <sqqqMul>
  BigInt_AssertO -15, -1, <sqqqMul test 2>

  DbgLine

; ==================================================================================================
; 32-bit only procs (QWORD arithmetic in ObjMem\32): not linkable in this 64-bit build
; ==================================================================================================
  ;skipped: 32-bit only
  TestSkip "sqqqDivRem: skipped - 32-bit only"
  TestSkip "sqqqRem: skipped - 32-bit only"
  TestSkip "soqqMul: skipped - 32-bit only"
  TestSkip "sqoqDivRem: skipped - 32-bit only"
  TestSkip "sqShl: skipped - 32-bit only"
  TestSkip "sqShr: skipped - 32-bit only"
  TestSkip "uqqqDiv: skipped - 32-bit only"
  TestSkip "uqqqDivRem: skipped - 32-bit only"
  TestSkip "uqqqMul: skipped - 32-bit only"
  TestSkip "uqqqRem: skipped - 32-bit only"
  TestSkip "uoqqMul: skipped - 32-bit only"
  TestSkip "uqoqDivRem: skipped - 32-bit only"
  TestSkip "uqShl: skipped - 32-bit only"
  TestSkip "uqShr: skipped - 32-bit only"

  ret
TestBigIntFunctions endp
