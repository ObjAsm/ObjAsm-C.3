; ==================================================================================================
; Title:      Test_BigInt32.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - Extended-precision integer arithmetic, 32-bit procedures.
; Version:    See ObjMemTest.asm
;
; Notes:      32-bit counterpart of Test_BigInt.inc. QWORD (64-bit) operands are passed as 2 DWORDs
;             (low, high); an OWORD (128-bit) dividend as 4 DWORDs, lowest first.
;             Results: edx::eax (quotient/product), ebx::ecx (remainder) and
;             ebx::ecx::edx::eax (128-bit product). Expected values computed with Python.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Helper macros (BigInt group only)

;Invoke a proc and save eax, edx, ecx, ebx and the overflow flag
BigInt_Call macro P:req, Args:vararg
  invoke P, Args
  seto BigInt_bOF
  mov BigInt_d0, eax
  mov BigInt_d1, edx
  mov BigInt_d2, ecx
  mov BigInt_d3, ebx
endm

;Call a register-argument shift proc (edx::eax, cl) and save edx::eax
BigInt_Shift macro P:req, Lo:req, Hi:req, Count:req
  mov eax, Lo
  mov edx, Hi
  mov cl, Count
  call P
  mov BigInt_d0, eax
  mov BigInt_d1, edx
endm

;Check the saved 64-bit value BigInt_d1::BigInt_d0
BigInt_AssertQ macro Lo:req, Hi:req, TestName:req
  TestAssert <(BigInt_d0 == Lo) && (BigInt_d1 == Hi)>, <TestName>
endm

;Check the saved remainder ebx::ecx = BigInt_d3::BigInt_d2
BigInt_AssertR macro Lo:req, Hi:req, TestName:req
  TestAssert <(BigInt_d2 == Lo) && (BigInt_d3 == Hi)>, <TestName>
endm

;Check the saved 128-bit value ebx::ecx::edx::eax
BigInt_AssertO macro D0:req, D1:req, D2:req, D3:req, TestName:req
  TestAssert <(BigInt_d0 == D0) && (BigInt_d1 == D1) && (BigInt_d2 == D2) && (BigInt_d3 == D3)>, <TestName>
endm

;Same as CheckProc, but ebx is not checked, since it is a return register (remainder / product)
;of the *DivRem and *oqqMul procs. All other non-volatile registers are checked.
BigInt_CheckProc macro Procedure:req, Message:req
  mov esi, -1
  mov edi, -1
  mov xSafeRSP, esp
  mov xSafeRBP, ebp
  Procedure
  .if edi != -1
    TestFail "&Message& failed preserving edi"
  .endif
  .if esi != -1
    TestFail "&Message& failed preserving esi"
  .endif
  .if esp != xSafeRSP
    TestFail "&Message& failed preserving esp"
  .endif
  .if ebp != xSafeRBP
    TestFail "&Message& failed preserving ebp"
  .endif
endm


.code
TestBigIntFunctions proc TEST_PROC_USES
  local BigInt_d0:DWORD, BigInt_d1:DWORD                ;Saved eax, edx
  local BigInt_d2:DWORD, BigInt_d3:DWORD                ;Saved ecx, ebx
  local BigInt_bOF:BYTE                                 ;Saved overflow flag

  DbgText "Test group: Extended-precision integer arithmetic"

  DbgLine

