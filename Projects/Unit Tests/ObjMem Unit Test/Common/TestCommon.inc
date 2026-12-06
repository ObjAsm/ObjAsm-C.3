; ==================================================================================================
; Title:      TestCommon.inc
; Author:     G. Friedrich
; Purpose:    Shared infrastructure for the ObjMem library unit tests.
; Version:    See ObjMemTest.asm
;
; Description:
;   - CheckProc:  Executes a procedure call and verifies that all non-volatile registers
;                 (rbx, rsi, rdi, rbp, rsp and r12..r15 on 64 bit) are preserved.
;   - TestPass / TestFail / TestSkip:  Output a result line and update the global counters.
;   - TestAssert: Evaluates a runtime condition (.if syntax) and reports Pass / FAIL.
;
;   Every TestXxxFunctions procedure must be declared with TEST_PROC_USES, since CheckProc
;   overwrites the non-volatile registers with -1 before each checked call.
; ==================================================================================================


.data?
xSafeRSP  XWORD ?                                       ;Register snapshots used by CheckProc
xSafeRBP  XWORD ?
xSafeRSI  XWORD ?
xSafeRDI  XWORD ?
xSafeRBX  XWORD ?
if TARGET_BITNESS eq 64
xSafeR12  XWORD ?
xSafeR13  XWORD ?
xSafeR14  XWORD ?
xSafeR15  XWORD ?
endif

.data
dTestPass DWORD 0                                       ;Number of passed checks
dTestFail DWORD 0                                       ;Number of failed checks
dTestSkip DWORD 0                                       ;Number of skipped procedures

.const
szEmpty   DWORD 0                                       ;Empty StringA/W

BUF_CHARS equ 64                                        ;Default scratch buffer size in chars

if TARGET_BITNESS eq 64
  TEST_PROC_USES textequ <uses xbx xsi xdi r12 r13 r14 r15>
else
  TEST_PROC_USES textequ <uses xbx xsi xdi>
endif

; --------------------------------------------------------------------------------------------------
; Macro:      TestPass / TestFail / TestSkip
; Purpose:    Output a result line and increment the corresponding counter.
; Arguments:  Arg1: Quoted message text.

TestPass macro Msg:req
  inc dTestPass
  DbgText Msg
endm

TestFail macro Msg:req
  inc dTestFail
  DbgWarning Msg
endm

TestSkip macro Msg:req
  inc dTestSkip
  DbgText Msg
endm

; --------------------------------------------------------------------------------------------------
; Macro:      TestAssert
; Purpose:    Evaluate a runtime condition and report the result.
; Arguments:  Arg1: Condition in .if syntax, enclosed in <>, e.g. <eax == 0>.
;             Arg2: Test name, enclosed in <>, e.g. <StrLengthA test 1>.
; Example:    TestAssert <eax == 15>, <StrLengthA test 1>

TestAssert macro Cond:req, TestName:req
  .if Cond
    TestPass @CatStr(<!">, <TestName>, <: Pass!">)
  .else
    TestFail @CatStr(<!">, <TestName>, <: FAIL!">)
  .endif
endm

; --------------------------------------------------------------------------------------------------
; Macro:      CheckProc
; Purpose:    Execute a procedure call and check the preservation of non-volatile registers.
; Arguments:  Arg1: Complete call, enclosed in <>, e.g. <invoke StrLengthA, addr Buf>.
;             Arg2: Procedure name used in the failure message.
; Note:       After the call, rbx, rsi, rdi and r12..r15 contain -1 (unless the callee broke them).

CheckProc macro Procedure:req, Message:req
  mov xsi, -1
  mov xdi, -1
  mov xbx, -1
  mov xSafeRSP, xsp
  mov xSafeRBP, xbp
  mov xSafeRSI, xsi
  mov xSafeRDI, xdi
  mov xSafeRBX, xbx
  if TARGET_BITNESS eq 64
  mov r12, -1
  mov r13, -1
  mov r14, -1
  mov r15, -1
  mov xSafeR12, r12
  mov xSafeR13, r13
  mov xSafeR14, r14
  mov xSafeR15, r15
  endif
  Procedure
  .if xbx != xSafeRBX
    TestFail @CatStr(<!">, Message, < failed preserving >, %xbx, <!">)
  .endif
  .if xdi != xSafeRDI
    TestFail @CatStr(<!">, Message, < failed preserving >, %xdi, <!">)
  .endif
  .if xsi != xSafeRSI
    TestFail @CatStr(<!">, Message, < failed preserving >, %xsi, <!">)
  .endif
  .if xsp != xSafeRSP
    TestFail @CatStr(<!">, Message, < failed preserving >, %xsp, <!">)
  .endif
  .if xbp != xSafeRBP
    TestFail @CatStr(<!">, Message, < failed preserving >, %xbp, <!">)
  .endif
  if TARGET_BITNESS eq 64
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
  endif
endm

; --------------------------------------------------------------------------------------------------
; QWORD helper macros for 32 and 64 bit. QWORD variables must be in memory.
;
;   TestSaveQ:    Store a QWORD return value (rax or edx::eax) in a QWORD variable.
;   TestSetQ:     Set a QWORD variable to a constant. Modifies xax only.
;   TestDiffQ:    Calculate VarA - VarB of two QWORD variables => rax or edx::eax.
;   TestAssertQV: Compare two QWORD variables and report the result.
;   TestAssertQ:  Compare a QWORD variable with a constant and report the result.

TestSaveQ macro Var:req
  if TARGET_BITNESS eq 64
    mov Var, rax
  else
    mov DWORD ptr [Var], eax
    mov DWORD ptr [Var + 4], edx
  endif
endm

TestSetQ macro Var:req, Value:req
  local qValue
  .const
  align 8
  qValue QWORD Value
  .code
  if TARGET_BITNESS eq 64
    mov rax, qValue
    mov Var, rax
  else
    mov eax, DWORD ptr [qValue]
    mov DWORD ptr [Var], eax
    mov eax, DWORD ptr [qValue + 4]
    mov DWORD ptr [Var + 4], eax
  endif
endm

TestDiffQ macro VarA:req, VarB:req
  if TARGET_BITNESS eq 64
    mov rax, VarA
    sub rax, VarB
  else
    mov eax, DWORD ptr [VarA]
    mov edx, DWORD ptr [VarA + 4]
    sub eax, DWORD ptr [VarB]
    sbb edx, DWORD ptr [VarB + 4]
  endif
endm

TestAssertQV macro VarA:req, VarB:req, TestName:req
  mov eax, DWORD ptr [VarB]
  mov edx, DWORD ptr [VarB + 4]
  TestAssert <(DWORD ptr [VarA] == eax) && (DWORD ptr [VarA + 4] == edx)>, <TestName>
endm

TestAssertQ macro Var:req, Value:req, TestName:req
  local qValue
  .const
  align 8
  qValue QWORD Value
  .code
  TestAssertQV Var, qValue, <TestName>
endm