; ==================================================================================================
; uqShl / sqShl / uqShr / sqShr  (64-bit shifts, edx::eax by cl)
; ==================================================================================================
  CheckProc <BigInt_Shift uqShl, 89ABCDEFh, 81234567h, 0>, <uqShl>
  BigInt_AssertQ 89ABCDEFh, 81234567h, <uqShl test 1>
  CheckProc <BigInt_Shift uqShl, 89ABCDEFh, 81234567h, 1>, <uqShl>
  BigInt_AssertQ 13579BDEh, 2468ACFh, <uqShl test 2>
  CheckProc <BigInt_Shift uqShl, 89ABCDEFh, 81234567h, 31>, <uqShl>
  BigInt_AssertQ 80000000h, 0C4D5E6F7h, <uqShl test 3>
  CheckProc <BigInt_Shift uqShl, 89ABCDEFh, 81234567h, 32>, <uqShl>
  BigInt_AssertQ 0h, 89ABCDEFh, <uqShl test 4>
  CheckProc <BigInt_Shift uqShl, 89ABCDEFh, 81234567h, 33>, <uqShl>
  BigInt_AssertQ 0h, 13579BDEh, <uqShl test 5>
  CheckProc <BigInt_Shift uqShl, 89ABCDEFh, 81234567h, 63>, <uqShl>
  BigInt_AssertQ 0h, 80000000h, <uqShl test 6>
  CheckProc <BigInt_Shift uqShl, 89ABCDEFh, 81234567h, 64>, <uqShl>
  BigInt_AssertQ 0h, 0h, <uqShl test 7>
  CheckProc <BigInt_Shift uqShl, 89ABCDEFh, 81234567h, 200>, <uqShl>
  BigInt_AssertQ 0h, 0h, <uqShl test 8>
  CheckProc <BigInt_Shift uqShl, 1h, 40000000h, 0>, <uqShl>
  BigInt_AssertQ 1h, 40000000h, <uqShl test 9>
  CheckProc <BigInt_Shift uqShl, 1h, 40000000h, 1>, <uqShl>
  BigInt_AssertQ 2h, 80000000h, <uqShl test 10>
  CheckProc <BigInt_Shift uqShl, 1h, 40000000h, 31>, <uqShl>
  BigInt_AssertQ 80000000h, 0h, <uqShl test 11>
  CheckProc <BigInt_Shift uqShl, 1h, 40000000h, 32>, <uqShl>
  BigInt_AssertQ 0h, 1h, <uqShl test 12>
  CheckProc <BigInt_Shift uqShl, 1h, 40000000h, 33>, <uqShl>
  BigInt_AssertQ 0h, 2h, <uqShl test 13>
  CheckProc <BigInt_Shift uqShl, 1h, 40000000h, 63>, <uqShl>
  BigInt_AssertQ 0h, 80000000h, <uqShl test 14>
  CheckProc <BigInt_Shift uqShl, 1h, 40000000h, 64>, <uqShl>
  BigInt_AssertQ 0h, 0h, <uqShl test 15>
  CheckProc <BigInt_Shift uqShl, 1h, 40000000h, 200>, <uqShl>
  BigInt_AssertQ 0h, 0h, <uqShl test 16>
  CheckProc <BigInt_Shift sqShl, 89ABCDEFh, 81234567h, 0>, <sqShl>
  BigInt_AssertQ 89ABCDEFh, 81234567h, <sqShl test 1>
  CheckProc <BigInt_Shift sqShl, 89ABCDEFh, 81234567h, 1>, <sqShl>
  BigInt_AssertQ 13579BDEh, 2468ACFh, <sqShl test 2>
  CheckProc <BigInt_Shift sqShl, 89ABCDEFh, 81234567h, 31>, <sqShl>
  BigInt_AssertQ 80000000h, 0C4D5E6F7h, <sqShl test 3>
  CheckProc <BigInt_Shift sqShl, 89ABCDEFh, 81234567h, 32>, <sqShl>
  BigInt_AssertQ 0h, 89ABCDEFh, <sqShl test 4>
  CheckProc <BigInt_Shift sqShl, 89ABCDEFh, 81234567h, 33>, <sqShl>
  BigInt_AssertQ 0h, 13579BDEh, <sqShl test 5>
  CheckProc <BigInt_Shift sqShl, 89ABCDEFh, 81234567h, 63>, <sqShl>
  BigInt_AssertQ 0h, 80000000h, <sqShl test 6>
  CheckProc <BigInt_Shift sqShl, 89ABCDEFh, 81234567h, 64>, <sqShl>
  BigInt_AssertQ 0h, 0h, <sqShl test 7>
  CheckProc <BigInt_Shift sqShl, 89ABCDEFh, 81234567h, 200>, <sqShl>
  BigInt_AssertQ 0h, 0h, <sqShl test 8>
  CheckProc <BigInt_Shift sqShl, 1h, 40000000h, 0>, <sqShl>
  BigInt_AssertQ 1h, 40000000h, <sqShl test 9>
  CheckProc <BigInt_Shift sqShl, 1h, 40000000h, 1>, <sqShl>
  BigInt_AssertQ 2h, 80000000h, <sqShl test 10>
  CheckProc <BigInt_Shift sqShl, 1h, 40000000h, 31>, <sqShl>
  BigInt_AssertQ 80000000h, 0h, <sqShl test 11>
  CheckProc <BigInt_Shift sqShl, 1h, 40000000h, 32>, <sqShl>
  BigInt_AssertQ 0h, 1h, <sqShl test 12>
  CheckProc <BigInt_Shift sqShl, 1h, 40000000h, 33>, <sqShl>
  BigInt_AssertQ 0h, 2h, <sqShl test 13>
  CheckProc <BigInt_Shift sqShl, 1h, 40000000h, 63>, <sqShl>
  BigInt_AssertQ 0h, 80000000h, <sqShl test 14>
  CheckProc <BigInt_Shift sqShl, 1h, 40000000h, 64>, <sqShl>
  BigInt_AssertQ 0h, 0h, <sqShl test 15>
  CheckProc <BigInt_Shift sqShl, 1h, 40000000h, 200>, <sqShl>
  BigInt_AssertQ 0h, 0h, <sqShl test 16>
  CheckProc <BigInt_Shift uqShr, 89ABCDEFh, 81234567h, 0>, <uqShr>
  BigInt_AssertQ 89ABCDEFh, 81234567h, <uqShr test 1>
  CheckProc <BigInt_Shift uqShr, 89ABCDEFh, 81234567h, 1>, <uqShr>
  BigInt_AssertQ 0C4D5E6F7h, 4091A2B3h, <uqShr test 2>
  CheckProc <BigInt_Shift uqShr, 89ABCDEFh, 81234567h, 31>, <uqShr>
  BigInt_AssertQ 2468ACFh, 1h, <uqShr test 3>
  CheckProc <BigInt_Shift uqShr, 89ABCDEFh, 81234567h, 32>, <uqShr>
  BigInt_AssertQ 81234567h, 0h, <uqShr test 4>
  CheckProc <BigInt_Shift uqShr, 89ABCDEFh, 81234567h, 33>, <uqShr>
  BigInt_AssertQ 4091A2B3h, 0h, <uqShr test 5>
  CheckProc <BigInt_Shift uqShr, 89ABCDEFh, 81234567h, 63>, <uqShr>
  BigInt_AssertQ 1h, 0h, <uqShr test 6>
  CheckProc <BigInt_Shift uqShr, 89ABCDEFh, 81234567h, 64>, <uqShr>
  BigInt_AssertQ 0h, 0h, <uqShr test 7>
  CheckProc <BigInt_Shift uqShr, 89ABCDEFh, 81234567h, 200>, <uqShr>
  BigInt_AssertQ 0h, 0h, <uqShr test 8>
  CheckProc <BigInt_Shift uqShr, 1h, 40000000h, 0>, <uqShr>
  BigInt_AssertQ 1h, 40000000h, <uqShr test 9>
  CheckProc <BigInt_Shift uqShr, 1h, 40000000h, 1>, <uqShr>
  BigInt_AssertQ 0h, 20000000h, <uqShr test 10>
  CheckProc <BigInt_Shift uqShr, 1h, 40000000h, 31>, <uqShr>
  BigInt_AssertQ 80000000h, 0h, <uqShr test 11>
  CheckProc <BigInt_Shift uqShr, 1h, 40000000h, 32>, <uqShr>
  BigInt_AssertQ 40000000h, 0h, <uqShr test 12>
  CheckProc <BigInt_Shift uqShr, 1h, 40000000h, 33>, <uqShr>
  BigInt_AssertQ 20000000h, 0h, <uqShr test 13>
  CheckProc <BigInt_Shift uqShr, 1h, 40000000h, 63>, <uqShr>
  BigInt_AssertQ 0h, 0h, <uqShr test 14>
  CheckProc <BigInt_Shift uqShr, 1h, 40000000h, 64>, <uqShr>
  BigInt_AssertQ 0h, 0h, <uqShr test 15>
  CheckProc <BigInt_Shift uqShr, 1h, 40000000h, 200>, <uqShr>
  BigInt_AssertQ 0h, 0h, <uqShr test 16>
  CheckProc <BigInt_Shift sqShr, 89ABCDEFh, 81234567h, 0>, <sqShr>
  BigInt_AssertQ 89ABCDEFh, 81234567h, <sqShr test 1>
  CheckProc <BigInt_Shift sqShr, 89ABCDEFh, 81234567h, 1>, <sqShr>
  BigInt_AssertQ 0C4D5E6F7h, 0C091A2B3h, <sqShr test 2>
  CheckProc <BigInt_Shift sqShr, 89ABCDEFh, 81234567h, 31>, <sqShr>
  BigInt_AssertQ 2468ACFh, 0FFFFFFFFh, <sqShr test 3>
  CheckProc <BigInt_Shift sqShr, 89ABCDEFh, 81234567h, 32>, <sqShr>
  BigInt_AssertQ 81234567h, 0FFFFFFFFh, <sqShr test 4>
  CheckProc <BigInt_Shift sqShr, 89ABCDEFh, 81234567h, 33>, <sqShr>
  BigInt_AssertQ 0C091A2B3h, 0FFFFFFFFh, <sqShr test 5>
  CheckProc <BigInt_Shift sqShr, 89ABCDEFh, 81234567h, 63>, <sqShr>
  BigInt_AssertQ 0FFFFFFFFh, 0FFFFFFFFh, <sqShr test 6>
  CheckProc <BigInt_Shift sqShr, 89ABCDEFh, 81234567h, 64>, <sqShr>
  BigInt_AssertQ 0FFFFFFFFh, 0FFFFFFFFh, <sqShr test 7>
  CheckProc <BigInt_Shift sqShr, 89ABCDEFh, 81234567h, 200>, <sqShr>
  BigInt_AssertQ 0FFFFFFFFh, 0FFFFFFFFh, <sqShr test 8>
  CheckProc <BigInt_Shift sqShr, 1h, 40000000h, 0>, <sqShr>
  BigInt_AssertQ 1h, 40000000h, <sqShr test 9>
  CheckProc <BigInt_Shift sqShr, 1h, 40000000h, 1>, <sqShr>
  BigInt_AssertQ 0h, 20000000h, <sqShr test 10>
  CheckProc <BigInt_Shift sqShr, 1h, 40000000h, 31>, <sqShr>
  BigInt_AssertQ 80000000h, 0h, <sqShr test 11>
  CheckProc <BigInt_Shift sqShr, 1h, 40000000h, 32>, <sqShr>
  BigInt_AssertQ 40000000h, 0h, <sqShr test 12>
  CheckProc <BigInt_Shift sqShr, 1h, 40000000h, 33>, <sqShr>
  BigInt_AssertQ 20000000h, 0h, <sqShr test 13>
  CheckProc <BigInt_Shift sqShr, 1h, 40000000h, 63>, <sqShr>
  BigInt_AssertQ 0h, 0h, <sqShr test 14>
  CheckProc <BigInt_Shift sqShr, 1h, 40000000h, 64>, <sqShr>
  BigInt_AssertQ 0h, 0h, <sqShr test 15>
  CheckProc <BigInt_Shift sqShr, 1h, 40000000h, 200>, <sqShr>
  BigInt_AssertQ 0h, 0h, <sqShr test 16>

  DbgLine

; ==================================================================================================
; uqqqMul / uoqqMul  (unsigned 64 x 64 => 64-bit product in edx::eax / 128-bit in ebx::ecx::edx::eax)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): (32 bit) uqqqMul (Common\qqqMul_32P.inc) multiplies the low DWORD of the multiplier by itself.
  CheckProc <BigInt_Call uqqqMul, 3h, 0h, 5h, 0h>, <uqqqMul>
  BigInt_AssertQ 0Fh, 0h, <uqqqMul test 1>
  CheckProc <BigInt_Call uqqqMul, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh>, <uqqqMul>
  BigInt_AssertQ 1h, 0h, <uqqqMul test 2>
  CheckProc <BigInt_Call uqqqMul, 76543210h, 0FEDCBA98h, 89ABCDEFh, 1234567h>, <uqqqMul>
  BigInt_AssertQ 0E5618CF0h, 2236D88Fh, <uqqqMul test 3>
  CheckProc <BigInt_Call uqqqMul, 0h, 1h, 0h, 1h>, <uqqqMul>
  BigInt_AssertQ 0h, 0h, <uqqqMul test 4>
  CheckProc <BigInt_Call uqqqMul, 0h, 0h, 0FFFFFFFFh, 0FFFFFFFFh>, <uqqqMul>
  BigInt_AssertQ 0h, 0h, <uqqqMul test 5>
  CheckProc <BigInt_Call uqqqMul, 0FFFFFFFFh, 0h, 0FFFFFFFFh, 0h>, <uqqqMul>
  BigInt_AssertQ 1h, 0FFFFFFFEh, <uqqqMul test 6>
  CheckProc <BigInt_Call uqqqMul, 0FFFFFFFFh, 7FFFFFFFh, 0FFFFFFFFh, 7FFFFFFFh>, <uqqqMul>
  BigInt_AssertQ 1h, 0h, <uqqqMul test 7>
  CheckProc <BigInt_Call uqqqMul, 0FFFFFFFFh, 80000000h, 80000000h, 0FFFFFFFFh>, <uqqqMul>
  BigInt_AssertQ 80000000h, 80000000h, <uqqqMul test 8>
  BigInt_CheckProc <BigInt_Call uoqqMul, 3h, 0h, 5h, 0h>, <uoqqMul>
  BigInt_AssertO 0Fh, 0h, 0h, 0h, <uoqqMul test 1>
  BigInt_CheckProc <BigInt_Call uoqqMul, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh>, <uoqqMul>
  BigInt_AssertO 1h, 0h, 0FFFFFFFEh, 0FFFFFFFFh, <uoqqMul test 2>
  BigInt_CheckProc <BigInt_Call uoqqMul, 76543210h, 0FEDCBA98h, 89ABCDEFh, 1234567h>, <uoqqMul>
  BigInt_AssertO 0E5618CF0h, 2236D88Fh, 0AD77D742h, 121FA00h, <uoqqMul test 3>
  BigInt_CheckProc <BigInt_Call uoqqMul, 0h, 1h, 0h, 1h>, <uoqqMul>
  BigInt_AssertO 0h, 0h, 1h, 0h, <uoqqMul test 4>
  BigInt_CheckProc <BigInt_Call uoqqMul, 0h, 0h, 0FFFFFFFFh, 0FFFFFFFFh>, <uoqqMul>
  BigInt_AssertO 0h, 0h, 0h, 0h, <uoqqMul test 5>
  BigInt_CheckProc <BigInt_Call uoqqMul, 0FFFFFFFFh, 0h, 0FFFFFFFFh, 0h>, <uoqqMul>
  BigInt_AssertO 1h, 0FFFFFFFEh, 0h, 0h, <uoqqMul test 6>
  BigInt_CheckProc <BigInt_Call uoqqMul, 0FFFFFFFFh, 7FFFFFFFh, 0FFFFFFFFh, 7FFFFFFFh>, <uoqqMul>
  BigInt_AssertO 1h, 0h, 0FFFFFFFFh, 3FFFFFFFh, <uoqqMul test 7>
  BigInt_CheckProc <BigInt_Call uoqqMul, 0FFFFFFFFh, 80000000h, 80000000h, 0FFFFFFFFh>, <uoqqMul>
  BigInt_AssertO 80000000h, 80000000h, 0BFFFFFFEh, 80000000h, <uoqqMul test 8>

  DbgLine

; ==================================================================================================
; uqqqDiv / uqqqRem / uqqqDivRem  (unsigned 64 / 64)
; ==================================================================================================
  CheckProc <BigInt_Call uqqqDiv, 64h, 0h, 7h, 0h>, <uqqqDiv>
  BigInt_AssertQ 0Eh, 0h, <uqqqDiv test 1>
  CheckProc <BigInt_Call uqqqRem, 64h, 0h, 7h, 0h>, <uqqqRem>
  BigInt_AssertQ 2h, 0h, <uqqqRem test 1>
  BigInt_CheckProc <BigInt_Call uqqqDivRem, 64h, 0h, 7h, 0h>, <uqqqDivRem>
  BigInt_AssertQ 0Eh, 0h, <uqqqDivRem test 1>
  BigInt_AssertR 2h, 0h, <uqqqDivRem test 2>
  CheckProc <BigInt_Call uqqqDiv, 0FFFFFFFFh, 0FFFFFFFFh, 1h, 0h>, <uqqqDiv>
  BigInt_AssertQ 0FFFFFFFFh, 0FFFFFFFFh, <uqqqDiv test 2>
  CheckProc <BigInt_Call uqqqRem, 0FFFFFFFFh, 0FFFFFFFFh, 1h, 0h>, <uqqqRem>
  BigInt_AssertQ 0h, 0h, <uqqqRem test 2>
  BigInt_CheckProc <BigInt_Call uqqqDivRem, 0FFFFFFFFh, 0FFFFFFFFh, 1h, 0h>, <uqqqDivRem>
  BigInt_AssertQ 0FFFFFFFFh, 0FFFFFFFFh, <uqqqDivRem test 3>
  BigInt_AssertR 0h, 0h, <uqqqDivRem test 4>
  CheckProc <BigInt_Call uqqqDiv, 5h, 0h, 7h, 0h>, <uqqqDiv>
  BigInt_AssertQ 0h, 0h, <uqqqDiv test 3>
  CheckProc <BigInt_Call uqqqRem, 5h, 0h, 7h, 0h>, <uqqqRem>
  BigInt_AssertQ 5h, 0h, <uqqqRem test 3>
  BigInt_CheckProc <BigInt_Call uqqqDivRem, 5h, 0h, 7h, 0h>, <uqqqDivRem>
  BigInt_AssertQ 0h, 0h, <uqqqDivRem test 5>
  BigInt_AssertR 5h, 0h, <uqqqDivRem test 6>
  CheckProc <BigInt_Call uqqqDiv, 0FFFFFFFFh, 0FFFFFFFFh, 1h, 1h>, <uqqqDiv>
  BigInt_AssertQ 0FFFFFFFFh, 0h, <uqqqDiv test 4>
  CheckProc <BigInt_Call uqqqRem, 0FFFFFFFFh, 0FFFFFFFFh, 1h, 1h>, <uqqqRem>
  BigInt_AssertQ 0h, 0h, <uqqqRem test 4>
  BigInt_CheckProc <BigInt_Call uqqqDivRem, 0FFFFFFFFh, 0FFFFFFFFh, 1h, 1h>, <uqqqDivRem>
  BigInt_AssertQ 0FFFFFFFFh, 0h, <uqqqDivRem test 7>
  BigInt_AssertR 0h, 0h, <uqqqDivRem test 8>
  CheckProc <BigInt_Call uqqqDiv, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh>, <uqqqDiv>
  BigInt_AssertQ 1h, 0h, <uqqqDiv test 5>
  CheckProc <BigInt_Call uqqqRem, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh>, <uqqqRem>
  BigInt_AssertQ 0h, 0h, <uqqqRem test 5>
  BigInt_CheckProc <BigInt_Call uqqqDivRem, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh>, <uqqqDivRem>
  BigInt_AssertQ 1h, 0h, <uqqqDivRem test 9>
  BigInt_AssertR 0h, 0h, <uqqqDivRem test 10>
  CheckProc <BigInt_Call uqqqDiv, 9ABCDEF0h, 12345678h, 12345h, 0h>, <uqqqDiv>
  BigInt_AssertQ 5B00205h, 1000h, <uqqqDiv test 6>
  CheckProc <BigInt_Call uqqqRem, 9ABCDEF0h, 12345678h, 12345h, 0h>, <uqqqRem>
  BigInt_AssertQ 0A497h, 0h, <uqqqRem test 6>
  BigInt_CheckProc <BigInt_Call uqqqDivRem, 9ABCDEF0h, 12345678h, 12345h, 0h>, <uqqqDivRem>
  BigInt_AssertQ 5B00205h, 1000h, <uqqqDivRem test 11>
  BigInt_AssertR 0A497h, 0h, <uqqqDivRem test 12>
  CheckProc <BigInt_Call uqqqDiv, 76543210h, 0FEDCBA98h, 23456789h, 1h>, <uqqqDiv>
  BigInt_AssertQ 0E0000000h, 0h, <uqqqDiv test 7>
  CheckProc <BigInt_Call uqqqRem, 76543210h, 0FEDCBA98h, 23456789h, 1h>, <uqqqRem>
  BigInt_AssertQ 96543210h, 0h, <uqqqRem test 7>
  BigInt_CheckProc <BigInt_Call uqqqDivRem, 76543210h, 0FEDCBA98h, 23456789h, 1h>, <uqqqDivRem>
  BigInt_AssertQ 0E0000000h, 0h, <uqqqDivRem test 13>
  BigInt_AssertR 96543210h, 0h, <uqqqDivRem test 14>
  CheckProc <BigInt_Call uqqqDiv, 0FFFFFFFFh, 0FFFFFFFFh, 0h, 80000000h>, <uqqqDiv>
  BigInt_AssertQ 1h, 0h, <uqqqDiv test 8>
  CheckProc <BigInt_Call uqqqRem, 0FFFFFFFFh, 0FFFFFFFFh, 0h, 80000000h>, <uqqqRem>
  BigInt_AssertQ 0FFFFFFFFh, 7FFFFFFFh, <uqqqRem test 8>
  BigInt_CheckProc <BigInt_Call uqqqDivRem, 0FFFFFFFFh, 0FFFFFFFFh, 0h, 80000000h>, <uqqqDivRem>
  BigInt_AssertQ 1h, 0h, <uqqqDivRem test 15>
  BigInt_AssertR 0FFFFFFFFh, 7FFFFFFFh, <uqqqDivRem test 16>
  CheckProc <BigInt_Call uqqqDiv, 0h, 80000000h, 0FFFFFFFFh, 0h>, <uqqqDiv>
  BigInt_AssertQ 80000000h, 0h, <uqqqDiv test 9>
  CheckProc <BigInt_Call uqqqRem, 0h, 80000000h, 0FFFFFFFFh, 0h>, <uqqqRem>
  BigInt_AssertQ 80000000h, 0h, <uqqqRem test 9>
  BigInt_CheckProc <BigInt_Call uqqqDivRem, 0h, 80000000h, 0FFFFFFFFh, 0h>, <uqqqDivRem>
  BigInt_AssertQ 80000000h, 0h, <uqqqDivRem test 17>
  BigInt_AssertR 80000000h, 0h, <uqqqDivRem test 18>
  CheckProc <BigInt_Call uqqqDiv, 0h, 0FFFFFFFFh, 0FFFFFFFFh, 1h>, <uqqqDiv>
  BigInt_AssertQ 7FFFFFFFh, 0h, <uqqqDiv test 10>
  CheckProc <BigInt_Call uqqqRem, 0h, 0FFFFFFFFh, 0FFFFFFFFh, 1h>, <uqqqRem>
  BigInt_AssertQ 7FFFFFFFh, 1h, <uqqqRem test 10>
  BigInt_CheckProc <BigInt_Call uqqqDivRem, 0h, 0FFFFFFFFh, 0FFFFFFFFh, 1h>, <uqqqDivRem>
  BigInt_AssertQ 7FFFFFFFh, 0h, <uqqqDivRem test 19>
  BigInt_AssertR 7FFFFFFFh, 1h, <uqqqDivRem test 20>
  CheckProc <BigInt_Call uqqqDiv, 0h, 0h, 3h, 0h>, <uqqqDiv>
  BigInt_AssertQ 0h, 0h, <uqqqDiv test 11>
  CheckProc <BigInt_Call uqqqRem, 0h, 0h, 3h, 0h>, <uqqqRem>
  BigInt_AssertQ 0h, 0h, <uqqqRem test 11>
  BigInt_CheckProc <BigInt_Call uqqqDivRem, 0h, 0h, 3h, 0h>, <uqqqDivRem>
  BigInt_AssertQ 0h, 0h, <uqqqDivRem test 21>
  BigInt_AssertR 0h, 0h, <uqqqDivRem test 22>
  CheckProc <BigInt_Call uqqqDiv, 76543210h, 0FEDCBA98h, 76543211h, 0FEDCBA98h>, <uqqqDiv>
  BigInt_AssertQ 0h, 0h, <uqqqDiv test 12>
  CheckProc <BigInt_Call uqqqRem, 76543210h, 0FEDCBA98h, 76543211h, 0FEDCBA98h>, <uqqqRem>
  BigInt_AssertQ 76543210h, 0FEDCBA98h, <uqqqRem test 12>
  BigInt_CheckProc <BigInt_Call uqqqDivRem, 76543210h, 0FEDCBA98h, 76543211h, 0FEDCBA98h>, <uqqqDivRem>
  BigInt_AssertQ 0h, 0h, <uqqqDivRem test 23>
  BigInt_AssertR 76543210h, 0FEDCBA98h, <uqqqDivRem test 24>

  DbgLine

; ==================================================================================================
; uqoqDivRem  (unsigned 128 / 64 => quotient edx::eax, remainder ebx::ecx, OF on overflow)
; ==================================================================================================
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 64h, 0h, 0h, 0h, 7h, 0h>, <uqoqDivRem>
  BigInt_AssertQ 0Eh, 0h, <uqoqDivRem test 1>
  BigInt_AssertR 2h, 0h, <uqoqDivRem test 2>
  TestAssert <BigInt_bOF == 0>, <uqoqDivRem test 3>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 56789ABCh, 56789ABCh, 1234h, 0h, 0h, 50000h>, <uqoqDivRem>
  BigInt_AssertQ 3A4114Bh, 0h, <uqoqDivRem test 4>
  BigInt_AssertR 56789ABCh, 19ABCh, <uqoqDivRem test 5>
  TestAssert <BigInt_bOF == 0>, <uqoqDivRem test 6>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 56789ABCh, 56789ABCh, 1234h, 0h, 10000h, 10000h>, <uqoqDivRem>
  BigInt_AssertQ 12345678h, 0h, <uqoqDivRem test 7>
  BigInt_AssertR 9ABCh, 8888h, <uqoqDivRem test 8>
  TestAssert <BigInt_bOF == 0>, <uqoqDivRem test 9>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 0FFFFFFFFh, 0FFFFFFFFh, 0h, 0h, 1h, 0h>, <uqoqDivRem>
  BigInt_AssertQ 0FFFFFFFFh, 0FFFFFFFFh, <uqoqDivRem test 10>
  BigInt_AssertR 0h, 0h, <uqoqDivRem test 11>
  TestAssert <BigInt_bOF == 0>, <uqoqDivRem test 12>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 9ABCDEF0h, 12345678h, 5h, 0h, 0Ah, 0h>, <uqoqDivRem>
  BigInt_AssertQ 0A912E318h, 81D208A5h, <uqoqDivRem test 13>
  BigInt_AssertR 0h, 0h, <uqoqDivRem test 14>
  TestAssert <BigInt_bOF == 0>, <uqoqDivRem test 15>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 9ABCDEF0h, 12345678h, 5h, 0h, 0h, 5h>, <uqoqDivRem>
  BigInt_AssertQ 3A4114Bh, 1h, <uqoqDivRem test 16>
  BigInt_AssertR 9ABCDEF0h, 1h, <uqoqDivRem test 17>
  TestAssert <BigInt_bOF == 0>, <uqoqDivRem test 18>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 0h, 0h, 1h, 0h, 1h, 1h>, <uqoqDivRem>
  BigInt_AssertQ 0FFFFFFFFh, 0h, <uqoqDivRem test 19>
  BigInt_AssertR 1h, 0h, <uqoqDivRem test 20>
  TestAssert <BigInt_bOF == 0>, <uqoqDivRem test 21>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 56789ABCh, 0h, 1234h, 0h, 1h, 80000000h>, <uqoqDivRem>
  BigInt_AssertQ 2468h, 0h, <uqoqDivRem test 22>
  BigInt_AssertR 56787654h, 0h, <uqoqDivRem test 23>
  TestAssert <BigInt_bOF == 0>, <uqoqDivRem test 24>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 56789ABCh, 56789ABCh, 1234h, 0h, 1h, 7FFFFFFFh>, <uqoqDivRem>
  BigInt_AssertQ 2468h, 0h, <uqoqDivRem test 25>
  BigInt_AssertR 56787654h, 5678BF24h, <uqoqDivRem test 26>
  TestAssert <BigInt_bOF == 0>, <uqoqDivRem test 27>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 0BCDEF012h, 3456789Ah, 12h, 0h, 1h, 100h>, <uqoqDivRem>
  BigInt_AssertQ 12345678h, 0h, <uqoqDivRem test 28>
  BigInt_AssertR 0AAAA999Ah, 9Ah, <uqoqDivRem test 29>
  TestAssert <BigInt_bOF == 0>, <uqoqDivRem test 30>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 0h, 0h, 0h, 0h, 1h, 80000000h>, <uqoqDivRem>
  BigInt_AssertQ 0h, 0h, <uqoqDivRem test 31>
  BigInt_AssertR 0h, 0h, <uqoqDivRem test 32>
  TestAssert <BigInt_bOF == 0>, <uqoqDivRem test 33>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFEh, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh>, <uqoqDivRem>
  BigInt_AssertQ 0FFFFFFFFh, 0FFFFFFFFh, <uqoqDivRem test 34>
  BigInt_AssertR 0FFFFFFFEh, 0FFFFFFFFh, <uqoqDivRem test 35>
  TestAssert <BigInt_bOF == 0>, <uqoqDivRem test 36>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 0h, 0h, 1234h, 0h, 1h, 0h>, <uqoqDivRem>
  TestAssert <BigInt_bOF == 1>, <uqoqDivRem test 37>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh>, <uqoqDivRem>
  TestAssert <BigInt_bOF == 1>, <uqoqDivRem test 38>
  BigInt_CheckProc <BigInt_Call uqoqDivRem, 0h, 0h, 7h, 0h, 7h, 0h>, <uqoqDivRem>
  TestAssert <BigInt_bOF == 1>, <uqoqDivRem test 39>

  DbgLine

; ==================================================================================================
; sqqqMul / soqqMul  (signed 64 x 64 => 64-bit product in edx::eax / 128-bit in ebx::ecx::edx::eax)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): (32 bit) sqqqMul (Common\qqqMul_32P.inc) multiplies the low DWORD of the multiplier by itself.
  CheckProc <BigInt_Call sqqqMul, 3h, 0h, 5h, 0h>, <sqqqMul>
  BigInt_AssertQ 0Fh, 0h, <sqqqMul test 1>
  CheckProc <BigInt_Call sqqqMul, 0FFFFFFFDh, 0FFFFFFFFh, 5h, 0h>, <sqqqMul>
  BigInt_AssertQ 0FFFFFFF1h, 0FFFFFFFFh, <sqqqMul test 2>
  CheckProc <BigInt_Call sqqqMul, 0FFFFFFFDh, 0FFFFFFFFh, 0FFFFFFFBh, 0FFFFFFFFh>, <sqqqMul>
  BigInt_AssertQ 0Fh, 0h, <sqqqMul test 3>
  CheckProc <BigInt_Call sqqqMul, 0FFFFFFFFh, 0FFFFFFFFh, 1h, 0h>, <sqqqMul>
  BigInt_AssertQ 0FFFFFFFFh, 0FFFFFFFFh, <sqqqMul test 4>
  CheckProc <BigInt_Call sqqqMul, 0h, 80000000h, 0h, 80000000h>, <sqqqMul>
  BigInt_AssertQ 0h, 0h, <sqqqMul test 5>
  CheckProc <BigInt_Call sqqqMul, 0h, 80000000h, 0FFFFFFFFh, 7FFFFFFFh>, <sqqqMul>
  BigInt_AssertQ 0h, 80000000h, <sqqqMul test 6>
  CheckProc <BigInt_Call sqqqMul, 0FFFFFFFFh, 7FFFFFFFh, 0FFFFFFFFh, 7FFFFFFFh>, <sqqqMul>
  BigInt_AssertQ 1h, 0h, <sqqqMul test 7>
  CheckProc <BigInt_Call sqqqMul, 76543211h, 0FEDCBA98h, 76543210h, 7EDCBA98h>, <sqqqMul>
  BigInt_AssertQ 1A9E7310h, 5DC92770h, <sqqqMul test 8>
  CheckProc <BigInt_Call sqqqMul, 0h, 0h, 0FFFFFFFFh, 0FFFFFFFFh>, <sqqqMul>
  BigInt_AssertQ 0h, 0h, <sqqqMul test 9>
  BigInt_CheckProc <BigInt_Call soqqMul, 3h, 0h, 5h, 0h>, <soqqMul>
  BigInt_AssertO 0Fh, 0h, 0h, 0h, <soqqMul test 1>
  BigInt_CheckProc <BigInt_Call soqqMul, 0FFFFFFFDh, 0FFFFFFFFh, 5h, 0h>, <soqqMul>
  BigInt_AssertO 0FFFFFFF1h, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, <soqqMul test 2>
  BigInt_CheckProc <BigInt_Call soqqMul, 0FFFFFFFDh, 0FFFFFFFFh, 0FFFFFFFBh, 0FFFFFFFFh>, <soqqMul>
  BigInt_AssertO 0Fh, 0h, 0h, 0h, <soqqMul test 3>
  BigInt_CheckProc <BigInt_Call soqqMul, 0FFFFFFFFh, 0FFFFFFFFh, 1h, 0h>, <soqqMul>
  BigInt_AssertO 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, <soqqMul test 4>
  BigInt_CheckProc <BigInt_Call soqqMul, 0h, 80000000h, 0h, 80000000h>, <soqqMul>
  BigInt_AssertO 0h, 0h, 0h, 40000000h, <soqqMul test 5>
  BigInt_CheckProc <BigInt_Call soqqMul, 0h, 80000000h, 0FFFFFFFFh, 7FFFFFFFh>, <soqqMul>
  BigInt_AssertO 0h, 80000000h, 0h, 0C0000000h, <soqqMul test 6>
  BigInt_CheckProc <BigInt_Call soqqMul, 0FFFFFFFFh, 7FFFFFFFh, 0FFFFFFFFh, 7FFFFFFFh>, <soqqMul>
  BigInt_AssertO 1h, 0h, 0FFFFFFFFh, 3FFFFFFFh, <soqqMul test 7>
  BigInt_CheckProc <BigInt_Call soqqMul, 76543211h, 0FEDCBA98h, 76543210h, 7EDCBA98h>, <soqqMul>
  BigInt_AssertO 1A9E7310h, 5DC92770h, 175E0FB5h, 0FF6FA8B3h, <soqqMul test 8>
  BigInt_CheckProc <BigInt_Call soqqMul, 0h, 0h, 0FFFFFFFFh, 0FFFFFFFFh>, <soqqMul>
  BigInt_AssertO 0h, 0h, 0h, 0h, <soqqMul test 9>

  DbgLine

; ==================================================================================================
; sqqqDiv / sqqqRem / sqqqDivRem  (signed, truncation towards 0 64 / 64)
; ==================================================================================================
  CheckProc <BigInt_Call sqqqDiv, 0FFFFFF9Ch, 0FFFFFFFFh, 7h, 0h>, <sqqqDiv>
  BigInt_AssertQ 0FFFFFFF2h, 0FFFFFFFFh, <sqqqDiv test 1>
  CheckProc <BigInt_Call sqqqRem, 0FFFFFF9Ch, 0FFFFFFFFh, 7h, 0h>, <sqqqRem>
  BigInt_AssertQ 0FFFFFFFEh, 0FFFFFFFFh, <sqqqRem test 1>
  BigInt_CheckProc <BigInt_Call sqqqDivRem, 0FFFFFF9Ch, 0FFFFFFFFh, 7h, 0h>, <sqqqDivRem>
  BigInt_AssertQ 0FFFFFFF2h, 0FFFFFFFFh, <sqqqDivRem test 1>
  BigInt_AssertR 0FFFFFFFEh, 0FFFFFFFFh, <sqqqDivRem test 2>
  CheckProc <BigInt_Call sqqqDiv, 64h, 0h, 0FFFFFFF9h, 0FFFFFFFFh>, <sqqqDiv>
  BigInt_AssertQ 0FFFFFFF2h, 0FFFFFFFFh, <sqqqDiv test 2>
  CheckProc <BigInt_Call sqqqRem, 64h, 0h, 0FFFFFFF9h, 0FFFFFFFFh>, <sqqqRem>
  BigInt_AssertQ 2h, 0h, <sqqqRem test 2>
  BigInt_CheckProc <BigInt_Call sqqqDivRem, 64h, 0h, 0FFFFFFF9h, 0FFFFFFFFh>, <sqqqDivRem>
  BigInt_AssertQ 0FFFFFFF2h, 0FFFFFFFFh, <sqqqDivRem test 3>
  BigInt_AssertR 2h, 0h, <sqqqDivRem test 4>
  CheckProc <BigInt_Call sqqqDiv, 0FFFFFF9Ch, 0FFFFFFFFh, 0FFFFFFF9h, 0FFFFFFFFh>, <sqqqDiv>
  BigInt_AssertQ 0Eh, 0h, <sqqqDiv test 3>
  CheckProc <BigInt_Call sqqqRem, 0FFFFFF9Ch, 0FFFFFFFFh, 0FFFFFFF9h, 0FFFFFFFFh>, <sqqqRem>
  BigInt_AssertQ 0FFFFFFFEh, 0FFFFFFFFh, <sqqqRem test 3>
  BigInt_CheckProc <BigInt_Call sqqqDivRem, 0FFFFFF9Ch, 0FFFFFFFFh, 0FFFFFFF9h, 0FFFFFFFFh>, <sqqqDivRem>
  BigInt_AssertQ 0Eh, 0h, <sqqqDivRem test 5>
  BigInt_AssertR 0FFFFFFFEh, 0FFFFFFFFh, <sqqqDivRem test 6>
  CheckProc <BigInt_Call sqqqDiv, 5h, 0h, 0FFFFFFF9h, 0FFFFFFFFh>, <sqqqDiv>
  BigInt_AssertQ 0h, 0h, <sqqqDiv test 4>
  CheckProc <BigInt_Call sqqqRem, 5h, 0h, 0FFFFFFF9h, 0FFFFFFFFh>, <sqqqRem>
  BigInt_AssertQ 5h, 0h, <sqqqRem test 4>
  BigInt_CheckProc <BigInt_Call sqqqDivRem, 5h, 0h, 0FFFFFFF9h, 0FFFFFFFFh>, <sqqqDivRem>
  BigInt_AssertQ 0h, 0h, <sqqqDivRem test 7>
  BigInt_AssertR 5h, 0h, <sqqqDivRem test 8>
  CheckProc <BigInt_Call sqqqDiv, 0FFFFFFFBh, 0FFFFFFFFh, 7h, 0h>, <sqqqDiv>
  BigInt_AssertQ 0h, 0h, <sqqqDiv test 5>
  CheckProc <BigInt_Call sqqqRem, 0FFFFFFFBh, 0FFFFFFFFh, 7h, 0h>, <sqqqRem>
  BigInt_AssertQ 0FFFFFFFBh, 0FFFFFFFFh, <sqqqRem test 5>
  BigInt_CheckProc <BigInt_Call sqqqDivRem, 0FFFFFFFBh, 0FFFFFFFFh, 7h, 0h>, <sqqqDivRem>
  BigInt_AssertQ 0h, 0h, <sqqqDivRem test 9>
  BigInt_AssertR 0FFFFFFFBh, 0FFFFFFFFh, <sqqqDivRem test 10>
  CheckProc <BigInt_Call sqqqDiv, 0FFFFFFFFh, 0FFFFFFFFh, 1h, 0h>, <sqqqDiv>
  BigInt_AssertQ 0FFFFFFFFh, 0FFFFFFFFh, <sqqqDiv test 6>
  CheckProc <BigInt_Call sqqqRem, 0FFFFFFFFh, 0FFFFFFFFh, 1h, 0h>, <sqqqRem>
  BigInt_AssertQ 0h, 0h, <sqqqRem test 6>
  BigInt_CheckProc <BigInt_Call sqqqDivRem, 0FFFFFFFFh, 0FFFFFFFFh, 1h, 0h>, <sqqqDivRem>
  BigInt_AssertQ 0FFFFFFFFh, 0FFFFFFFFh, <sqqqDivRem test 11>
  BigInt_AssertR 0h, 0h, <sqqqDivRem test 12>
  CheckProc <BigInt_Call sqqqDiv, 0h, 80000000h, 1h, 0h>, <sqqqDiv>
  BigInt_AssertQ 0h, 80000000h, <sqqqDiv test 7>
  CheckProc <BigInt_Call sqqqRem, 0h, 80000000h, 1h, 0h>, <sqqqRem>
  BigInt_AssertQ 0h, 0h, <sqqqRem test 7>
  BigInt_CheckProc <BigInt_Call sqqqDivRem, 0h, 80000000h, 1h, 0h>, <sqqqDivRem>
  BigInt_AssertQ 0h, 80000000h, <sqqqDivRem test 13>
  BigInt_AssertR 0h, 0h, <sqqqDivRem test 14>
  CheckProc <BigInt_Call sqqqDiv, 0h, 80000000h, 2h, 0h>, <sqqqDiv>
  BigInt_AssertQ 0h, 0C0000000h, <sqqqDiv test 8>
  CheckProc <BigInt_Call sqqqRem, 0h, 80000000h, 2h, 0h>, <sqqqRem>
  BigInt_AssertQ 0h, 0h, <sqqqRem test 8>
  BigInt_CheckProc <BigInt_Call sqqqDivRem, 0h, 80000000h, 2h, 0h>, <sqqqDivRem>
  BigInt_AssertQ 0h, 0C0000000h, <sqqqDivRem test 15>
  BigInt_AssertR 0h, 0h, <sqqqDivRem test 16>
  CheckProc <BigInt_Call sqqqDiv, 0FFFFFFFFh, 7FFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh>, <sqqqDiv>
  BigInt_AssertQ 1h, 80000000h, <sqqqDiv test 9>
  CheckProc <BigInt_Call sqqqRem, 0FFFFFFFFh, 7FFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh>, <sqqqRem>
  BigInt_AssertQ 0h, 0h, <sqqqRem test 9>
  BigInt_CheckProc <BigInt_Call sqqqDivRem, 0FFFFFFFFh, 7FFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh>, <sqqqDivRem>
  BigInt_AssertQ 1h, 80000000h, <sqqqDivRem test 17>
  BigInt_AssertR 0h, 0h, <sqqqDivRem test 18>
  CheckProc <BigInt_Call sqqqDiv, 0h, 80000000h, 1h, 1h>, <sqqqDiv>
  BigInt_AssertQ 80000001h, 0FFFFFFFFh, <sqqqDiv test 10>
  CheckProc <BigInt_Call sqqqRem, 0h, 80000000h, 1h, 1h>, <sqqqRem>
  BigInt_AssertQ 7FFFFFFFh, 0FFFFFFFFh, <sqqqRem test 10>
  BigInt_CheckProc <BigInt_Call sqqqDivRem, 0h, 80000000h, 1h, 1h>, <sqqqDivRem>
  BigInt_AssertQ 80000001h, 0FFFFFFFFh, <sqqqDivRem test 19>
  BigInt_AssertR 7FFFFFFFh, 0FFFFFFFFh, <sqqqDivRem test 20>
  CheckProc <BigInt_Call sqqqDiv, 9ABCDEF0h, 12345678h, 0DCBA9877h, 0FFFFFFFEh>, <sqqqDiv>
  BigInt_AssertQ 0F0000000h, 0FFFFFFFFh, <sqqqDiv test 11>
  CheckProc <BigInt_Call sqqqRem, 9ABCDEF0h, 12345678h, 0DCBA9877h, 0FFFFFFFEh>, <sqqqRem>
  BigInt_AssertQ 0ABCDEF0h, 0h, <sqqqRem test 11>
  BigInt_CheckProc <BigInt_Call sqqqDivRem, 9ABCDEF0h, 12345678h, 0DCBA9877h, 0FFFFFFFEh>, <sqqqDivRem>
  BigInt_AssertQ 0F0000000h, 0FFFFFFFFh, <sqqqDivRem test 21>
  BigInt_AssertR 0ABCDEF0h, 0h, <sqqqDivRem test 22>
  CheckProc <BigInt_Call sqqqDiv, 65432110h, 0EDCBA987h, 23456789h, 1h>, <sqqqDiv>
  BigInt_AssertQ 0F0000000h, 0FFFFFFFFh, <sqqqDiv test 12>
  CheckProc <BigInt_Call sqqqRem, 65432110h, 0EDCBA987h, 23456789h, 1h>, <sqqqRem>
  BigInt_AssertQ 0F5432110h, 0FFFFFFFFh, <sqqqRem test 12>
  BigInt_CheckProc <BigInt_Call sqqqDivRem, 65432110h, 0EDCBA987h, 23456789h, 1h>, <sqqqDivRem>
  BigInt_AssertQ 0F0000000h, 0FFFFFFFFh, <sqqqDivRem test 23>
  BigInt_AssertR 0F5432110h, 0FFFFFFFFh, <sqqqDivRem test 24>
  CheckProc <BigInt_Call sqqqDiv, 89ABCDF0h, 81234567h, 89ABCDEFh, 81234567h>, <sqqqDiv>
  BigInt_AssertQ 0h, 0h, <sqqqDiv test 13>
  CheckProc <BigInt_Call sqqqRem, 89ABCDF0h, 81234567h, 89ABCDEFh, 81234567h>, <sqqqRem>
  BigInt_AssertQ 89ABCDF0h, 81234567h, <sqqqRem test 13>
  BigInt_CheckProc <BigInt_Call sqqqDivRem, 89ABCDF0h, 81234567h, 89ABCDEFh, 81234567h>, <sqqqDivRem>
  BigInt_AssertQ 0h, 0h, <sqqqDivRem test 25>
  BigInt_AssertR 89ABCDF0h, 81234567h, <sqqqDivRem test 26>

  DbgLine

; ==================================================================================================
; sqoqDivRem  (signed, truncation towards 0 128 / 64 => quotient edx::eax, remainder ebx::ecx, OF on overflow)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): (32 bit) a quotient of exactly -2^63 is reported as overflow (Common\sxxxDivRem_XP.inc).
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 0FFFFFFF9h, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, 2h, 0h>, <sqoqDivRem>
  BigInt_AssertQ 0FFFFFFFDh, 0FFFFFFFFh, <sqoqDivRem test 1>
  BigInt_AssertR 0FFFFFFFFh, 0FFFFFFFFh, <sqoqDivRem test 2>
  TestAssert <BigInt_bOF == 0>, <sqoqDivRem test 3>
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 7h, 0h, 0h, 0h, 0FFFFFFFEh, 0FFFFFFFFh>, <sqoqDivRem>
  BigInt_AssertQ 0FFFFFFFDh, 0FFFFFFFFh, <sqoqDivRem test 4>
  BigInt_AssertR 1h, 0h, <sqoqDivRem test 5>
  TestAssert <BigInt_bOF == 0>, <sqoqDivRem test 6>
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 0FFFFFFF9h, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFEh, 0FFFFFFFFh>, <sqoqDivRem>
  BigInt_AssertQ 3h, 0h, <sqoqDivRem test 7>
  BigInt_AssertR 0FFFFFFFFh, 0FFFFFFFFh, <sqoqDivRem test 8>
  TestAssert <BigInt_bOF == 0>, <sqoqDivRem test 9>
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 56789ABCh, 56789ABCh, 1234h, 0h, 0FFFF0000h, 0FFFEFFFFh>, <sqoqDivRem>
  BigInt_AssertQ 0EDCBA988h, 0FFFFFFFFh, <sqoqDivRem test 10>
  BigInt_AssertR 9ABCh, 8888h, <sqoqDivRem test 11>
  TestAssert <BigInt_bOF == 0>, <sqoqDivRem test 12>
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 0A9876544h, 0A9876543h, 0FFFFFFFEh, 0FFFFFFFFh, 0Ah, 0h>, <sqoqDivRem>
  BigInt_AssertQ 90F3F087h, 0DDC0BD53h, <sqoqDivRem test 13>
  BigInt_AssertR 0FFFFFFFEh, 0FFFFFFFFh, <sqoqDivRem test 14>
  TestAssert <BigInt_bOF == 0>, <sqoqDivRem test 15>
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 0h, 80000000h, 0FFFFFFFFh, 0FFFFFFFFh, 1h, 0h>, <sqoqDivRem>
  BigInt_AssertQ 0h, 80000000h, <sqoqDivRem test 16>
  BigInt_AssertR 0h, 0h, <sqoqDivRem test 17>
  TestAssert <BigInt_bOF == 0>, <sqoqDivRem test 18>
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 0h, 0h, 0h, 0h, 0FFFFFFFBh, 0FFFFFFFFh>, <sqoqDivRem>
  BigInt_AssertQ 0h, 0h, <sqoqDivRem test 19>
  BigInt_AssertR 0h, 0h, <sqoqDivRem test 20>
  TestAssert <BigInt_bOF == 0>, <sqoqDivRem test 21>
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 3039h, 0h, 0h, 10h, 7h, 40000000h>, <sqoqDivRem>
  BigInt_AssertQ 0FFFFFFFFh, 3Fh, <sqoqDivRem test 22>
  BigInt_AssertR 3040h, 3FFFFE40h, <sqoqDivRem test 23>
  TestAssert <BigInt_bOF == 0>, <sqoqDivRem test 24>
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 0FFFFCFC7h, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFEFh, 7h, 40000000h>, <sqoqDivRem>
  BigInt_AssertQ 1h, 0FFFFFFC0h, <sqoqDivRem test 25>
  BigInt_AssertR 0FFFFCFC0h, 0C00001BFh, <sqoqDivRem test 26>
  TestAssert <BigInt_bOF == 0>, <sqoqDivRem test 27>
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 0BCDEF012h, 3456789Ah, 12h, 0h, 0FFFFFFFFh, 0FFFFFEFFh>, <sqoqDivRem>
  BigInt_AssertQ 0EDCBA988h, 0FFFFFFFFh, <sqoqDivRem test 28>
  BigInt_AssertR 0AAAA999Ah, 9Ah, <sqoqDivRem test 29>
  TestAssert <BigInt_bOF == 0>, <sqoqDivRem test 30>
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 0h, 80000000h, 0h, 0h, 1h, 0h>, <sqoqDivRem>
  TestAssert <BigInt_bOF == 1>, <sqoqDivRem test 31>
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 0FFFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, 7FFFFFFFh, 1h, 0h>, <sqoqDivRem>
  TestAssert <BigInt_bOF == 1>, <sqoqDivRem test 32>
  ;2^63 / -1 => -2^63
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 0h, 80000000h, 0h, 0h, 0FFFFFFFFh, 0FFFFFFFFh>, <sqoqDivRem>
  BigInt_AssertQ 0h, 80000000h, <sqoqDivRem test 33>
  TestAssert <BigInt_bOF == 0>, <sqoqDivRem test 34>
  ;(-2^63 - 1) / 1 => overflow
  BigInt_CheckProc <BigInt_Call sqoqDivRem, 0FFFFFFFFh, 7FFFFFFFh, 0FFFFFFFFh, 0FFFFFFFFh, 1h, 0h>, <sqoqDivRem>
  TestAssert <BigInt_bOF == 1>, <sqoqDivRem test 35>

  DbgLine

; ==================================================================================================
; 64-bit only procs (OWORD arithmetic in ObjMem\64): not linkable in this 32-bit build
; ==================================================================================================
  TestSkip "MulDiv64: skipped - 64-bit only"
  TestSkip "soShl: skipped - 64-bit only"
  TestSkip "soShr: skipped - 64-bit only"
  TestSkip "soooDiv: skipped - 64-bit only"
  TestSkip "soooDivRem: skipped - 64-bit only"
  TestSkip "soooMul: skipped - 64-bit only"
  TestSkip "soooRem: skipped - 64-bit only"
  TestSkip "soyoDivRem: skipped - 64-bit only"
  TestSkip "syooMul: skipped - 64-bit only"
  TestSkip "uoShl: skipped - 64-bit only"
  TestSkip "uoShr: skipped - 64-bit only"
  TestSkip "uoooDiv: skipped - 64-bit only"
  TestSkip "uoooDivRem: skipped - 64-bit only"
  TestSkip "uoooRem: skipped - 64-bit only"
  TestSkip "uoooMul: skipped - 64-bit only"
  TestSkip "uoyoDivRem: skipped - 64-bit only"
  TestSkip "uyooMul: skipped - 64-bit only"

  ret
TestBigIntFunctions endp
